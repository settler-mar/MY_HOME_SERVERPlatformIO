from __future__ import annotations

from typing import Any

import voluptuous as vol

from homeassistant import config_entries
from homeassistant.core import callback

from .const import (
    CONF_ESP_COMMAND_TOPIC,
    CONF_ESP_LOCAL_ADDRESS,
    CONF_ESP_STATE_TOPIC,
    CONF_HA_ATTRIBUTE,
    CONF_HA_ENTITY_ID,
    CONF_HA_SERVICE,
    CONF_HA_SERVICE_VALUE_FIELD,
    CONF_MAPPING_ID,
    CONF_MAPPINGS,
    CONF_MIN_DELTA,
    CONF_MIN_INTERVAL,
    CONF_FALSE_VALUE,
    CONF_RETAIN,
    CONF_TRUE_VALUE,
    CONF_VALUE_TYPE,
    DOMAIN,
    VALUE_BOOL,
    VALUE_JSON,
    VALUE_NUMBER,
    VALUE_STRING,
)


class MyHomeLinkConfigFlow(config_entries.ConfigFlow, domain=DOMAIN):
    VERSION = 1

    async def async_step_user(self, user_input: dict[str, Any] | None = None):
        await self.async_set_unique_id(DOMAIN)
        self._abort_if_unique_id_configured()
        if user_input is not None:
            return self.async_create_entry(title=user_input["name"], data={})
        return self.async_show_form(
            step_id="user",
            data_schema=vol.Schema({vol.Required("name", default="MY HOME Link"): str}),
        )

    @staticmethod
    @callback
    def async_get_options_flow(config_entry):
        return MyHomeLinkOptionsFlow()


class MyHomeLinkOptionsFlow(config_entries.OptionsFlow):
    async def async_step_init(self, user_input: dict[str, Any] | None = None):
        if user_input is not None:
            action = user_input["action"]
            if action == "add":
                return await self.async_step_add()
            if action == "remove":
                return await self.async_step_remove()
            return self._finish(self._mappings())

        return self.async_show_form(
            step_id="init",
            data_schema=vol.Schema(
                {
                    vol.Required("action", default="add"): vol.In(
                        {
                            "add": "Добавить связку",
                            "remove": "Удалить связку",
                            "done": "Готово",
                        }
                    )
                }
            ),
        )

    async def async_step_add(self, user_input: dict[str, Any] | None = None):
        if user_input is not None:
            mappings = [m for m in self._mappings() if m.get(CONF_MAPPING_ID) != user_input[CONF_MAPPING_ID]]
            mappings.append(_clean_mapping(user_input))
            return self._finish(mappings)

        return self.async_show_form(
            step_id="add",
            data_schema=vol.Schema(
                {
                    vol.Required(CONF_MAPPING_ID): str,
                    vol.Required(CONF_HA_ENTITY_ID): str,
                    vol.Optional(CONF_HA_ATTRIBUTE, default=""): str,
                    vol.Optional(CONF_ESP_LOCAL_ADDRESS, default=""): str,
                    vol.Optional(CONF_ESP_STATE_TOPIC, default=""): str,
                    vol.Optional(CONF_ESP_COMMAND_TOPIC, default=""): str,
                    vol.Required(CONF_VALUE_TYPE, default=VALUE_STRING): vol.In(
                        {
                            VALUE_STRING: "Строка",
                            VALUE_NUMBER: "Число",
                            VALUE_BOOL: "Вкл/выкл",
                            VALUE_JSON: "JSON",
                        }
                    ),
                    vol.Optional(CONF_HA_SERVICE, default=""): str,
                    vol.Optional(CONF_HA_SERVICE_VALUE_FIELD, default="value"): str,
                    vol.Optional(CONF_TRUE_VALUE, default="on"): str,
                    vol.Optional(CONF_FALSE_VALUE, default="off"): str,
                    vol.Optional(CONF_RETAIN, default=True): bool,
                    vol.Optional(CONF_MIN_INTERVAL, default=0): vol.Coerce(int),
                    vol.Optional(CONF_MIN_DELTA, default=0): vol.Coerce(float),
                }
            ),
        )

    async def async_step_remove(self, user_input: dict[str, Any] | None = None):
        mappings = self._mappings()
        mapping_ids = [m.get(CONF_MAPPING_ID) for m in mappings if m.get(CONF_MAPPING_ID)]
        if user_input is not None:
            mappings = [m for m in mappings if m.get(CONF_MAPPING_ID) != user_input[CONF_MAPPING_ID]]
            return self._finish(mappings)

        return self.async_show_form(
            step_id="remove",
            data_schema=vol.Schema(
                {
                    vol.Required(CONF_MAPPING_ID): vol.In(mapping_ids or {"": "Нет связок"}),
                }
            ),
        )

    def _mappings(self) -> list[dict[str, Any]]:
        return list(self.config_entry.options.get(CONF_MAPPINGS, []))

    def _finish(self, mappings: list[dict[str, Any]]):
        return self.async_create_entry(title="", data={CONF_MAPPINGS: mappings})


def _clean_mapping(data: dict[str, Any]) -> dict[str, Any]:
    return {
        CONF_MAPPING_ID: str(data.get(CONF_MAPPING_ID, "")).strip(),
        CONF_HA_ENTITY_ID: str(data.get(CONF_HA_ENTITY_ID, "")).strip(),
        CONF_HA_ATTRIBUTE: str(data.get(CONF_HA_ATTRIBUTE, "")).strip(),
        CONF_ESP_LOCAL_ADDRESS: str(data.get(CONF_ESP_LOCAL_ADDRESS, "")).strip(),
        CONF_ESP_STATE_TOPIC: str(data.get(CONF_ESP_STATE_TOPIC, "")).strip(),
        CONF_ESP_COMMAND_TOPIC: str(data.get(CONF_ESP_COMMAND_TOPIC, "")).strip(),
        CONF_VALUE_TYPE: data.get(CONF_VALUE_TYPE, VALUE_STRING),
        CONF_HA_SERVICE: str(data.get(CONF_HA_SERVICE, "")).strip(),
        CONF_HA_SERVICE_VALUE_FIELD: str(data.get(CONF_HA_SERVICE_VALUE_FIELD, "value") or "value").strip(),
        CONF_TRUE_VALUE: str(data.get(CONF_TRUE_VALUE, "on") or "on").strip(),
        CONF_FALSE_VALUE: str(data.get(CONF_FALSE_VALUE, "off") or "off").strip(),
        CONF_RETAIN: bool(data.get(CONF_RETAIN, True)),
        CONF_MIN_INTERVAL: max(0, int(data.get(CONF_MIN_INTERVAL, 0) or 0)),
        CONF_MIN_DELTA: max(0.0, float(data.get(CONF_MIN_DELTA, 0) or 0)),
    }
