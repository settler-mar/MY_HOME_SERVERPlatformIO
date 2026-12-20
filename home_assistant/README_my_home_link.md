# MY HOME Link for Home Assistant

`custom_components/my_home_link` is a Home Assistant integration that bridges any HA
entity value to ESP through MQTT topics used by `MY_HOME_LINK`.

The integration is intentionally generic:

- HA -> ESP: publish an HA entity state or one attribute to an MQTT topic.
- ESP -> HA: subscribe to an MQTT topic and call an HA service.
- Duplicate values are suppressed.
- Numeric values can use `min_interval` and `min_delta` to reduce traffic.

## Install

Copy `home_assistant/custom_components/my_home_link` to:

```text
/config/custom_components/my_home_link
```

Restart Home Assistant and add integration:

```text
Settings -> Devices & services -> Add integration -> MY HOME Link
```

MQTT integration must already be configured in HA.

## Panel (interactive management)

После установки в левом меню HA появляется пункт **MY HOME Link** (доступен только
админам). В панели можно:

- видеть все связки (ID, HA entity, MQTT-топики, текущее состояние HA, последний
  отправленный payload и время публикации);
- `+ Add mapping` — создать новую связку;
- `Edit` — изменить существующую (ID неизменяем);
- `Resend` — форсировать публикацию текущего значения в ESP (сбрасывает
  suppress-duplicate);
- `Publish…` — опубликовать произвольный payload в command/state топик для
  быстрой проверки;
- `Delete` — удалить связку.

Любое изменение автоматически перезагружает config entry, MQTT-подписки и
отслеживание HA state без рестарта HA.

Под капотом панель использует WebSocket-команды:
`my_home_link/list`, `my_home_link/upsert`, `my_home_link/remove`,
`my_home_link/resend`, `my_home_link/publish`. Их можно дергать и из своих
скриптов/приложений.

## Boiler example

Minimal boiler control needs two mappings.
On the ESP side configure them as two bidirectional MQTT-only MY_HOME_LINK
channels:

```text
Peer ID: 0
Direction: Bidirectional
Local address: lBOILER_TRANSPORT.enable
MQTT state topic: mmy_home/boiler/state/enabled
MQTT command topic: mmy_home/boiler/cmd/enable
Type: bool

Peer ID: 0
Direction: Bidirectional
Local address: lBOILER_TRANSPORT.temperature
MQTT state topic: mmy_home/boiler/state/target_temperature
MQTT command topic: mmy_home/boiler/cmd/temperature
Type: number / centi
```

Heating on/off:

```text
ID: boiler_enable
HA entity: climate.e3_vitodens_050_bhc_0822_1_heating
HA attribute: <empty>
MY_HOME address on ESP: lBOILER_TRANSPORT.enable
MQTT topic to ESP: my_home/boiler/state/enabled
MQTT topic from ESP: my_home/boiler/cmd/enable
Value type: bool
HA service: climate.set_hvac_mode
Service value field: hvac_mode
True value: heat
False value: off
```

For a climate entity the current HVAC mode is usually the entity state itself
(`off`, `heat`, `auto`), so leave `HA attribute` empty unless your HA entity
really exposes a separate attribute. ESP may send `1`/`0` or the
firmware-standard `255`/`0`; the integration converts that to the configured
`True value` and `False value` before calling the HA service.
If `HA service` is left empty, bool mappings to a `climate.*` entity are treated
as HVAC mode control automatically. The `True value` and `False value` fields
are passed through as the selected HVAC modes, so the same mapping works with
different boiler integrations (`heat/off`, `auto/off`, or other modes supported
by the target entity). Generic values such as `on` or `1` are normalized to
`heat`, and `0`/`false` to `off`.

Boiler target temperature:

```text
ID: boiler_target_temperature
HA entity: number.e3_vitodens_050_bhc_0822_1_normal_temperature
MY_HOME address on ESP: lBOILER_TRANSPORT.temperature
MQTT topic to ESP: my_home/boiler/state/target_temperature
MQTT topic from ESP: my_home/boiler/cmd/temperature
Value type: number
HA service: number.set_value
Service value field: value
Min interval: 10
Min delta: 0.5
```

Optional telemetry mappings can be added for burner state, modulation and supply
temperature by filling only the `MQTT topic to ESP` side.

## Replace old HA automations

After the integration is installed and both boiler mappings are tested, disable or
remove the old prototype automations:

- `MY_HOME — управление котлом через MQTT`
- `MY_HOME — состояние котла в MQTT`

Do not remove them before the custom integration is active, otherwise the ESP will
stop receiving boiler state and commands through HA.
