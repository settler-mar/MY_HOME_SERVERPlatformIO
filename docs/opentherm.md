# OpenTherm (hkl_ea8)

С версии 3.9.7-2 флаг `ENABLE_OT_STATS` включает статистику горелки.
Контроллер считает пуски по переходу пламени из OFF в ON в последовательных ответах ID 0.
Полный цикл короче 180 с считается коротким. При потере связи контроллер учитывает фрагмент отдельно.
После перезапуска статистика сбрасывается.

[История в Home Assistant](../home_assistant/README_opentherm.md)

## Original transport (3.7.5)

Separate `OpenThermModel` transport, enabled with `OPENTHERM`.
Target: Viessmann Vitodens 050-W B0KA 25 kW. Actual supported data IDs
must be verified against the connected boiler; absent readings are not zeros.
No boiler fault reset, OEM parameter writes, or forced manufacturer ID is sent.

## Pins and wiring

The EA8 reference lists GPIO15 as HMI_RX/Wire01 and GPIO16 as
HMI_TX/Wire02 (jumper-selected HMI/1-Wire):
https://devices.esphome.io/devices/hankerila-ea8/

The supplied ESP32 wiring example connects GPIO14 to the adapter pad `In`,
GPIO12 to `Out`, 3.3 V to `+3V3` and GND to the adjacent ground pad.
These example GPIOs are already occupied on EA8 (RS485 RX and buzzer).
Use the following mapping for this firmware instead:

| EA8 signal | Adapter pad |
| --- | --- |
| GPIO15 / HMI_RX / Wire01 (`OPENTHERM_IN_PIN`) | `In` |
| GPIO16 / HMI_TX / Wire02 (`OPENTHERM_OUT_PIN`) | `Out` |
| 3.3 V | `+3V3` |
| GND | GND adjacent to `+3V3` |
| Boiler OpenTherm pair | `BOILR` / `OT` terminal |

`In` and `Out` here follow the supplied board's labels and the ESP input/output
perspective, not the usual cross-connected UART naming. No Wemos is installed.
The other supplied diagram shows peripheral wiring for a Wemos and is not
an EA8 connection guide. Leave the adapter's 5 V terminals and unrelated
sensor/relay terminals unconnected for this four-wire logic connection.

The wiring image is a connection example, not a component-level schematic:
confirm the assembled adapter matches the illustrated revision and check
that its `In` signal never exceeds 3.3 V before connecting it to ESP32.
EA8 header jumper routing is still to be checked on the physical board:
use direct GPIO/1-Wire routing, not an HMI level converter. GPIO15 is an
ESP32 strapping pin; check cold boot with the adapter connected. Do not
connect the boiler bus directly to ESP32 GPIO. Boiler OT pair goes only
to the adapter OT terminal; no mains wiring is involved here.

## Commands

Local addresses (also accepted without the leading `l`):

| Address | Value |
| --- | --- |
| `lopentherm.ch_enable` | `0` / `1`, initially off |
| `lopentherm.supply_set` | 20–80 °C, initially 40 |
| `lopentherm.dhw_enable` | `0` / `1`, initially on |
| `lopentherm.dhw_set` | 30–60 °C, written only after a command |
| `lopentherm.max_modulation` | 0–100%, written only after a command |

Both CH enable and supply commands must be refreshed within 120 seconds;
otherwise the master clears the CH request. Settings are deliberately not
persisted. DHW remains independent of CH command expiry. The boiler's own
safety and frost protection remain authoritative.

## Telemetry

`opentherm.*`: connected, command_fresh, status, fault, ch_active,
dhw_active, flame, errors, ack_id; supply, return, dhw_temperature, outside,
storage, exhaust, heat_exchanger, pressure, dhw_flow, modulation,
flame_current; slave_config, fault_flags_code, fault_flags, oem_fault,
diagnostic_code, remote_parameter_flags, capacity_min_modulation,
capacity_kw, min_modulation, fan_speed, dhw_bounds, supply_bounds,
dhw_setpoint, max_supply_setpoint, slave_version, burner_starts,
ch_pump_starts, dhw_pump_starts, dhw_burner_starts and corresponding hours.
Packed fields retain both bytes; temperatures and pressure use signed f8.8,
exhaust uses signed integer. Each polled field has an `.updated_ms` local
publication (boot-relative last successful read). Values survive read failures;
consumers must check age and connected. Connected requires a status ACK
within 10 seconds. Negative/mismatched responses never update measurements.
Unsupported/failed data IDs and writes back off for 60 seconds.

Status is prioritized every second; telemetry and command writes are
interleaved. Response waiting is asynchronous via loopFast/process. The
upstream library still takes about 34 ms to transmit a frame and one second
in begin(); this is not a fully interrupt-driven transmitter.

## Future boiler_ctrl connection

The arbiter is unchanged. Configure its output enable address to
`lopentherm.ch_enable`, supply address to `lopentherm.supply_set`, on/off
values to `1`/`0`, and heartbeat below 120 seconds (recommended 30).
Leave relative-demand output unbound: heating demand and maximum burner
modulation are different quantities. Verify feedback semantics before
binding: `ch_active` is actual boiler state, not command acknowledgement.
Do not feed commanded state back as measured readiness.

## Verification

Build: `pio run -e hkl_ea8`. No upload or live device changes authorized.
Hardware acceptance: cold boot, status/negative ACK handling, command expiry,
CH/DHW operation, supported ID inventory and comparison against boiler display.
Pin/level routing and actual Viessmann behavior remain unverified until wired.

## Проверка поддерживаемых параметров

На странице `/#opentherm` нажмите «Запустить проверку», когда есть связь с котлом.
Кнопка «Обновить результат» перечитывает ход проверки и ответы.
Проверка проходит по всем 30 предусмотренным запросам чтения, включая те,
которые отключены в постоянном опросе. Обычные кадры статуса и команды идут
по прежнему расписанию. В список подтверждённых ID попадают только ответы READ-ACK.
DATA-INVALID, UNKNOWN-DATA-ID и тайм-аут отображаются отдельно.

Чтобы ограничить постоянный опрос, добавьте в конфигурацию мастера
`#define OPENTHERM_POLL_IDS 17, 18, 25`, заменив пример списком подтверждённых
ID из формы. Без этой строки модуль опрашивает все 30 параметров.
