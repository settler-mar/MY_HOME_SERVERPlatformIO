from __future__ import annotations

import json
import logging
import time
from dataclasses import dataclass, field
from typing import Any, Callable

from homeassistant.components import mqtt
from homeassistant.const import ATTR_ENTITY_ID, STATE_UNAVAILABLE, STATE_UNKNOWN
from homeassistant.core import Event, HomeAssistant, State, callback
from homeassistant.helpers.event import async_track_state_change_event

from .const import (
    CONF_ESP_COMMAND_TOPIC,
    CONF_ESP_STATE_TOPIC,
    CONF_HA_ATTRIBUTE,
    CONF_HA_ENTITY_ID,
    CONF_HA_SERVICE,
    CONF_HA_SERVICE_VALUE_FIELD,
    CONF_MAPPING_ID,
    CONF_MIN_DELTA,
    CONF_MIN_INTERVAL,
    CONF_FALSE_VALUE,
    CONF_RETAIN,
    CONF_TRUE_VALUE,
    CONF_VALUE_TYPE,
    VALUE_BOOL,
    VALUE_JSON,
    VALUE_NUMBER,
)

_LOGGER = logging.getLogger(__name__)


@dataclass(slots=True)
class LinkMapping:
    mapping_id: str
    ha_entity_id: str
    ha_attribute: str | None = None
    esp_state_topic: str | None = None
    esp_command_topic: str | None = None
    value_type: str = "string"
    ha_service: str | None = None
    ha_service_value_field: str = "value"
    true_value: str = "on"
    false_value: str = "off"
    retain: bool = True
    min_interval: int = 0
    min_delta: float = 0.0
    last_publish_time: float = 0.0
    last_payload: str | None = None

    @classmethod
    def from_dict(cls, data: dict[str, Any]) -> "LinkMapping":
        return cls(
            mapping_id=str(data.get(CONF_MAPPING_ID, "")).strip(),
            ha_entity_id=str(data.get(CONF_HA_ENTITY_ID, "")).strip(),
            ha_attribute=_clean_optional(data.get(CONF_HA_ATTRIBUTE)),
            esp_state_topic=_clean_optional(data.get(CONF_ESP_STATE_TOPIC)),
            esp_command_topic=_clean_optional(data.get(CONF_ESP_COMMAND_TOPIC)),
            value_type=str(data.get(CONF_VALUE_TYPE, "string")),
            ha_service=_clean_optional(data.get(CONF_HA_SERVICE)),
            ha_service_value_field=str(data.get(CONF_HA_SERVICE_VALUE_FIELD, "value") or "value"),
            true_value=str(data.get(CONF_TRUE_VALUE, "on") or "on"),
            false_value=str(data.get(CONF_FALSE_VALUE, "off") or "off"),
            retain=bool(data.get(CONF_RETAIN, True)),
            min_interval=max(0, int(data.get(CONF_MIN_INTERVAL, 0) or 0)),
            min_delta=max(0.0, float(data.get(CONF_MIN_DELTA, 0) or 0)),
        )


@dataclass(slots=True)
class MyHomeLinkBridge:
    hass: HomeAssistant
    mappings: list[LinkMapping]
    unsubscribers: list[Callable[[], None]] = field(default_factory=list)

    async def async_start(self) -> None:
        await mqtt.async_wait_for_mqtt_client(self.hass)
        entity_ids = sorted({m.ha_entity_id for m in self.mappings if m.esp_state_topic})
        if entity_ids:
            self.unsubscribers.append(
                async_track_state_change_event(self.hass, entity_ids, self._state_changed)
            )
        for mapping in self.mappings:
            if mapping.esp_command_topic:
                unsub = await mqtt.async_subscribe(
                    self.hass,
                    mapping.esp_command_topic,
                    self._make_mqtt_callback(mapping),
                    0,
                    "utf-8",
                )
                self.unsubscribers.append(unsub)
        for mapping in self.mappings:
            await self.async_publish_mapping(mapping, force=True)

    async def async_stop(self) -> None:
        while self.unsubscribers:
            self.unsubscribers.pop()()

    @callback
    def _state_changed(self, event: Event) -> None:
        entity_id = event.data["entity_id"]
        new_state = event.data.get("new_state")
        if new_state is None:
            return
        for mapping in self.mappings:
            if mapping.ha_entity_id == entity_id and mapping.esp_state_topic:
                self.hass.async_create_task(self.async_publish_mapping(mapping, new_state))

    def _make_mqtt_callback(self, mapping: LinkMapping):
        @callback
        def _message_received(message) -> None:
            self.hass.async_create_task(self.async_apply_command(mapping, message.payload))

        return _message_received

    async def async_publish_mapping(
        self,
        mapping: LinkMapping,
        state: State | None = None,
        force: bool = False,
    ) -> None:
        if not mapping.esp_state_topic:
            return
        state = state or self.hass.states.get(mapping.ha_entity_id)
        if state is None or state.state in (STATE_UNKNOWN, STATE_UNAVAILABLE):
            return
        value = state.attributes.get(mapping.ha_attribute) if mapping.ha_attribute else state.state
        payload = _encode_value(value, mapping.value_type)
        if payload is None:
            return
        now = time.monotonic()
        if not force and mapping.last_payload == payload:
            return
        if not force and mapping.min_interval and now - mapping.last_publish_time < mapping.min_interval:
            return
        if (
            not force
            and mapping.min_delta
            and mapping.last_payload is not None
            and _numeric_delta(mapping.last_payload, payload) < mapping.min_delta
        ):
            return
        await mqtt.async_publish(self.hass, mapping.esp_state_topic, payload, 0, mapping.retain)
        mapping.last_payload = payload
        mapping.last_publish_time = now

    async def async_apply_command(self, mapping: LinkMapping, payload: str) -> None:
        value = _decode_value(payload, mapping.value_type)
        if mapping.ha_service:
            await self._call_configured_service(mapping, value)
            return
        await self._call_inferred_service(mapping, value)

    async def _call_configured_service(self, mapping: LinkMapping, value: Any) -> None:
        if "." not in mapping.ha_service:
            _LOGGER.warning("Invalid service for mapping %s: %s", mapping.mapping_id, mapping.ha_service)
            return
        domain, service = mapping.ha_service.split(".", 1)
        data = {ATTR_ENTITY_ID: mapping.ha_entity_id}
        if mapping.ha_service_value_field:
            data[mapping.ha_service_value_field] = _service_value(mapping, value)
        await self.hass.services.async_call(domain, service, data, blocking=False)

    async def _call_inferred_service(self, mapping: LinkMapping, value: Any) -> None:
        domain = mapping.ha_entity_id.split(".", 1)[0]
        data = {ATTR_ENTITY_ID: mapping.ha_entity_id}
        service = None
        if domain in ("switch", "input_boolean", "fan"):
            service = "turn_on" if _as_bool(value) else "turn_off"
        elif domain in ("number", "input_number"):
            service = "set_value"
            data["value"] = float(value)
        elif domain == "climate":
            if mapping.value_type == VALUE_BOOL:
                service = "set_hvac_mode"
                data["hvac_mode"] = _climate_bool_mode(mapping, value)
            elif mapping.ha_attribute in ("hvac_mode", "mode"):
                service = "set_hvac_mode"
                data["hvac_mode"] = str(value)
            else:
                service = "set_temperature"
                data["temperature"] = float(value)
        elif domain in ("select", "input_select"):
            service = "select_option"
            data["option"] = str(value)
        elif domain in ("text", "input_text"):
            service = "set_value"
            data["value"] = str(value)
        elif domain == "light":
            service = "turn_on" if _as_bool(value) else "turn_off"
        if not service:
            _LOGGER.warning(
                "Mapping %s needs an explicit HA service for entity %s",
                mapping.mapping_id,
                mapping.ha_entity_id,
            )
            return
        await self.hass.services.async_call(domain, service, data, blocking=False)


def build_mappings(raw: list[dict[str, Any]]) -> list[LinkMapping]:
    mappings: list[LinkMapping] = []
    for item in raw:
        mapping = LinkMapping.from_dict(item)
        if not mapping.mapping_id or not mapping.ha_entity_id:
            continue
        if not mapping.esp_state_topic and not mapping.esp_command_topic:
            continue
        mappings.append(mapping)
    return mappings


def _clean_optional(value: Any) -> str | None:
    if value is None:
        return None
    text = str(value).strip()
    return text or None


def _encode_value(value: Any, value_type: str) -> str | None:
    if value is None:
        return None
    if value_type == VALUE_BOOL:
        return "1" if _as_bool(value) else "0"
    if value_type == VALUE_NUMBER:
        try:
            return f"{float(value):.2f}".rstrip("0").rstrip(".")
        except (TypeError, ValueError):
            return None
    if value_type == VALUE_JSON:
        return json.dumps(value, separators=(",", ":"), ensure_ascii=False)
    return str(value)


def _decode_value(payload: str, value_type: str) -> Any:
    text = payload.strip()
    if value_type == VALUE_BOOL:
        return _as_bool(text)
    if value_type == VALUE_NUMBER:
        return float(text)
    if value_type == VALUE_JSON:
        return json.loads(text)
    return text


def _service_value(mapping: LinkMapping, value: Any) -> Any:
    if mapping.value_type == VALUE_BOOL:
        return mapping.true_value if _as_bool(value) else mapping.false_value
    return value


def _as_bool(value: Any) -> bool:
    if isinstance(value, bool):
        return value
    text = str(value).strip().lower()
    return text in ("1", "255", "true", "on", "yes", "open", "heat", "auto")


def _climate_bool_mode(mapping: LinkMapping, value: Any) -> str:
    mode = str(_service_value(mapping, value)).strip().lower()
    if _as_bool(value) and mode in ("1", "255", "true", "on", "yes", "open"):
        return "heat"
    if not _as_bool(value) and mode in ("0", "false", "no", "closed"):
        return "off"
    return mode


def _numeric_delta(previous: str, current: str) -> float:
    try:
        return abs(float(current) - float(previous))
    except (TypeError, ValueError):
        return 0.0 if previous == current else float("inf")
