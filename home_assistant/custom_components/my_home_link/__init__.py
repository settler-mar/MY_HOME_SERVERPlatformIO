from __future__ import annotations

import os
from typing import Any

from homeassistant.components import mqtt, panel_custom
from homeassistant.components.http import StaticPathConfig
from homeassistant.config_entries import ConfigEntry
from homeassistant.core import HomeAssistant, ServiceCall

from . import ws_api
from .bridge import MyHomeLinkBridge, build_mappings
from .const import (
    ATTR_PAYLOAD,
    ATTR_RETAIN,
    ATTR_TOPIC,
    CONF_MAPPINGS,
    DOMAIN,
    FRONTEND_FILE,
    PANEL_ICON,
    PANEL_TITLE,
    PANEL_URL,
    SERVICE_PUBLISH,
    STATIC_URL,
)


async def async_setup_entry(hass: HomeAssistant, entry: ConfigEntry) -> bool:
    mappings = build_mappings(entry.options.get(CONF_MAPPINGS, []))
    bridge = MyHomeLinkBridge(hass, mappings)
    hass.data.setdefault(DOMAIN, {})[entry.entry_id] = bridge
    await bridge.async_start()

    if not hass.services.has_service(DOMAIN, SERVICE_PUBLISH):
        async def _publish(call: ServiceCall) -> None:
            await mqtt.async_publish(
                hass,
                call.data[ATTR_TOPIC],
                call.data[ATTR_PAYLOAD],
                0,
                bool(call.data.get(ATTR_RETAIN, True)),
            )

        hass.services.async_register(DOMAIN, SERVICE_PUBLISH, _publish)

    if not hass.data[DOMAIN].get("_ui_registered"):
        await _async_register_ui(hass)
        ws_api.async_register(hass)
        hass.data[DOMAIN]["_ui_registered"] = True

    entry.async_on_unload(entry.add_update_listener(_async_options_updated))
    return True


async def async_unload_entry(hass: HomeAssistant, entry: ConfigEntry) -> bool:
    bridge: MyHomeLinkBridge | None = hass.data.get(DOMAIN, {}).pop(entry.entry_id, None)
    if bridge:
        await bridge.async_stop()
    remaining = {k: v for k, v in hass.data.get(DOMAIN, {}).items() if isinstance(v, MyHomeLinkBridge)}
    if not remaining:
        hass.services.async_remove(DOMAIN, SERVICE_PUBLISH)
    return True


async def _async_options_updated(hass: HomeAssistant, entry: ConfigEntry) -> None:
    await hass.config_entries.async_reload(entry.entry_id)


async def _async_register_ui(hass: HomeAssistant) -> None:
    component_dir = os.path.dirname(__file__)
    frontend_path = os.path.join(component_dir, FRONTEND_FILE)
    await hass.http.async_register_static_paths(
        [StaticPathConfig(STATIC_URL, component_dir, False)]
    )
    try:
        await panel_custom.async_register_panel(
            hass,
            frontend_url_path=PANEL_URL,
            webcomponent_name="my-home-link-panel",
            module_url=f"{STATIC_URL}/{FRONTEND_FILE}",
            sidebar_title=PANEL_TITLE,
            sidebar_icon=PANEL_ICON,
            require_admin=True,
            embed_iframe=False,
        )
    except ValueError:
        # Panel already registered on a previous setup; keep it.
        pass
