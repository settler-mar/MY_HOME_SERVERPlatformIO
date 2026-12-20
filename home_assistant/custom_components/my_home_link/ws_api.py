from __future__ import annotations

from typing import Any

import voluptuous as vol

from homeassistant.components import mqtt, websocket_api
from homeassistant.core import HomeAssistant, callback

from .bridge import MyHomeLinkBridge
from .const import (
    CONF_ESP_COMMAND_TOPIC,
    CONF_ESP_LOCAL_ADDRESS,
    CONF_ESP_STATE_TOPIC,
    CONF_FALSE_VALUE,
    CONF_HA_ATTRIBUTE,
    CONF_HA_ENTITY_ID,
    CONF_HA_SERVICE,
    CONF_HA_SERVICE_VALUE_FIELD,
    CONF_MAPPING_ID,
    CONF_MAPPINGS,
    CONF_MIN_DELTA,
    CONF_MIN_INTERVAL,
    CONF_RETAIN,
    CONF_TRUE_VALUE,
    CONF_VALUE_TYPE,
    DOMAIN,
    VALUE_BOOL,
    VALUE_JSON,
    VALUE_NUMBER,
    VALUE_STRING,
)

_MAPPING_SCHEMA = {
    vol.Required(CONF_MAPPING_ID): str,
    vol.Required(CONF_HA_ENTITY_ID): str,
    vol.Optional(CONF_HA_ATTRIBUTE, default=""): str,
    vol.Optional(CONF_ESP_LOCAL_ADDRESS, default=""): str,
    vol.Optional(CONF_ESP_STATE_TOPIC, default=""): str,
    vol.Optional(CONF_ESP_COMMAND_TOPIC, default=""): str,
    vol.Optional(CONF_VALUE_TYPE, default=VALUE_STRING): vol.In(
        [VALUE_STRING, VALUE_NUMBER, VALUE_BOOL, VALUE_JSON]
    ),
    vol.Optional(CONF_HA_SERVICE, default=""): str,
    vol.Optional(CONF_HA_SERVICE_VALUE_FIELD, default="value"): str,
    vol.Optional(CONF_TRUE_VALUE, default="on"): str,
    vol.Optional(CONF_FALSE_VALUE, default="off"): str,
    vol.Optional(CONF_RETAIN, default=True): bool,
    vol.Optional(CONF_MIN_INTERVAL, default=0): vol.Coerce(int),
    vol.Optional(CONF_MIN_DELTA, default=0): vol.Coerce(float),
}


def async_register(hass: HomeAssistant) -> None:
    websocket_api.async_register_command(hass, ws_list)
    websocket_api.async_register_command(hass, ws_upsert)
    websocket_api.async_register_command(hass, ws_remove)
    websocket_api.async_register_command(hass, ws_publish)
    websocket_api.async_register_command(hass, ws_resend)


def _get_entry(hass: HomeAssistant):
    entries = hass.config_entries.async_entries(DOMAIN)
    return entries[0] if entries else None


def _get_bridge(hass: HomeAssistant) -> MyHomeLinkBridge | None:
    data = hass.data.get(DOMAIN, {})
    for value in data.values():
        if isinstance(value, MyHomeLinkBridge):
            return value
    return None


def _mapping_runtime(hass: HomeAssistant, raw: dict[str, Any]) -> dict[str, Any]:
    out = dict(raw)
    if not out.get(CONF_ESP_LOCAL_ADDRESS):
        out[CONF_ESP_LOCAL_ADDRESS] = _infer_esp_local_address(out)
    entity_id = raw.get(CONF_HA_ENTITY_ID, "")
    state = hass.states.get(entity_id) if entity_id else None
    if state is not None:
        out["ha_state"] = state.state
    bridge = _get_bridge(hass)
    if bridge is not None:
        for m in bridge.mappings:
            if m.mapping_id == raw.get(CONF_MAPPING_ID):
                out["last_payload"] = m.last_payload
                out["last_publish_time"] = m.last_publish_time
                break
    return out


def _infer_esp_local_address(mapping: dict[str, Any]) -> str:
    mapping_id = str(mapping.get(CONF_MAPPING_ID, "")).strip()
    state_topic = str(mapping.get(CONF_ESP_STATE_TOPIC, "")).strip()
    command_topic = str(mapping.get(CONF_ESP_COMMAND_TOPIC, "")).strip()
    if mapping_id == "boiler_enable" or state_topic.endswith("/boiler/state/enabled") or command_topic.endswith("/boiler/cmd/enable"):
        return "lBOILER_TRANSPORT.enable"
    if mapping_id == "boiler_target_temperature" or state_topic.endswith("/boiler/state/target_temperature") or command_topic.endswith("/boiler/cmd/temperature"):
        return "lBOILER_TRANSPORT.temperature"
    return ""


async def _save_mappings(hass: HomeAssistant, mappings: list[dict[str, Any]]) -> None:
    entry = _get_entry(hass)
    if entry is None:
        raise ValueError("MY HOME Link is not configured")
    new_options = dict(entry.options)
    new_options[CONF_MAPPINGS] = mappings
    hass.config_entries.async_update_entry(entry, options=new_options)


@websocket_api.websocket_command({vol.Required("type"): f"{DOMAIN}/list"})
@websocket_api.async_response
async def ws_list(hass: HomeAssistant, connection, msg: dict[str, Any]) -> None:
    entry = _get_entry(hass)
    raw_mappings = list(entry.options.get(CONF_MAPPINGS, [])) if entry else []
    mappings = [_mapping_runtime(hass, m) for m in raw_mappings]
    connection.send_result(msg["id"], {"mappings": mappings})


@websocket_api.websocket_command(
    {vol.Required("type"): f"{DOMAIN}/upsert", vol.Required("mapping"): vol.Schema(_MAPPING_SCHEMA)}
)
@websocket_api.async_response
async def ws_upsert(hass: HomeAssistant, connection, msg: dict[str, Any]) -> None:
    entry = _get_entry(hass)
    if entry is None:
        connection.send_error(msg["id"], "not_configured", "MY HOME Link not configured")
        return
    mapping = msg["mapping"]
    existing = [m for m in entry.options.get(CONF_MAPPINGS, []) if m.get(CONF_MAPPING_ID) != mapping[CONF_MAPPING_ID]]
    existing.append(mapping)
    await _save_mappings(hass, existing)
    connection.send_result(msg["id"], {"ok": True})


@websocket_api.websocket_command(
    {vol.Required("type"): f"{DOMAIN}/remove", vol.Required(CONF_MAPPING_ID): str}
)
@websocket_api.async_response
async def ws_remove(hass: HomeAssistant, connection, msg: dict[str, Any]) -> None:
    entry = _get_entry(hass)
    if entry is None:
        connection.send_error(msg["id"], "not_configured", "MY HOME Link not configured")
        return
    mapping_id = msg[CONF_MAPPING_ID]
    existing = [m for m in entry.options.get(CONF_MAPPINGS, []) if m.get(CONF_MAPPING_ID) != mapping_id]
    await _save_mappings(hass, existing)
    connection.send_result(msg["id"], {"ok": True})


@websocket_api.websocket_command(
    {
        vol.Required("type"): f"{DOMAIN}/publish",
        vol.Required("topic"): str,
        vol.Required("payload"): str,
        vol.Optional("retain", default=True): bool,
    }
)
@websocket_api.async_response
async def ws_publish(hass: HomeAssistant, connection, msg: dict[str, Any]) -> None:
    await mqtt.async_publish(hass, msg["topic"], msg["payload"], 0, msg["retain"])
    connection.send_result(msg["id"], {"ok": True})


@websocket_api.websocket_command(
    {vol.Required("type"): f"{DOMAIN}/resend", vol.Required(CONF_MAPPING_ID): str}
)
@websocket_api.async_response
async def ws_resend(hass: HomeAssistant, connection, msg: dict[str, Any]) -> None:
    bridge = _get_bridge(hass)
    if bridge is None:
        connection.send_error(msg["id"], "not_running", "Bridge not running")
        return
    mapping_id = msg[CONF_MAPPING_ID]
    for m in bridge.mappings:
        if m.mapping_id == mapping_id:
            await bridge.async_publish_mapping(m, force=True)
            connection.send_result(msg["id"], {"ok": True})
            return
    connection.send_error(msg["id"], "not_found", f"Mapping {mapping_id} not found")
