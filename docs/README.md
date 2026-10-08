# Конфигурация MY_HOME

Справочник сгенерирован из исходного кода. Интерактивный редактор: [`index.html`](index.html). Для обновления выполните `python3 dev_tool/gen_docs.py`.

## Модули

### `src/module/AIR_TH.h`

| Параметр | Значение | Описание |
|---|---|---|
| `AIR_TH_ADDR` | `0x40` |  |
| `AIR_TH_ADDR` | `0x38` |  |
| `AHT1X_INIT_REG` | `0xE1` | initialization register, for AHT1x only |
| `AHT2X_INIT_REG` | `0xBE` | initialization register, for AHT2x only |
| `AHTXX_STATUS_REG` | `0x71` | read status byte register |
| `AHTXX_START_MEASUREMENT_REG` | `0xAC` | start measurement register |
| `AHTXX_SOFT_RESET_REG` | `0xBA` | soft reset register |
| `AHTXX_START_MEASUREMENT_CTRL` | `0x33` | measurement controls, suspect this is temperature & humidity DAC resolution |
| `AHTXX_START_MEASUREMENT_CTRL_NOP` | `0x00` | NOP control, send after any "AHTXX_START_MEASUREMENT_CTRL..." |
| `TRIGGER_TEMP_MEASURE_HOLD` | `0xE3` |  |
| `TRIGGER_HUMD_MEASURE_HOLD` | `0xE5` |  |
| `TRIGGER_TEMP_MEASURE_NOHOLD` | `0xF3` |  |
| `TRIGGER_HUMD_MEASURE_NOHOLD` | `0xF5` |  |
| `~~AIR_TH_ADDR~~` | `0x38` |  *(по умолчанию выключен)* |

### `src/module/analog.h`

| Параметр | Значение | Описание |
|---|---|---|
| `ANALOG_RESOLUTION` | `12` |  |
| `ANALOG_MAX` | `4095` |  |
| `ANALOG_RESOLUTION` | `10` |  |
| `ANALOG_MAX` | `1023` |  |

### `src/module/buttons.h`

| Параметр | Значение | Описание |
|---|---|---|
| `btn_max_list` | `3` |  |
| `BTN_MIN_INTERVAL` | `2` |  |

### `src/module/buttons_long.h`

| Параметр | Значение | Описание |
|---|---|---|
| `btn_max_list` | `3` |  |

### `src/module/dimer.h`

| Параметр | Значение | Описание |
|---|---|---|
| `DIMER_TIM_DIV` | `TIM_DIV256` |  |
| `DIMER_TIM_T` | `10` | 80MGz/(16^TIM_DIV * 50Gz * 2 * 255 * 1.06) |

### `src/module/ENS160.h`

| Параметр | Значение | Описание |
|---|---|---|
| `ENS160_OPMODE_REG` | `uint8_t(0x10)` | /< This 1-byte register sets the Operating Mode of the ENS160. |
| `ENS160_SLEEP_MODE` | `uint8_t(0x00)` | /< DEEP SLEEP mode (low power standby). |
| `ENS160_IDLE_MODE` | `uint8_t(0x01)` | /< IDLE mode (low-power). |
| `ENS160_STANDARD_MODE` | `uint8_t(0x02)` | /< STANDARD Gas Sensing Modes. |
| `ENS160_TEMP_IN_REG` | `uint8_t(0x13)` | /< This 2-byte register allows the host system to write ambient temperature data to ENS160 for compensation. |
| `ENS160_RH_IN_REG` | `uint8_t(0x15)` | /< This 2-byte register allows the host system to write relative humidity data to ENS160 for compensation. |

### `src/module/fpm_control.h`

| Параметр | Значение | Описание |
|---|---|---|
| `FPM_DEBUG_LEVEL` | `0` |  |

### `src/module/gpio_exp.h`

| Параметр | Значение | Описание |
|---|---|---|
| `TYPE_DIDGI` | `0` |  |
| `TYPE_PCF8574` | `1` |  |
| `TYPE_MCP23017` | `2` |  |
| `TYPE_PCA9555` | `3` |  |

### `src/module/ha_discovery.h`

| Параметр | Значение | Описание |
|---|---|---|
| `HA_DISCOVERY_MODULE_H` | `` |  |
| `HA_DISCOVERY_MAX_ENTITIES` | `32` |  |

### `src/module/JBD_BMS_.h`

| Параметр | Значение | Описание |
|---|---|---|
| `JBM_CHANGER_TIMER` | `50` |  |
| `MAX_NO_RESPONSE_COUNT` | `5` |  |
| `JBD_PKT_START` | `0xDD` |  |
| `JBD_PKT_END` | `0x77` |  |
| `JBD_CMD_READ` | `0xA5` |  |
| `JBD_CMD_WRITE` | `0x5A` |  |
| `JBD_CMD_HWINFO` | `0x03` |  |
| `JBD_CMD_CELLINFO` | `0x04` |  |
| `JBD_CMD_HWVER` | `0x05` |  |
| `JBD_CMD_ENTER_FACTORY` | `0x00` |  |
| `JBD_CMD_EXIT_FACTORY` | `0x01` |  |
| `JBD_CMD_CAP_REM` | `0xE0` | Set remaining capacity |
| `JBD_CMD_MOS` | `0xE1` | Set charging/discharging bitmask |
| `JBD_CMD_BALANCER` | `0xE2` | Enable/disable balancer |
| `JBD_MOS_CHARGE` | `0x01` |  |
| `JBD_MOS_DISCHARGE` | `0x02` |  |
| `JBD_ERRORS_SIZE` | `16` |  |
| `JBD_INPUT_BUFFER_SIZE` | `64` |  |
| `JBD_BMS_ON_CHANGE` | `\` |  |

### `src/module/kws_306l.h`

| Параметр | Значение | Описание |
|---|---|---|
| `KWS306L_BAUDRATE` | `9600` |  |
| `KWS306L_RX_PIN` | `16` |  |
| `KWS306L_TX_PIN` | `17` |  |
| `KWS306L_READ_PERIOD` | `30` |  |
| `KWS306L_GET_INT` | `0x03` |  |
| `KWS306L_WRITE_SINGLE` | `0x06` |  |
| `KWS306L_WRITE_MULTIPLE` | `0x10` |  |
| `KWS306L_addr_voltage_A` | `{0x00, 0x0E, 0x00, 0x01}` | 14 |
| `KWS306L_addr_voltage_B` | `{0x00, 0x0F, 0x00, 0x01}` | 15 |
| `KWS306L_addr_voltage_C` | `{0x00, 0x10, 0x00, 0x01}` | 16 |
| `KWS306L_addr_current_A` | `{0x00, 0x11, 0x00, 0x02}` | 17-18 |
| `KWS306L_addr_current_B` | `{0x00, 0x13, 0x00, 0x02}` | 19-20 |
| `KWS306L_addr_current_C` | `{0x00, 0x15, 0x00, 0x02}` | 21-22 |
| `KWS306L_addr_active_power_total` | `{0x00, 0x17, 0x00, 0x02}` | 23-24 |
| `KWS306L_addr_active_power_A` | `{0x00, 0x19, 0x00, 0x02}` | 25-26 |
| `KWS306L_addr_active_power_B` | `{0x00, 0x1B, 0x00, 0x02}` | 27-28 |
| `KWS306L_addr_active_power_C` | `{0x00, 0x1D, 0x00, 0x02}` | 29-30 |
| `KWS306L_addr_reactive_power_total` | `{0x00, 0x1F, 0x00, 0x02}` | 31-32 |
| `KWS306L_addr_reactive_power_A` | `{0x00, 0x21, 0x00, 0x02}` | 33-34 |
| `KWS306L_addr_reactive_power_B` | `{0x00, 0x23, 0x00, 0x02}` | 35-36 |
| `KWS306L_addr_reactive_power_C` | `{0x00, 0x25, 0x00, 0x02}` | 37-38 |
| `KWS306L_addr_apparent_power_total` | `{0x00, 0x27, 0x00, 0x02}` | 39-40 |
| `KWS306L_addr_apparent_power_A` | `{0x00, 0x29, 0x00, 0x02}` | 41-42 |
| `KWS306L_addr_apparent_power_B` | `{0x00, 0x2B, 0x00, 0x02}` | 43-44 |
| `KWS306L_addr_apparent_power_C` | `{0x00, 0x2D, 0x00, 0x02}` | 45-46 |
| `KWS306L_addr_power_factor_total` | `{0x00, 0x2F, 0x00, 0x01}` | 47 |
| `KWS306L_addr_power_factor_A` | `{0x00, 0x30, 0x00, 0x01}` | 48 |
| `KWS306L_addr_power_factor_B` | `{0x00, 0x31, 0x00, 0x01}` | 49 |
| `KWS306L_addr_power_factor_C` | `{0x00, 0x32, 0x00, 0x01}` | 50 |
| `KWS306L_addr_frequency` | `{0x00, 0x33, 0x00, 0x01}` | 51 |
| `KWS306L_addr_energy_total` | `{0x00, 0x34, 0x00, 0x02}` | 52-53 |
| `KWS306L_addr_energy_A` | `{0x00, 0x36, 0x00, 0x02}` | 54-55 |
| `KWS306L_addr_energy_B` | `{0x00, 0x38, 0x00, 0x02}` | 56-57 |
| `KWS306L_addr_energy_C` | `{0x00, 0x3A, 0x00, 0x02}` | 58-59 |
| `KWS306L_addr_temperature` | `{0x00, 0x3C, 0x00, 0x01}` | 60 |
| `KWS306L_addr_runtime` | `{0x00, 0x3D, 0x00, 0x01}` | 61 |
| `KWS306L_addr_alarm_status` | `{0x00, 0x3E, 0x00, 0x01}` | 62 |
| `KWS306L_addr_relay_status` | `{0x00, 0x3F, 0x00, 0x01}` | 63 |
| `KWS306L_addr_overvoltage` | `{0x00, 0x40, 0x00, 0x01}` | 64 |
| `KWS306L_addr_undervoltage` | `{0x00, 0x41, 0x00, 0x01}` | 65 |
| `KWS306L_addr_overcurrent` | `{0x00, 0x42, 0x00, 0x01}` | 66 |
| `KWS306L_addr_overpower` | `{0x00, 0x43, 0x00, 0x01}` | 67 |
| `KWS306L_addr_voltage_imbalance` | `{0x00, 0x44, 0x00, 0x01}` | 68 |
| `KWS306L_addr_current_imbalance` | `{0x00, 0x45, 0x00, 0x01}` | 69 |
| `KWS306L_addr_countdown` | `{0x00, 0x46, 0x00, 0x01}` | 70 |
| `KWS306L_addr_screensaver` | `{0x00, 0x47, 0x00, 0x01}` | 71 |
| `KWS306L_addr_over_temperature` | `{0x00, 0x48, 0x00, 0x01}` | 72 |
| `KWS306L_addr_over_electricity` | `{0x00, 0x49, 0x00, 0x02}` | 73-74 |
| `KWS306L_addr_clear_energy` | `{0x00, 0x4B, 0x00, 0x01}` | 75 |
| `KWS306L_addr_clear_timer` | `{0x00, 0x4C, 0x00, 0x01}` | 76 |
| `KWS306L_TYPE_R` | `0` | Read-only |
| `KWS306L_TYPE_RW` | `1` | Read/Write |
| `KWS306L_TYPE_W` | `2` | Write-only (command) |
| `KWS306L_koef_voltage` | `0.01` | raw / 100 |
| `KWS306L_koef_current` | `0.001` | raw / 1000 |
| `KWS306L_koef_power` | `0.1` | raw / 10 |
| `KWS306L_koef_power_factor` | `0.001` | raw / 1000 |
| `KWS306L_koef_frequency` | `0.01` | raw / 100 |
| `KWS306L_koef_energy` | `0.01` | raw / 100 |
| `KWS306L_koef_temperature` | `1.0` |  |
| `KWS306L_koef_runtime` | `1.0` |  |
| `KWS306L_koef_alarm_status` | `1.0` |  |
| `KWS306L_koef_relay_status` | `1.0` |  |
| `KWS306L_koef_overvoltage` | `0.1` | raw / 10 |
| `KWS306L_koef_undervoltage` | `0.1` | raw / 10 |
| `KWS306L_koef_overcurrent` | `0.01` | raw / 100 |
| `KWS306L_koef_overpower` | `0.01` | raw / 100 |
| `KWS306L_koef_voltage_imbalance` | `0.1` | raw / 10 |
| `KWS306L_koef_current_imbalance` | `0.1` | raw / 10 |
| `KWS306L_koef_countdown` | `1.0` |  |
| `KWS306L_koef_screensaver` | `1.0` |  |
| `KWS306L_koef_over_temperature` | `1.0` |  |
| `KWS306L_koef_over_electricity` | `1.0` |  |
| `KWS306L_unit_voltage` | `"V"` | Units |
| `KWS306L_unit_current` | `"A"` |  |
| `KWS306L_unit_power` | `"W"` |  |
| `KWS306L_unit_power_factor` | `""` |  |
| `KWS306L_unit_frequency` | `"Hz"` |  |
| `KWS306L_unit_energy` | `"kWh"` |  |
| `KWS306L_unit_temperature` | `"C"` |  |
| `KWS306L_unit_runtime` | `"min"` |  |
| `KWS306L_unit_alarm_status` | `""` |  |
| `KWS306L_unit_relay_status` | `""` |  |
| `KWS306L_unit_overvoltage` | `"V"` |  |
| `KWS306L_unit_undervoltage` | `"V"` |  |
| `KWS306L_unit_overcurrent` | `"A"` |  |
| `KWS306L_unit_overpower` | `"kW"` |  |
| `KWS306L_unit_voltage_imbalance` | `"V"` |  |
| `KWS306L_unit_current_imbalance` | `"A"` |  |
| `KWS306L_unit_countdown` | `"min"` |  |
| `KWS306L_unit_screensaver` | `"min"` |  |
| `KWS306L_unit_over_temperature` | `"C"` |  |
| `KWS306L_unit_over_electricity` | `"kWh"` |  |
| `KWS306L_PARAM_CNT` | `(sizeof(KWS306L_data_params) / sizeof(KWS306L_data_params[0]))` |  |
| `KWS306L_IDX_ALARM_STATUS` | `29U` | Must stay in sync with "Alarm Status" / "Relay Status" rows in KWS306L_data_params[] |
| `KWS306L_IDX_RELAY_STATUS` | `30U` |  |

### `src/module/logs.h`

| Параметр | Значение | Описание |
|---|---|---|
| `GS_LINE_IN_BATCH` | `10` |  |

### `src/module/motor_step.h`

| Параметр | Значение | Описание |
|---|---|---|
| `stepper` | `step_motors[index].motor` |  |

### `src/module/my_485.h`

| Параметр | Значение | Описание |
|---|---|---|
| `MY_485_H` | `` |  |

### `src/module/pca9685_.h`

| Параметр | Значение | Описание |
|---|---|---|
| `PCA9685_MAX_VALUE` | `0xFFF` |  |
| `PCA9685_FULL_ON` | `0xFFF` |  |
| `PCA9685_FULL_OFF` | `0x0` |  |

### `src/module/radio_.h`

| Параметр | Значение | Описание |
|---|---|---|
| `FIX_BAND` | `RADIO_BAND_FM` |  |

### `src/module/reSender/base.h`

| Параметр | Значение | Описание |
|---|---|---|
| `ReSenderModName` | `\` |  |
| `ReSenderModConfig` | `\` |  |
| `CaseReSenderModule` | `\` |  |

### `src/module/tac11xx.h`

| Параметр | Значение | Описание |
|---|---|---|
| `TAC11xx_BAUDRATE` | `9600` |  |
| `TAC11xx_RX_PIN` | `16` |  |
| `TAC11xx_TX_PIN` | `17` |  |
| `TAC11xx_READ_PERIOD` | `30` |  |
| `TAC11xx_GET_INT` | `0x03` |  |
| `TAC11xx_WRITE_SINGLE` | `0x06` |  |
| `TAC11XX_DEVICE_TAC` | `0` |  |
| `TAC11XX_DEVICE_KWS303L` | `1` |  |
| `TAC11xx_addr_voltage` | `{0x00, 0x00, 0x00, 0x02}` |  |
| `TAC11xx_addr_current` | `{0x00, 0x06, 0x00, 0x02}` |  |
| `TAC11xx_addr_active_power` | `{0x00, 0x0C, 0x00, 0x02}` |  |
| `TAC11xx_addr_reactive_power` | `{0x00, 0x12, 0x00, 0x02}` |  |
| `TAC11xx_addr_apparent_power` | `{0x00, 0x18, 0x00, 0x02}` |  |
| `TAC11xx_addr_frequency` | `{0x00, 0x2A, 0x00, 0x01}` |  |
| `TAC11xx_addr_active_power_demand` | `{0x00, 0x66, 0x00, 0x02}` |  |
| `TAC11xx_addr_reactive_power_demand` | `{0x00, 0x68, 0x00, 0x02}` |  |
| `TAC11xx_addr_apparent_power_demand` | `{0x00, 0x6A, 0x00, 0x02}` |  |
| `TAC11xx_addr_current_demand` | `{0x00, 0x6C, 0x00, 0x02}` |  |
| `TAC11xx_addr_import_active_power_demand` | `{0x00, 0x74, 0x00, 0x02}` |  |
| `TAC11xx_addr_export_active_power_demand` | `{0x00, 0x76, 0x00, 0x02}` |  |
| `TAC11xx_addr_total_import_active_energy` | `{0x04, 0x00, 0x00, 0x02}` |  |
| `TAC11xx_addr_total_export_active_energy` | `{0x04, 0x02, 0x00, 0x02}` |  |
| `TAC11xx_addr_total_active_energy` | `{0x04, 0x04, 0x00, 0x02}` |  |
| `TAC11xx_addr_total_import_reactive_energy` | `{0x04, 0x06, 0x00, 0x02}` |  |
| `TAC11xx_addr_total_export_reactive_energy` | `{0x04, 0x08, 0x00, 0x02}` |  |
| `TAC11xx_addr_total_reactive_energy` | `{0x04, 0x0A, 0x00, 0x02}` |  |
| `TAC11xx_koef_voltage` | `0.01` |  |
| `TAC11xx_koef_current` | `0.001` |  |
| `TAC11xx_koef_active_power` | `0.001` |  |
| `TAC11xx_koef_reactive_power` | `0.001` |  |
| `TAC11xx_koef_apparent_power` | `0.001` |  |
| `TAC11xx_koef_frequency` | `0.01` |  |
| `TAC11xx_koef_active_power_demand` | `0.001` |  |
| `TAC11xx_koef_reactive_power_demand` | `0.001` |  |
| `TAC11xx_koef_apparent_power_demand` | `0.001` |  |
| `TAC11xx_koef_current_demand` | `0.001` |  |
| `TAC11xx_koef_import_active_power_demand` | `0.001` |  |
| `TAC11xx_koef_export_active_power_demand` | `0.001` |  |
| `TAC11xx_koef_total_import_active_energy` | `0.01` |  |
| `TAC11xx_koef_total_export_active_energy` | `0.01` |  |
| `TAC11xx_koef_total_active_energy` | `0.01` |  |
| `TAC11xx_koef_total_import_reactive_energy` | `0.01` |  |
| `TAC11xx_koef_total_export_reactive_energy` | `0.01` |  |
| `TAC11xx_koef_total_reactive_energy` | `0.01` |  |
| `TAC11xx_unit_voltage` | `"V"` |  |
| `TAC11xx_unit_current` | `"A"` |  |
| `TAC11xx_unit_active_power` | `"kW"` |  |
| `TAC11xx_unit_reactive_power` | `"kVAR"` |  |
| `TAC11xx_unit_apparent_power` | `"kVA"` |  |
| `TAC11xx_unit_frequency` | `"Hz"` |  |
| `TAC11xx_unit_active_power_demand` | `"kW"` |  |
| `TAC11xx_unit_reactive_power_demand` | `"kVAR"` |  |
| `TAC11xx_unit_apparent_power_demand` | `"kVA"` |  |
| `TAC11xx_unit_current_demand` | `"A"` |  |
| `TAC11xx_unit_import_active_power_demand` | `"kW"` |  |
| `TAC11xx_unit_export_active_power_demand` | `"kW"` |  |
| `TAC11xx_unit_total_import_active_energy` | `"kWh"` |  |
| `TAC11xx_unit_total_export_active_energy` | `"kWh"` |  |
| `TAC11xx_unit_total_active_energy` | `"kWh"` |  |
| `TAC11xx_unit_total_import_reactive_energy` | `"kVARh"` |  |
| `TAC11xx_unit_total_export_reactive_energy` | `"kVARh"` |  |
| `TAC11xx_unit_total_reactive_energy` | `"kVARh"` |  |
| `TAC11xx_PARAM_CNT` | `(sizeof(TAC11xx_data_params) / sizeof(TAC11xx_data_params[0]))` |  |
| `TAC11xx_RELAY_PARAM` | `18` |  |

### `src/module/ws2812.h`

| Параметр | Значение | Описание |
|---|---|---|
| `color_cnt` | `5` |  |
| `BASE_COLORS_CNT` | `10` |  |
| `BLACK` | `0x000000` |  |
| `WHITE` | `0xFFFFFF` |  |

### `src/module/ws_didgi.h`

| Параметр | Значение | Описание |
|---|---|---|
| `max_color_count` | `7` |  |

## Общие параметры

### `config.h`

| Параметр | Значение | Описание |
|---|---|---|
| `VCC` | `3.3` |  |
| `wifi_ota` | `` | Нет файла |
| `wifi_update` | `` |  |
| `WIFI_SCAN_TIMEOUT` | `10000` |  |
| `WIFI_CONNECT_TIMEOUT` | `5500` |  |
| `MQTT_SERVER_DEFAULT` | `""` |  |
| `MQTT_RECONNECT_INTERVAL_MS` | `5000UL` |  |
| `MQTT_RECONNECT_MAX_INTERVAL_MS` | `60000UL` |  |
| `~~WIFI_STATUS_LED~~` | `16` |  *(по умолчанию выключен)* |
| `~~WIFI_POWER~~` | `45 /* мощность wifi 1 to 82. При большом значении могут быть проблемы с конектом. Если не задать то будет автоматически выставлятся от уровня сигнала*/` | #define WIFI_STATUS_LED 16 *(по умолчанию выключен)* |
| `~~WEB_REBOOTDIDGI_PINS~~` | `` | #define WIFI_STATUS_LED 16 #define WIFI_POWER 45 /* мощность wifi 1 to 82. При большом значении могут быть проблемы с конектом. Если не задать то будет автоматически выставлятся от уровня сигнала*/ *(по умолчанию выключен)* |
| `WEB_DEBUG` | `` | #define WIFI_STATUS_LED 16 #define WIFI_POWER 45 /* мощность wifi 1 to 82. При большом значении могут быть проблемы с конектом. Если не задать то будет автоматически выставлятся от уровня сигнала*/ #define WEB_REBOOTDIDGI_PINS |
| `~~Multicast~~` | `` |  *(по умолчанию выключен)* |
| `~~NetBios~~` | `` | #define Multicast *(по умолчанию выключен)* |
| `~~NOT_DEVISE_ON_DEBUG~~` | `` | Не грузить перефирию при дебаг режиме *(по умолчанию выключен)* |
| `SSDP_MODE` | `` | #define Multicast #define NetBios #define NOT_DEVISE_ON_DEBUG // Не грузить перефирию при дебаг режиме |
| `~~LLMNR~~` | `` |  *(по умолчанию выключен)* |
| `HTTP_PORT` | `80` | #define LLMNR |
| `~~TWO_CORE~~` | `` |  *(по умолчанию выключен)* |
| `~~ETHERNET_ENABLED~~` | `` | Ethernet configuration Uncomment and configure for Ethernet support *(по умолчанию выключен)* |
| `~~ETH_PHY_TYPE~~` | `ETH_PHY_LAN8720` | Ethernet configuration Uncomment and configure for Ethernet support #define ETHERNET_ENABLED Ethernet PHY Type: ETH_PHY_LAN8720, ETH_PHY_TLK110, ETH_PHY_JL1101 *(по умолчанию выключен)* |
| `~~ETH_PHY_ADDR~~` | `0` | Ethernet configuration Uncomment and configure for Ethernet support #define ETHERNET_ENABLED Ethernet PHY Type: ETH_PHY_LAN8720, ETH_PHY_TLK110, ETH_PHY_JL1101 #define ETH_PHY_TYPE ETH_PHY_LAN8720 Ethernet PHY Address (0 or 1) *(по умолчанию выключен)* |
| `~~ETH_PHY_MDC~~` | `23` | Ethernet configuration Uncomment and configure for Ethernet support #define ETHERNET_ENABLED Ethernet PHY Type: ETH_PHY_LAN8720, ETH_PHY_TLK110, ETH_PHY_JL1101 #define ETH_PHY_TYPE ETH_PHY_LAN8720 Ethernet PHY Address (0 or 1) #define ETH_PHY_ADDR 0 Ethernet MDC pin *(по умолчанию выключен)* |
| `~~ETH_PHY_MDIO~~` | `18` | Ethernet configuration Uncomment and configure for Ethernet support #define ETHERNET_ENABLED Ethernet PHY Type: ETH_PHY_LAN8720, ETH_PHY_TLK110, ETH_PHY_JL1101 #define ETH_PHY_TYPE ETH_PHY_LAN8720 Ethernet PHY Address (0 or 1) #define ETH_PHY_ADDR 0 Ethernet MDC pin #define ETH_PHY_MDC 23 Ethernet MDIO pin *(по умолчанию выключен)* |
| `~~ETH_PHY_POWER~~` | `-1` | Ethernet configuration Uncomment and configure for Ethernet support #define ETHERNET_ENABLED Ethernet PHY Type: ETH_PHY_LAN8720, ETH_PHY_TLK110, ETH_PHY_JL1101 #define ETH_PHY_TYPE ETH_PHY_LAN8720 Ethernet PHY Address (0 or 1) #define ETH_PHY_ADDR 0 Ethernet MDC pin #define ETH_PHY_MDC 23 Ethernet MDIO pin #define ETH_PHY_MDIO 18 Ethernet Power pin (-1 if not used) *(по умолчанию выключен)* |
| `~~ETH_CLK_MODE~~` | `ETH_CLOCK_GPIO17_OUT` | Ethernet configuration Uncomment and configure for Ethernet support #define ETHERNET_ENABLED Ethernet PHY Type: ETH_PHY_LAN8720, ETH_PHY_TLK110, ETH_PHY_JL1101 #define ETH_PHY_TYPE ETH_PHY_LAN8720 Ethernet PHY Address (0 or 1) #define ETH_PHY_ADDR 0 Ethernet MDC pin #define ETH_PHY_MDC 23 Ethernet MDIO pin #define ETH_PHY_MDIO 18 Ethernet Power pin (-1 if not used) #define ETH_PHY_POWER -1 Ethernet Clock mode: ETH_CLOCK_GPIO0_IN, ETH_CLOCK_GPIO0_OUT, ETH_CLOCK_GPIO16_OUT, ETH_CLOCK_GPIO17_OUT *(по умолчанию выключен)* |
| `SoftwareSerialPortPins0` | `(12, 14)` |  |
| `SoftwareSerial0` | `sserial0` |  |
| `ARDUHAL_LOG_LEVEL` | `5` |  |
| `CONFIG_ARDUHAL_LOG_COLORS` | `1` |  |
| `wifi_ssid` | `"MHOME-AP"` |  |
| `wifi_password` | `"12345678"` |  |
| `FILE_EDIT` | `` | + |
| `~~SDA~~` | `D2` |  *(по умолчанию выключен)* |
| `~~SCL~~` | `D1` | #define SDA D2 *(по умолчанию выключен)* |
| `~~SDA~~` | `21` |  *(по умолчанию выключен)* |
| `~~SCL~~` | `22` | #define SDA 21 *(по умолчанию выключен)* |
| `~~DEBUG_ENABLE~~` | `` |  *(по умолчанию выключен)* |
| `UN_drebizg` | `4` | // |
| `MIN_INTERVAL` | `1` | минимальный интервал в секундах |
| `T_PERIOD` | `10` | период кратности для опроса датчиков (раз в секунду) |
| `UART_SPEAD` | `115200` |  |
| `pulse_perion` | `10` | Через сколько опросов датчика/выключить включенный вывод |
| `maxLineCount` | `30` | ограничение количества в списках |
| `localAddrMaxCnt` | `100` | максимальное количество сохранных адресов |
| `~~PRESSURE_TYPE~~` | `2` | единица имерения давления 1-Pa 2-mm.rt.st *(по умолчанию выключен)* |
| `~~ESP_auth_def~~` | `` |  *(по умолчанию выключен)* |
| `~~MQTT_CLIENT~~` | `` | + *(по умолчанию выключен)* |
| `~~NARODMON_CLIENT~~` | `` | + *(по умолчанию выключен)* |
| `~~MODULE2MODULE~~` | `` | Протаколы #define MQTT_CLIENT //+ #define NARODMON_CLIENT //+ *(по умолчанию выключен)* |
| `~~PID_NAME~~` | `{"Kotel PID"}` |  *(по умолчанию выключен)* |
| `~~TERMOSTAT_NAME~~` | `{"test"}` | #define PID_NAME {"Kotel PID"} *(по умолчанию выключен)* |
| `~~WATCH_DOG~~` | `{"WatchDog"}` |  *(по умолчанию выключен)* |
| `~~MODES_NAME~~` | `{"MODES"}` | постраничная настройка переменных *(по умолчанию выключен)* |
| `~~PROGRESS_BAR_NAME~~` | `{"Progressbar"}` |  *(по умолчанию выключен)* |
| `RESENDER` | `{"Resender"}` | Пересылка сообщений между адресами(можно с протакола в протакол) + простые условия + логика |
| `~~JSON_PARSER~~` | `{"JSON" }` | связывает json и отдельные адреса (в работе) *(по умолчанию выключен)* |
| `CRONE_NAME` | `"CRONE"` | Планировщик |
| `LOGS` | `"LOGS"` | модуль для логирования локальных переменных |
| `MAX_LOGS_TASK` | `50` |  |
| `~~BTN_MIN_INTERVAL~~` | `2` | Управление кнопками *(по умолчанию выключен)* |
| `~~BUTTON_CTRL~~` | `{"BTN"}` | Управление кнопками #define BTN_MIN_INTERVAL 2 *(по умолчанию выключен)* |
| `~~BUTTON_LONG~~` | `{"BTN LONG"}` | Управление кнопками #define BTN_MIN_INTERVAL 2 #define BUTTON_CTRL {"BTN"} *(по умолчанию выключен)* |
| `~~COUNTER_PINS~~` | `{5,18}` | счетчик импульсов mode: LOW - по ризкому укровню HIGH - по высокому уровню CHANGE - по любому изменению FALLING - по падению RISING - по нарастанию *(по умолчанию выключен)* |
| `~~COUNTER_MODE~~` | `{CHANGE, CHANGE}` | счетчик импульсов mode: LOW - по ризкому укровню HIGH - по высокому уровню CHANGE - по любому изменению FALLING - по падению RISING - по нарастанию #define COUNTER_PINS {5,18} *(по умолчанию выключен)* |
| `~~COUNTER_NAME~~` | `{"in","out"}` | счетчик импульсов mode: LOW - по ризкому укровню HIGH - по высокому уровню CHANGE - по любому изменению FALLING - по падению RISING - по нарастанию #define COUNTER_PINS {5,18} #define COUNTER_MODE {CHANGE, CHANGE} *(по умолчанию выключен)* |
| `~~radio~~` | `2` | модуль радио приемника FM 1 - SI4703 2 - TEA5767 *(по умолчанию выключен)* |
| `~~TM1637_PINS~~` | `{{12,14}}` | 4-digit 7-Segment *(по умолчанию выключен)* |
| `~~TM1637_NAME~~` | `{"TM1637"}/**/` | 4-digit 7-Segment #define TM1637_PINS {{12,14}} *(по умолчанию выключен)* |
| `~~ANALOG_PINS~~` | `{ A5, A6, A7}` | Аналоговые входы *(по умолчанию выключен)* |
| `~~ANALOG_NAME~~` | `{"T","TDS in","TDS out"}/**/` | Аналоговые входы #define ANALOG_PINS  { A5, A6, A7} *(по умолчанию выключен)* |
| `~~ANALOG_TO_TEMPERATURE_A~~` | `3.822592456` | Аналоговые входы #define ANALOG_PINS  { A5, A6, A7} #define ANALOG_NAME {"T","TDS in","TDS out"}/**/ https://wiki.iarduino.ru/page/TDS-EC-i2c/ https://www.thinksrs.com/downloads/programs/Therm%20Calc/NTCCalibrator/NTCcalculator.htm https://www.electronicwings.com/arduino/thermistor-interfacing-with-arduino-uno https://www.ametherm.com/blog/thermistor/arduino-and-thermistors https://www.circuitbasics.com/arduino-thermistor-temperature-sensor-tutorial/ *(по умолчанию выключен)* |
| `~~ANALOG_TO_TEMPERATURE_B~~` | `-1.865400299` | Аналоговые входы #define ANALOG_PINS  { A5, A6, A7} #define ANALOG_NAME {"T","TDS in","TDS out"}/**/ https://wiki.iarduino.ru/page/TDS-EC-i2c/ https://www.thinksrs.com/downloads/programs/Therm%20Calc/NTCCalibrator/NTCcalculator.htm https://www.electronicwings.com/arduino/thermistor-interfacing-with-arduino-uno https://www.ametherm.com/blog/thermistor/arduino-and-thermistors https://www.circuitbasics.com/arduino-thermistor-temperature-sensor-tutorial/ #define ANALOG_TO_TEMPERATURE_A 3.822592456 *(по умолчанию выключен)* |
| `~~ANALOG_TO_TEMPERATURE_C~~` | `-9.693597682` | Аналоговые входы #define ANALOG_PINS  { A5, A6, A7} #define ANALOG_NAME {"T","TDS in","TDS out"}/**/ https://wiki.iarduino.ru/page/TDS-EC-i2c/ https://www.thinksrs.com/downloads/programs/Therm%20Calc/NTCCalibrator/NTCcalculator.htm https://www.electronicwings.com/arduino/thermistor-interfacing-with-arduino-uno https://www.ametherm.com/blog/thermistor/arduino-and-thermistors https://www.circuitbasics.com/arduino-thermistor-temperature-sensor-tutorial/ #define ANALOG_TO_TEMPERATURE_A 3.822592456 #define ANALOG_TO_TEMPERATURE_B -1.865400299 *(по умолчанию выключен)* |
| `~~ANALOG_TO_TEMPERATURE_R~~` | `10000` | in om *(по умолчанию выключен)* |
| `~~ANALOG_TO_TEMPERATURE_R_balast~~` | `470` | in om *(по умолчанию выключен)* |
| `~~DIDGI_PINS~~` | `{0,14}` | Цифровые входы cant use GPIO 6,7,8,11 for esp8266 *(по умолчанию выключен)* |
| `~~DIDGI_PINS~~` | `{ 16,13,0,10,2,14 }` | Цифровые входы cant use GPIO 6,7,8,11 for esp8266 #define DIDGI_PINS  {0,14} *(по умолчанию выключен)* |
| `~~DIDGI_PINS~~` | `{13, 0,10,14}` | Цифровые входы cant use GPIO 6,7,8,11 for esp8266 #define DIDGI_PINS  {0,14} #define DIDGI_PINS  { 16,13,0,10,2,14 } *(по умолчанию выключен)* |
| `~~DIDGI_PINS~~` | `{ 16,0,2 ,14}` | Цифровые входы cant use GPIO 6,7,8,11 for esp8266 #define DIDGI_PINS  {0,14} #define DIDGI_PINS  { 16,13,0,10,2,14 } #define DIDGI_PINS  {13, 0,10,14} *(по умолчанию выключен)* |
| `~~DIDGI_NAME~~` | `{"D0","D2"}/**/` | Цифровые входы cant use GPIO 6,7,8,11 for esp8266 #define DIDGI_PINS  {0,14} #define DIDGI_PINS  { 16,13,0,10,2,14 } #define DIDGI_PINS  {13, 0,10,14} #define DIDGI_PINS  { 16,0,2 ,14} *(по умолчанию выключен)* |
| `~~DIDGI_PINS~~` | `{9,0,10,14,2,13,12}` | Цифровые входы cant use GPIO 6,7,8,11 for esp8266 #define DIDGI_PINS  {0,14} #define DIDGI_PINS  { 16,13,0,10,2,14 } #define DIDGI_PINS  {13, 0,10,14} #define DIDGI_PINS  { 16,0,2 ,14} #define DIDGI_NAME {"D0","D2"}/**/ *(по умолчанию выключен)* |
| `~~DIDGI_PINS~~` | `{0,34, 5,25,26,27,32,33,35,14,12}` | Цифровые входы cant use GPIO 6,7,8,11 for esp8266 #define DIDGI_PINS  {0,14} #define DIDGI_PINS  { 16,13,0,10,2,14 } #define DIDGI_PINS  {13, 0,10,14} #define DIDGI_PINS  { 16,0,2 ,14} #define DIDGI_NAME {"D0","D2"}/**/ #define DIDGI_PINS  {9,0,10,14,2,13,12} *(по умолчанию выключен)* |
| `~~DIDGI_PINS~~` | `{14,12,13,0}` | WatchDog *(по умолчанию выключен)* |
| `~~DIDGI_PINS~~` | `{ 4,16,0,17,18,5 }` | esp32 *(по умолчанию выключен)* |
| `~~DIDGI_PINS~~` | `{0,4,5}` | esp32 #define DIDGI_PINS  { 4,16,0,17,18,5 } *(по умолчанию выключен)* |
| `~~DIDGI_PINS~~` | `{32,0,33,25,26,27,14,12}` | esp32 #define DIDGI_PINS  { 4,16,0,17,18,5 } #define DIDGI_PINS  {0,4,5} *(по умолчанию выключен)* |
| `~~DIDGI_PINS~~` | `{0,2}` | esp32 #define DIDGI_PINS  { 4,16,0,17,18,5 } #define DIDGI_PINS  {0,4,5} #define DIDGI_PINS  {32,0,33,25,26,27,14,12} *(по умолчанию выключен)* |
| `~~DIMER_ZC~~` | `D5` | dimer 220V (в разработке) *(по умолчанию выключен)* |
| `~~DIMER_OUT_CNT~~` | `1` | dimer 220V (в разработке) #define DIMER_ZC D5 *(по умолчанию выключен)* |
| `~~DIMER_OUT_PINS~~` | `{D7}` | dimer 220V (в разработке) #define DIMER_ZC D5 #define DIMER_OUT_CNT 1 *(по умолчанию выключен)* |
| `~~DIMER_OUT_PIN~~` | `D7` | dimer 220V (в разработке) #define DIMER_ZC D5 #define DIMER_OUT_CNT 1 #define DIMER_OUT_PINS {D7} *(по умолчанию выключен)* |
| `~~DIMER_NAME~~` | `"Dimer"` | dimer 220V (в разработке) #define DIMER_ZC D5 #define DIMER_OUT_CNT 1 #define DIMER_OUT_PINS {D7} #define DIMER_OUT_PIN D7 *(по умолчанию выключен)* |
| `~~DIMER_INTERRUPT_METHOD~~` | `RISING` | dimer 220V (в разработке) #define DIMER_ZC D5 #define DIMER_OUT_CNT 1 #define DIMER_OUT_PINS {D7} #define DIMER_OUT_PIN D7 #define DIMER_NAME "Dimer" *(по умолчанию выключен)* |
| `~~SERVO_PINS~~` | `{0}` | Сервопривод *(по умолчанию выключен)* |
| `~~SERVO_NAME~~` | `{"D0"}` | Сервопривод #define SERVO_PINS {0} *(по умолчанию выключен)* |
| `~~ENCODER_CNT~~` | `1` | PinA PinB Name="encoder"; PinA with interapt *(по умолчанию выключен)* |
| `~~ENCODER_TYPE2~~` | `` | PinA PinB Name="encoder"; PinA with interapt #define ENCODER_CNT 1 *(по умолчанию выключен)* |
| `~~ENCODER~~` | `{{13,10,"энкодер"}}` | PinA PinB Name="encoder"; PinA with interapt #define ENCODER_CNT 1 #define ENCODER_TYPE2 *(по умолчанию выключен)* |
| `~~ENCODER~~` | `{{16,17,"энкодер"}}` | PinA PinB Name="encoder"; PinA with interapt #define ENCODER_CNT 1 #define ENCODER_TYPE2 #define ENCODER {{13,10,"энкодер"}} *(по умолчанию выключен)* |
| `~~ENCODER~~` | `{{18,19,"энкодер"}}` | PinA PinB Name="encoder"; PinA with interapt #define ENCODER_CNT 1 #define ENCODER_TYPE2 #define ENCODER {{13,10,"энкодер"}} #define ENCODER {{16,17,"энкодер"}} *(по умолчанию выключен)* |
| `~~BME_280~~` | `{ 0x76 }` | * датчик температуры, влажности, давления. питание 3.3В(платки 6 пинов); питание 5В(платки 4 пинов) *(по умолчанию выключен)* |
| `~~BME_280_NAME~~` | `{"BME_280"}/**/` | * датчик температуры, влажности, давления. питание 3.3В(платки 6 пинов); питание 5В(платки 4 пинов) #define BME_280 { 0x76 } *(по умолчанию выключен)* |
| `~~BMP_180~~` | `{ 0x76 }` | датчик температуры, давления *(по умолчанию выключен)* |
| `~~BMP_180_NAME~~` | `{"BMP_180"}/**/` | датчик температуры, давления #define BMP_180 { 0x76 } *(по умолчанию выключен)* |
| `~~AIR_TH_MODE~~` | `2` | AIR_TH - влажность и температура mode: 0 - HDC1080 3.3v. 0x40 1 - HT21/SI7021 0x40 2 - AHT(AHT10/AHT15/AHT20/AHT21/AHT25/AM2301B/AM2311B) 0x38/0x39 *(по умолчанию выключен)* |
| `~~AIR_TH_ADDR~~` | `` | AIR_TH - влажность и температура mode: 0 - HDC1080 3.3v. 0x40 1 - HT21/SI7021 0x40 2 - AHT(AHT10/AHT15/AHT20/AHT21/AHT25/AM2301B/AM2311B) 0x38/0x39 #define AIR_TH_MODE 2 *(по умолчанию выключен)* |
| `~~AIR_TH_NAME~~` | `"AIR TH*"` | AIR_TH - влажность и температура mode: 0 - HDC1080 3.3v. 0x40 1 - HT21/SI7021 0x40 2 - AHT(AHT10/AHT15/AHT20/AHT21/AHT25/AM2301B/AM2311B) 0x38/0x39 #define AIR_TH_MODE 2 #define AIR_TH_ADDR *(по умолчанию выключен)* |
| `~~DHT_PIN~~` | `{ D2 }` | влажности и температуры *(по умолчанию выключен)* |
| `~~DHT_TYPE~~` | `{DHT11}` | влажности и температуры #define DHT_PIN { D2 } *(по умолчанию выключен)* |
| `~~DHT_NAME~~` | `{"DHT11"}/**/` | влажности и температуры #define DHT_PIN { D2 } #define DHT_TYPE {DHT11} *(по умолчанию выключен)* |
| `~~ENS160_ADDR~~` | `0x53` | ENS160 - качество воздух: Index (1-5); Total Volatile Organic Compounds; CO2 concentration нужно подключить напряжение 3.3В и Vin(5В) *(по умолчанию выключен)* |
| `~~ENS160_NAME~~` | `"ENS160" /**/` | ENS160 - качество воздух: Index (1-5); Total Volatile Organic Compounds; CO2 concentration нужно подключить напряжение 3.3В и Vin(5В) #define ENS160_ADDR 0x53 *(по умолчанию выключен)* |
| `~~GP2Y10_PINS_ANALOG~~` | `A0` | GP2Y10 - загрязнение воздуха, определяя концентрацию пыли в окружающей среде 301–500	250,5–500	Опасное 201–300	150,5–250,4	Очень нездоровое 151–200	55,5–150,4	Нездоровое 101–150	35,5–55,4	Нездоровое для чувствительных групп 51–100	12,1–35,4	Умеренное 0–50	0–12,0	Хорошее Значения индекса AQI	Концентрация частиц PM2.5	Качество воздуха Критерии загрязнённости воздуха микрочастицами пыли *(по умолчанию выключен)* |
| `~~GP2Y10_PINS_LED~~` | `0` | GP2Y10 - загрязнение воздуха, определяя концентрацию пыли в окружающей среде 301–500	250,5–500	Опасное 201–300	150,5–250,4	Очень нездоровое 151–200	55,5–150,4	Нездоровое 101–150	35,5–55,4	Нездоровое для чувствительных групп 51–100	12,1–35,4	Умеренное 0–50	0–12,0	Хорошее Значения индекса AQI	Концентрация частиц PM2.5	Качество воздуха Критерии загрязнённости воздуха микрочастицами пыли #define GP2Y10_PINS_ANALOG A0 *(по умолчанию выключен)* |
| `~~GP2Y10_NAME~~` | `"GP2Y10*"/**/` | GP2Y10 - загрязнение воздуха, определяя концентрацию пыли в окружающей среде 301–500	250,5–500	Опасное 201–300	150,5–250,4	Очень нездоровое 151–200	55,5–150,4	Нездоровое 101–150	35,5–55,4	Нездоровое для чувствительных групп 51–100	12,1–35,4	Умеренное 0–50	0–12,0	Хорошее Значения индекса AQI	Концентрация частиц PM2.5	Качество воздуха Критерии загрязнённости воздуха микрочастицами пыли #define GP2Y10_PINS_ANALOG A0 #define GP2Y10_PINS_LED 0 *(по умолчанию выключен)* |
| `~~ONE_WIRE_PORT~~` | `{ D3 }` |  *(по умолчанию выключен)* |
| `~~ONE_WIRE_NAME~~` | `{"ONE WIRE"}/**/` | #define ONE_WIRE_PORT { D3 } *(по умолчанию выключен)* |
| `~~GPIO_EXP~~` | `{{0x20,TYPE_MCP23017,"MCP23017"}}` | type: {addr,type,name} *(по умолчанию выключен)* |
| `~~GPIO_EXP~~` | `{{0x21,TYPE_PCF8574,"PCF8574*"}}` | type: {addr,type,name} #define GPIO_EXP {{0x20,TYPE_MCP23017,"MCP23017"}} *(по умолчанию выключен)* |
| `~~GPIO_EXP~~` | `{{0x21,TYPE_PCA9555,"PCA9555"}}` | type: {addr,type,name} #define GPIO_EXP {{0x20,TYPE_MCP23017,"MCP23017"}} #define GPIO_EXP {{0x21,TYPE_PCF8574,"PCF8574*"}} *(по умолчанию выключен)* |
| `~~GPIO_EXP~~` | `{{0x27,TYPE_MCP23017,"MCP23017"}}` | type: {addr,type,name} #define GPIO_EXP {{0x20,TYPE_MCP23017,"MCP23017"}} #define GPIO_EXP {{0x21,TYPE_PCF8574,"PCF8574*"}} #define GPIO_EXP {{0x21,TYPE_PCA9555,"PCA9555"}} *(по умолчанию выключен)* |
| `~~CCS811~~` | `{0x5a}` | качества воздуха eCO2: от 400 до 8 192 частей на миллион. Питание 3.3В *(по умолчанию выключен)* |
| `~~CCS811~~` | `{0x2f}` | качества воздуха eCO2: от 400 до 8 192 частей на миллион. Питание 3.3В #define CCS811 {0x5a} *(по умолчанию выключен)* |
| `~~CCS811_resert~~` | `{14}` | качества воздуха eCO2: от 400 до 8 192 частей на миллион. Питание 3.3В #define CCS811 {0x5a} #define CCS811 {0x2f} *(по умолчанию выключен)* |
| `~~CCS811_NAME~~` | `{"CCS811*"}` | качества воздуха eCO2: от 400 до 8 192 частей на миллион. Питание 3.3В #define CCS811 {0x5a} #define CCS811 {0x2f} #define CCS811_resert {14} *(по умолчанию выключен)* |
| `~~ADS1115_ADDR~~` | `{0}` | Модуль АЦП - не раотает *(по умолчанию выключен)* |
| `~~ADS1115_NAME~~` | `{"ADS1115*"}/**/` | Модуль АЦП - не раотает #define ADS1115_ADDR {0} *(по умолчанию выключен)* |
| `~~ADS1115_MODE~~` | `{2}` | Модуль АЦП - не раотает #define ADS1115_ADDR {0} #define ADS1115_NAME {"ADS1115*"}/**/ *(по умолчанию выключен)* |
| `~~MCP4017_INIT~~` | `` | ЦАП  0x2f http://www.kosmodrom.com.ua/el.php?name=MCP4017T-502E_LT http://www.kosmodrom.com.ua/el.php?name=MCP4018T-103E-LT http://www.kosmodrom.com.ua/el.php?name=MCP4017T-503ELT *(по умолчанию выключен)* |
| `~~MCP4017_NAME~~` | `"Resist"` | ЦАП  0x2f http://www.kosmodrom.com.ua/el.php?name=MCP4017T-502E_LT http://www.kosmodrom.com.ua/el.php?name=MCP4018T-103E-LT http://www.kosmodrom.com.ua/el.php?name=MCP4017T-503ELT #define MCP4017_INIT *(по умолчанию выключен)* |
| `~~BH1750_ADDR~~` | `{0}` | Датчик освещенности  x23(addr LOW) x5c(addr HIGH) *(по умолчанию выключен)* |
| `~~BH1750_NAME~~` | `{"BH1750*"}/**/` | Датчик освещенности  x23(addr LOW) x5c(addr HIGH) #define BH1750_ADDR {0} *(по умолчанию выключен)* |
| `~~VL53L0X_~~` | `` | Датчик растояния 0x29 *(по умолчанию выключен)* |
| `~~VL53L0X_NAME~~` | `"VL53L0X"` | Датчик растояния 0x29 #define VL53L0X_ *(по умолчанию выключен)* |
| `~~VL53L0X_TimingBudget~~` | `20000` | default = 33000; HIGH_SPEED = 20000; HIGH_ACCURACY = 200000 *(по умолчанию выключен)* |
| `~~VL53L0X_LONG_RANGE~~` | `` | Датчик растояния 0x29 #define VL53L0X_ #define VL53L0X_NAME "VL53L0X" #define VL53L0X_TimingBudget 20000 // default = 33000; HIGH_SPEED = 20000; HIGH_ACCURACY = 200000 *(по умолчанию выключен)* |
| `~~INA3221_COUNT~~` | `1` | Датчик тока/напряжения INA3221 (0x40) *(по умолчанию выключен)* |
| `~~INA3221_ADDR~~` | `{0}` | Датчик тока/напряжения INA3221 (0x40) #define INA3221_COUNT 1 *(по умолчанию выключен)* |
| `~~INA3221_NAME~~` | `"INA3221"/**/` | Датчик тока/напряжения INA3221 (0x40) #define INA3221_COUNT 1 #define INA3221_ADDR {0} *(по умолчанию выключен)* |
| `~~JBD_BMS_NAME~~` | `"LiFePo4"` | jbd-bms *(по умолчанию выключен)* |
| `~~JBD_BMS~~` | `Serial2` | jbd-bms #define JBD_BMS_NAME "LiFePo4" *(по умолчанию выключен)* |
| `~~PCA9685_ADDR~~` | `{0}` | PWM *(по умолчанию выключен)* |
| `~~PCA9685_NAME~~` | `{"PCA9685"}/**/` | PWM #define PCA9685_ADDR {0} *(по умолчанию выключен)* |
| `~~RC433_PINS~~` | `{D7}` |  *(по умолчанию выключен)* |
| `~~RC433_NAME~~` | `{"RC433"}/**/` | #define RC433_PINS {D7} *(по умолчанию выключен)* |
| `~~RDM6300_~~` | `Serial2` | RFID считыватель *(по умолчанию выключен)* |
| `~~RDM6300_NAME~~` | `"RDM6300*"/**/` | RFID считыватель #define RDM6300_  Serial2 *(по умолчанию выключен)* |
| `~~WS_COLOR_ORDER~~` | `GRB` |  *(по умолчанию выключен)* |
| `~~WS_CHIPSET~~` | `WS2811` | #define WS_COLOR_ORDER GRB *(по умолчанию выключен)* |
| `~~WS2812_PINS~~` | `{D3}` |  *(по умолчанию выключен)* |
| `~~WS2812_PINS~~` | `{}` | #define WS2812_PINS {D3} *(по умолчанию выключен)* |
| `~~WS2812_NAME~~` | `"WS2812*"` | #define WS2812_PINS {D3} #define WS2812_PINS {} *(по умолчанию выключен)* |
| `~~WS_DIDGI_PINS~~` | `D3` | Семсигметный вывод на основе WS2812 *(по умолчанию выключен)* |
| `~~WS_DIDGI_PINS~~` | `23` | Семсигметный вывод на основе WS2812 #define WS_DIDGI_PINS D3 *(по умолчанию выключен)* |
| `~~WS_DIDGI_NAME~~` | `"ws-Clock"` | Семсигметный вывод на основе WS2812 #define WS_DIDGI_PINS D3 #define WS_DIDGI_PINS 23 *(по умолчанию выключен)* |
| `~~WS_INDICATOR_PINS~~` | `23` |  *(по умолчанию выключен)* |
| `~~WS_INDICATOR_LESD~~` | `8` | #define WS_INDICATOR_PINS 23 *(по умолчанию выключен)* |
| `~~WS_INDICATOR_NAME~~` | `"ws-indicator"` | #define WS_INDICATOR_PINS 23 #define WS_INDICATOR_LESD 8 *(по умолчанию выключен)* |
| `~~ROLLER_BLINDS_COUNT~~` | `1` | FALLING – прерывание сработает, когда состояние вывода изменится с высокого уровня на низкий. RISING – прерывание сработает, когда состояние вывода изменится с низкого уровня на высокий CHANGE – прерывание будет срабатывать всякий раз, когда меняется состояние вывода false – чтение в ускоренном цикле контроллера(без прерывания с вклююченым анитидребезгом) метод прерывания параметры: pin_moto_dir, pin_moto_on, pin_move_counter, Interrupt_method_counter, end_min_stop, Interrupt_method_end,name * управление роликовыми ролетами *(по умолчанию выключен)* |
| `~~ROLLER_BLINDS~~` | `{{7,9,0,false,10,false,"roller blinds 1"}}` | FALLING – прерывание сработает, когда состояние вывода изменится с высокого уровня на низкий. RISING – прерывание сработает, когда состояние вывода изменится с низкого уровня на высокий CHANGE – прерывание будет срабатывать всякий раз, когда меняется состояние вывода false – чтение в ускоренном цикле контроллера(без прерывания с вклююченым анитидребезгом) метод прерывания параметры: pin_moto_dir, pin_moto_on, pin_move_counter, Interrupt_method_counter, end_min_stop, Interrupt_method_end,name * управление роликовыми ролетами #define ROLLER_BLINDS_COUNT 1 *(по умолчанию выключен)* |
| `~~ROLLER_BLINDS~~` | `{{6,8,14,false,11,false,"roller blinds 2"}}` | FALLING – прерывание сработает, когда состояние вывода изменится с высокого уровня на низкий. RISING – прерывание сработает, когда состояние вывода изменится с низкого уровня на высокий CHANGE – прерывание будет срабатывать всякий раз, когда меняется состояние вывода false – чтение в ускоренном цикле контроллера(без прерывания с вклююченым анитидребезгом) метод прерывания параметры: pin_moto_dir, pin_moto_on, pin_move_counter, Interrupt_method_counter, end_min_stop, Interrupt_method_end,name * управление роликовыми ролетами #define ROLLER_BLINDS_COUNT 1 #define ROLLER_BLINDS {{7,9,0,false,10,false,"roller blinds 1"}} *(по умолчанию выключен)* |
| `~~ROLLER_BLINDS~~` | `{{6,8,14,false,11,false,"roller blinds 2"}}` | FALLING – прерывание сработает, когда состояние вывода изменится с высокого уровня на низкий. RISING – прерывание сработает, когда состояние вывода изменится с низкого уровня на высокий CHANGE – прерывание будет срабатывать всякий раз, когда меняется состояние вывода false – чтение в ускоренном цикле контроллера(без прерывания с вклююченым анитидребезгом) метод прерывания параметры: pin_moto_dir, pin_moto_on, pin_move_counter, Interrupt_method_counter, end_min_stop, Interrupt_method_end,name * управление роликовыми ролетами #define ROLLER_BLINDS_COUNT 1 #define ROLLER_BLINDS {{7,9,0,false,10,false,"roller blinds 1"}} #define ROLLER_BLINDS {{6,8,14,false,11,false,"roller blinds 2"}} *(по умолчанию выключен)* |
| `~~MOTOR_STEP_TYPE~~` | `STEPPER2WIRE` |  *(по умолчанию выключен)* |
| `~~MOTOR_STEP~~` | `{{GStepper<MOTOR_STEP_TYPE>(100,10,12,13),"Motor1"}}` | #define MOTOR_STEP_TYPE STEPPER2WIRE *(по умолчанию выключен)* |
| `TIME_C` | `0` | 2 |
| `~~TIME_C_ADDR~~` | `0x68` | 0 - NO RTC URTCLIB_MODEL_DS1307 1 URTCLIB_MODEL_DS3231 2 URTCLIB_MODEL_DS3232 3 *(по умолчанию выключен)* |
| `~~FPM_CONTROL~~` | `"FPM"` | Сканер отпечатков пальцев *(по умолчанию выключен)* |
| `~~FPM_CONTROL_SERIAL~~` | `SoftwareSerial0` | Сканер отпечатков пальцев #define FPM_CONTROL "FPM" *(по умолчанию выключен)* |
| `~~TAC11xx_SERIAL~~` | `Serial2` | Счетчик электроэнергии TAC11xx/21xx *(по умолчанию выключен)* |
| `~~TAC11xx_MAX_CNT~~` | `3` | Счетчик электроэнергии TAC11xx/21xx #define TAC11xx_SERIAL Serial2 *(по умолчанию выключен)* |
| `KWS306L_SERIAL` | `Serial2` | Счетчик электроэнергии KWS-306L (3-фазный, Modbus RTU) Протокол: Modbus RTU, 9600 8N1, RS-485 Поддерживает чтение измерений (R), настройки (RW) и команды (W) RW параметры читаются отдельно: при старте и каждые 60 секунд W команды (Clear Energy, Clear Timer) доступны как кнопки Пример: |
| `KWS306L_MAX_CNT` | `1` |  |
| `~~MY_485~~` | `"MY_485"` | Модуль RS-485 для работы с устройствами air_control *(по умолчанию выключен)* |
| `~~MY_485_SERIAL~~` | `Serial2` | Модуль RS-485 для работы с устройствами air_control #define MY_485 "MY_485" *(по умолчанию выключен)* |
| `~~MY_485_BAUDRATE~~` | `9600` | Модуль RS-485 для работы с устройствами air_control #define MY_485 "MY_485" #define MY_485_SERIAL Serial2 *(по умолчанию выключен)* |
| `~~SCREEN_BTN~~` | `5` | OLED дисплей (в разработке) *(по умолчанию выключен)* |
| `~~SCREEN_NAME~~` | `"OLED"` | OLED дисплей (в разработке) #define SCREEN_BTN 5 *(по умолчанию выключен)* |
| `~~SCREEN_TYPE~~` | `U8G2_SSD1306_128X64_NONAME_F_SW_I2C - белая полоса справа в 2 px` | OLED дисплей (в разработке) #define SCREEN_BTN 5 #define SCREEN_NAME "OLED" *(по умолчанию выключен)* |
| `~~SCREEN_TYPE~~` | `U8G2_SSD1306_128X64_NONAME_1_SW_I2C - белая полоса справа в 2 px + режит горизонталь` | OLED дисплей (в разработке) #define SCREEN_BTN 5 #define SCREEN_NAME "OLED" #define SCREEN_TYPE U8G2_SSD1306_128X64_NONAME_F_SW_I2C - белая полоса справа в 2 px *(по умолчанию выключен)* |
| `~~SCREEN_TYPE~~` | `U8G2_SSD1306_128X64_NONAME_1_HW_I2C - не работвет` | OLED дисплей (в разработке) #define SCREEN_BTN 5 #define SCREEN_NAME "OLED" #define SCREEN_TYPE U8G2_SSD1306_128X64_NONAME_F_SW_I2C - белая полоса справа в 2 px #define SCREEN_TYPE U8G2_SSD1306_128X64_NONAME_1_SW_I2C - белая полоса справа в 2 px + режит горизонталь *(по умолчанию выключен)* |
| `~~SCREEN_TYPE~~` | `U8G2_SSD1306_128X64_NONAME_2_SW_I2C - белая полоса справа в 2 px` | OLED дисплей (в разработке) #define SCREEN_BTN 5 #define SCREEN_NAME "OLED" #define SCREEN_TYPE U8G2_SSD1306_128X64_NONAME_F_SW_I2C - белая полоса справа в 2 px #define SCREEN_TYPE U8G2_SSD1306_128X64_NONAME_1_SW_I2C - белая полоса справа в 2 px + режит горизонталь #define SCREEN_TYPE U8G2_SSD1306_128X64_NONAME_1_HW_I2C - не работвет *(по умолчанию выключен)* |
| `~~SCREEN_TYPE~~` | `U8G2_SSD1306_128X64_NONAME_2_HW_I2C  - не работвет` | OLED дисплей (в разработке) #define SCREEN_BTN 5 #define SCREEN_NAME "OLED" #define SCREEN_TYPE U8G2_SSD1306_128X64_NONAME_F_SW_I2C - белая полоса справа в 2 px #define SCREEN_TYPE U8G2_SSD1306_128X64_NONAME_1_SW_I2C - белая полоса справа в 2 px + режит горизонталь #define SCREEN_TYPE U8G2_SSD1306_128X64_NONAME_1_HW_I2C - не работвет #define SCREEN_TYPE U8G2_SSD1306_128X64_NONAME_2_SW_I2C - белая полоса справа в 2 px *(по умолчанию выключен)* |
| `~~SCREEN_TYPE~~` | `U8G2_SH1106_128X64_NONAME_F_SW_I2C` |  *(по умолчанию выключен)* |
| `~~SCREEN_DISPLAY~~` | `SCREEN_TYPE(U8G2_R0, /* clock=*/ SCL, /* data=*/ SDA, /* reset=*/ U8X8_PIN_NONE)` | #define SCREEN_TYPE U8G2_SH1106_128X64_NONAME_F_SW_I2C *(по умолчанию выключен)* |
| `~~SCREEN_TYPE~~` | `U8G2_SH1106_128X64_NONAME_F_HW_I2C` |  *(по умолчанию выключен)* |
| `~~SCREEN_DISPLAY~~` | `SCREEN_TYPE(U8G2_R0);` | #define SCREEN_TYPE U8G2_SH1106_128X64_NONAME_F_HW_I2C *(по умолчанию выключен)* |
| `~~SCREEN_TYPE~~` | `U8G2_SH1106_128X64_NONAME_F_HW_I2C` |  *(по умолчанию выключен)* |
| `~~SCREEN_DISPLAY~~` | `SCREEN_TYPE(U8G2_R2)` | #define SCREEN_TYPE U8G2_SH1106_128X64_NONAME_F_HW_I2C *(по умолчанию выключен)* |

## Профили устройств

### `src/configs/box_fingerprint.h`

| Параметр | Значение | Описание |
|---|---|---|
| `CONFIG_FILE` | `"box_fingerprint"` |  |
| `~~ESP32~~` | `` |  *(по умолчанию выключен)* |
| `RESENDER` | `{"Resender"}` | Пересылка сообщений между адресами(можно с протакола в протакол) + простые условия |
| `DIDGI_PINS` | `{0,32}` |  |
| `GPIO_EXP` | `{{0x27,TYPE_MCP23017,"MCP23017"}}` |  |
| `FPM_CONTROL` | `"FPM"` |  |
| `FPM_CONTROL_SERIAL` | `Serial2` |  |

### `src/configs/changer.h`

| Параметр | Значение | Описание |
|---|---|---|
| `CONFIG_FILE` | `"changer"` |  |
| `WEB_REBOOT` | `` |  |
| `UN_drebizg` | `4` |  |
| `TIME_C` | `0` |  |
| `CRONE_NAME` | `"CRONE"` | Планировщик |
| `LOGS` | `"LOGS"` | модуль для логирования локальных переменных |
| `MAX_LOGS_TASK` | `50` |  |
| `~~GPIO_EXP~~` | `{{0x27,TYPE_MCP23017,"MCP23017"}}` |  *(по умолчанию выключен)* |
| `~~INA3221_COUNT~~` | `1` | Датчик тока/напряжения INA3221 (0x40) *(по умолчанию выключен)* |
| `~~INA3221_ADDR~~` | `{0}` | Датчик тока/напряжения INA3221 (0x40) #define INA3221_COUNT 1 *(по умолчанию выключен)* |
| `~~INA3221_NAME~~` | `"INA3221"` | Датчик тока/напряжения INA3221 (0x40) #define INA3221_COUNT 1 #define INA3221_ADDR {0} *(по умолчанию выключен)* |
| `JBD_BMS_NAME` | `"LiFePo4"` |  |
| `JBD_BMS` | `Serial2` |  |
| `TAC11xx_SERIAL` | `Serial2` | Счетчик электроэнергии TAC11xx/21xx |
| `TAC11xx_MAX_CNT` | `3` |  |
| `CRONE_NAME` | `"CRONE"` | Планировщик |
| `SERVO_PINS` | `{13}` | servo |
| `ADS1115_ADDR` | `{0}` | Модуль АЦП - не раотает |
| `~~ADS1115_NAME~~` | `{"ADS1115*"}/**/` |  *(по умолчанию выключен)* |
| `ADS1115_MODE` | `{1}` | #define ADS1115_NAME {"ADS1115*"}/**/ |
| `DIDGI_PINS` | `{5, 18}` |  |
| `RESENDER` | `{"Resender"}` | Пересылка сообщений между адресами(можно с протакола в протакол) + простые условия + логика |

### `src/configs/didgi_big_clock.h`

| Параметр | Значение | Описание |
|---|---|---|
| `CONFIG_FILE` | `"didgi_big_clock"` |  |
| `RESENDER` | `{"Resender"}` | Пересылка сообщений между адресами(можно с протакола в протакол) + простые условия |
| `CRONE_NAME` | `"CRONE"` | Планировщик |
| `BH1750_ADDR` | `{0}` | Датчик освещенности |
| `BH1750_NAME` | `{"Light*"}/**/` |  |
| `WS_DIDGI_PINS` | `14` | Семсигметный вывод на основе WS2812 |
| `WS_DIDGI_NAME` | `"ws-Clock"` |  |
| `TIME_C` | `2` |  |
| `TIME_C_ADDR` | `0x68` | 0 - NO RTC URTCLIB_MODEL_DS1307 1 URTCLIB_MODEL_DS3231 2 URTCLIB_MODEL_DS3232 3 |

### `src/configs/didgi_clock.h`

| Параметр | Значение | Описание |
|---|---|---|
| `CONFIG_FILE` | `"didgi_clock"` |  |
| `RESENDER` | `{"Resender"}` | Пересылка сообщений между адресами(можно с протакола в протакол) + простые условия |
| `CRONE_NAME` | `"CRONE"` | Планировщик |
| `BH1750_ADDR` | `{0}` | Датчик освещенности |
| `BH1750_NAME` | `{"Light"}/**/` |  |
| `WS_COLOR_ORDER` | `GRB` | Семсигметный вывод на основе WS2812 |
| `WS_CHIPSET` | `WS2812` |  |
| `WS_DIDGI_PINS` | `2` |  |
| `WS_DIDGI_NAME` | `"ws-Clock"` |  |
| `TIME_C` | `2` |  |
| `TIME_C_ADDR` | `0x68` | 0 - NO RTC URTCLIB_MODEL_DS1307 1 URTCLIB_MODEL_DS3231 2 URTCLIB_MODEL_DS3232 3 |
| `~~ONE_WIRE_PORT~~` | `{ D4 }` |  *(по умолчанию выключен)* |
| `~~ONE_WIRE_NAME~~` | `{"ONE WIRE"}/**/` | #define ONE_WIRE_PORT { D4 } *(по умолчанию выключен)* |
| `~~MODES_NAME~~` | `{"MODES"}` | постраничная настройка параметров *(по умолчанию выключен)* |

### `src/configs/hkl_ea8.h`

| Параметр | Значение | Описание |
|---|---|---|
| `CONFIG_FILE` | `"hkl_ea8"` |  |
| `ETH_PHY_TYPE` | `ETH_PHY_LAN8720` | Ethernet configuration - LAN8720 PHY |
| `ETH_PHY_ADDR` | `0` |  |
| `ETH_PHY_MDC` | `23` |  |
| `ETH_PHY_MDIO` | `18` |  |
| `ETH_PHY_POWER` | `-1` |  |
| `ETH_CLK_MODE` | `ETH_CLOCK_GPIO17_OUT` |  |
| `ETH_DEFAULT_IP` | `192, 168, 1, 222` | Default static IP (empty for DHCP) |
| `ETH_DEFAULT_GATEWAY` | `192, 168, 1, 1` | Default gateway |
| `ETH_DEFAULT_SUBNET` | `255, 255, 255, 0` | Default subnet mask |
| `ETH_DEFAULT_DNS` | `192, 168, 1, 1` | Default DNS server |
| `MY_485` | `"MY_485"` |  |
| `MY_485_SERIAL` | `Serial2` |  |
| `MY_485_BAUDRATE` | `9600` |  |

### `src/configs/industrial_panel_eth01.h`

| Параметр | Значение | Описание |
|---|---|---|
| `CONFIG_FILE` | `"industrial_panel_eth01"` |  |
| `ETH_PHY_TYPE` | `ETH_PHY_LAN8720` | Wireless-Tag WT32-ETH01 / LAN8720 RMII. Ethernet only, DHCP by default. |
| `ETH_PHY_ADDR` | `1` |  |
| `ETH_PHY_MDC` | `23` |  |
| `ETH_PHY_MDIO` | `18` |  |
| `ETH_PHY_POWER` | `16` |  |
| `ETH_CLK_MODE` | `ETH_CLOCK_GPIO0_IN` |  |
| `NETWORK_PRIORITY_DEFAULT` | `NETWORK_PRIORITY_ETH_ONLY` |  |
| `DISABLE_WIFI_UPDATE` | `` |  |
| `MQTT_CLIENT` | `` |  |
| `MQTT_BUFFER_SIZE` | `1024` |  |
| `HA_DISCOVERY` | `` |  |
| `HA_DISCOVERY_MAX_ENTITIES` | `64` |  |
| `RS485_SHARED_BUS` | `` | Shared automatic-direction RS485 bus. |
| `TAC11xx_SERIAL` | `Serial2` |  |
| `TAC11xx_MAX_CNT` | `5` |  |
| `TAC11xx_BAUDRATE` | `9600` |  |
| `TAC11xx_RX_PIN` | `17` |  |
| `TAC11xx_TX_PIN` | `4` |  |
| `TAC11xx_READ_PERIOD` | `100` |  |
| `TAC11xx_DEFAULT_ADDRS` | `{001, 002, 003, 004, 005}` |  |
| `TAC11xx_DEFAULT_TYPES` | `{TAC11XX_DEVICE_TAC, TAC11XX_DEVICE_TAC, TAC11XX_DEVICE_TAC, TAC11XX_DEVICE_KWS303L, TAC11XX_DEVICE_KWS303L}` |  |
| `TAC11xx_DEFAULT_PARAM_MASKS` | `{39UL, 5UL, 5UL, 278535UL, 278535UL}` |  |
| `TAC11xx_DEFAULT_OUT_ADDR` | `"mmy_home/panel/power/meters"` |  |
| `KWS306L_SERIAL` | `Serial2` |  |
| `KWS306L_MAX_CNT` | `1` |  |
| `KWS306L_BAUDRATE` | `9600` |  |
| `KWS306L_RX_PIN` | `17` |  |
| `KWS306L_TX_PIN` | `4` |  |
| `KWS306L_READ_PERIOD` | `100` |  |
| `KWS306L_DEFAULT_ADDRS` | `{99}` |  |
| `KWS306L_DEFAULT_PARAM_MASKS` | `{896ULL}` |  |
| `KWS306L_DEFAULT_OUT_ADDR` | `"mmy_home/panel/power/kws306l"` |  |
| `I2C_SDA_PIN` | `33` | ADS1115 and pressure conversion through the existing ReSender formula module. |
| `I2C_SCL_PIN` | `32` |  |
| `ADS1115_ADDR` | `{0x48}` |  |
| `ADS1115_NAME` | `{"Pressure 4-20 mA"}` |  |
| `ADS1115_MODE` | `{1}` |  |
| `RESENDER` | `{"Panel recalc"}` |  |
| `RESENDER_DEFAULT_CONFIG` | `R"json([{"type":6,"addr":"lads1115-48.0","param":{"addr_out":"lpanel.pressure_before","mode":0,"var_a":0,"var_b":0,"var_c":2.5775,"var_d":-1.70115}},{"type":6,"addr":"lads1115-48.1","param":{"addr_out":"lpanel.pressure_after","mode":0,"var_a":0,"var_b":0,"var_c":2.5775,"var_d":-1.70115}},{"type":1,"addr":"lpanel.pressure_before","param":{"addr_out":"mmy_home/panel/pressure/before_filter"}},{"type":1,"addr":"lpanel.pressure_after","param":{"addr_out":"mmy_home/panel/pressure/after_filter"}},{"type":10,"addr":"lpanel.pressure_after","param":{"addr_out":"mmy_home/panel/pressure/delta","input2":"lpanel.pressure_before","mode":0,"mode_v1":1,"mode_v2":0}},{"type":14,"addr":"lpanel.geiger.rate_sample","param":{"addr_out":"mmy_home/panel/geiger/radiation","depth":10,"trim_lo":2,"trim_hi":2}}])json"` |  |
| `RESENDER_OUTPUTS` | `{ \` | Transport-neutral: {state_topic, name, unit, device_class}. Picked up by the EntityRegistry; HA Discovery (and any future bridge) publishes it. |
| `COUNTER_PINS` | `{35, 36, 39}` | Pulse inputs from the current schematic: two water meters and Geiger counter. GPIO35/36/39 are input-only; the board provides external input conditioning. |
| `COUNTER_MODE` | `{FALLING, FALLING, FALLING}` |  |
| `COUNTER_INPUT_MODE` | `{INPUT, INPUT, INPUT}` |  |
| `COUNTER_NAME` | `{"House water input", "Hygienic shower", "Geiger"}` |  |
| `COUNTER_INTERVAL` | `{10, 10, 10}` |  |
| `COUNTER_DIVISION` | `{1.0f, 1.0f, 1.0f}` |  |
| `COUNTER_RATE_DIVISION` | `{1.0f, 1.0f, 175.0f}` |  |
| `COUNTER_AVERAGE_SAMPLES` | `{1, 1, 1}` | Geiger: emit per-sample rate (no counter-side averaging). A ReSender trim_mean filter picks it up at lpanel.geiger.rate_sample, keeps a window of 10 samples, drops the 2 lowest and 2 highest outliers, and publishes the averaged middle (6 samples ≈ 60 s) to MQTT. |
| `COUNTER_ADDR_COUNTER` | `{"mmy_home/panel/water/in_pulses", "mmy_home/panel/water/hygienic_shower_pulses", "mmy_home/panel/geiger/pulses"}` |  |
| `COUNTER_ADDR_RECALC` | `{"mmy_home/panel/water/in_total", "mmy_home/panel/water/hygienic_shower_total", "mmy_home/panel/geiger/total_pulses"}` |  |
| `COUNTER_ADDR_RATE` | `{"mmy_home/panel/water/in_flow", "mmy_home/panel/water/hygienic_shower_flow", "lpanel.geiger.rate_sample"}` | Geiger goes to a local address so the trim_mean ReSender can filter it before it hits MQTT. See RESENDER_DEFAULT_CONFIG above. |
| `COUNTER_ADDR_RATE_RAW` | `{"lpanel.water.in_ppm", "lpanel.water.hygienic_shower_ppm", "mmy_home/panel/geiger/cpm"}` |  |
| `COUNTER_TOTAL_UNIT` | `{"L", "L", "pulses"}` |  |
| `COUNTER_RATE_UNIT` | `{"L/min", "L/min", "µSv/h"}` |  |
| `COUNTER_RATE_RAW_UNIT` | `{"pulses/min", "pulses/min", "CPM"}` |  |
| `COUNTER_HA_DEVICE_CLASS` | `{"water", "water", ""}` |  |

### `src/configs/kotel.h`

| Параметр | Значение | Описание |
|---|---|---|
| `CONFIG_FILE` | `"kotel"` |  |
| `PID_NAME` | `{"Kotel PID"}` |  |
| `ONE_WIRE_PORT` | `{ 0 }` |  |
| `GPIO_EXP` | `{{0x23, TYPE_MCP23017, "MCP23017"}}` |  |

### `src/configs/loft.h`

| Параметр | Значение | Описание |
|---|---|---|
| `CONFIG_FILE` | `"loft"` |  |
| `GPIO_EXP` | `{{0x20,TYPE_MCP23017,"MCP23017"}}` |  |
| `PCA9685_ADDR` | `{0}` | PWM |
| `PCA9685_NAME` | `{"PCA9685"}/**/` |  |
| `RC433_PINS` | `{D7}` |  |
| `RC433_NAME` | `{"RC433"}/**/` |  |
| `ONE_WIRE_PORT` | `{ D3 }` |  |
| `ONE_WIRE_NAME` | `{"1-WIRE"}/**/` |  |

### `src/configs/oled32.h`

| Параметр | Значение | Описание |
|---|---|---|
| `CONFIG_FILE` | `"oled32"` |  |
| `DIDGI_PINS` | `{0,4,5}` |  |
| `RESENDER` | `{"Resender"}` | Пересылка сообщений между адресами(можно с протакола в протакол) + простые условия |
| `ENCODER_CNT` | `1` | PinA PinB Name="encoder"; PinA with interapt |
| `ENCODER_TYPE2` | `` |  |
| `ENCODER` | `{{18,19,"энкодер"}}` |  |
| `BME_280` | `{ 0x76 }` | //датчик температуры, влажности, давления. питание 3.3В(платки 6 пинов); питание 5В(платки 4 пинов) |
| `BME_280_NAME` | `{"BME_280"}/**/` |  |
| `AIR_TH_MODE` | `0` | HDC1080 влажности и температуры. 3.3v |
| `AIR_TH_NAME` | `"hdc1080"` |  |
| `CCS811` | `{0x5a}` | //качества воздуха //eCO2: от 400 до 8 192 частей на миллион. Питание 3.3В |
| `CCS811_resert` | `{14}` |  |
| `CCS811_NAME` | `{"CCS811*"}` |  |
| `MCP4017_INIT` | `` | ЦАП 0x2f http://www.kosmodrom.com.ua/el.php?name=MCP4017T-502E_LT http://www.kosmodrom.com.ua/el.php?name=MCP4018T-103E-LT http://www.kosmodrom.com.ua/el.php?name=MCP4017T-503ELT |
| `MCP4017_NAME` | `"Resist"` |  |
| `BH1750_ADDR` | `{0}` | Датчик освещенности x23(addr LOW) x5c(addr HIGH) |
| `BH1750_NAME` | `{"BH1750"}/**/` |  |
| `VL53L0X_` | `` | Датчик растояния 0x29 |
| `VL53L0X_NAME` | `"VL53L0X"` |  |
| `~~VL53L0X_TimingBudget~~` | `20000` | default = 33000; HIGH_SPEED = 20000; HIGH_ACCURACY = 200000 *(по умолчанию выключен)* |
| `~~VL53L0X_LONG_RANGE~~` | `` | #define VL53L0X_TimingBudget 20000 // default = 33000; HIGH_SPEED = 20000; HIGH_ACCURACY = 200000 *(по умолчанию выключен)* |
| `RDM6300_` | `Serial2` | //RFID считыватель |
| `RDM6300_NAME` | `"RDM6300*"/**/` |  |
| `WS_COLOR_ORDER` | `GRB` |  |
| `WS_CHIPSET` | `WS2811` |  |
| `WS_INDICATOR_PINS` | `23` |  |
| `WS_INDICATOR_LESD` | `10` |  |
| `WS_INDICATOR_NAME` | `"ws-indicator"` |  |

### `src/configs/roller.h`

| Параметр | Значение | Описание |
|---|---|---|
| `CONFIG_FILE` | `"roller"` |  |
| `RESENDER` | `{"Resender"}` | Пересылка сообщений между адресами(можно с протакола в протакол) + простые условия |
| `~~CRONE_NAME~~` | `"CRONE"` | Планировщик *(по умолчанию выключен)* |
| `~~DIDGI_PINS~~` | `{ 0,9,10,14 }` | cant use GPIO 6,7,8,11 for esp8266 *(по умолчанию выключен)* |
| `~~SERVO_PINS~~` | `{0}` |  *(по умолчанию выключен)* |
| `~~SERVO_NAME~~` | `{"D0"}` | #define SERVO_PINS {0} *(по умолчанию выключен)* |
| `GPIO_EXP` | `{{0x20,TYPE_PCF8574,"PCF8574"}}` |  |
| `~~BH1750_ADDR~~` | `{0}` | Датчик освещенности *(по умолчанию выключен)* |
| `~~BH1750_NAME~~` | `{"BH1750*"}/**/` | Датчик освещенности #define BH1750_ADDR {0} *(по умолчанию выключен)* |
| `ROLLER_BLINDS_COUNT` | `1` | FALLING – прерывание сработает, когда состояние вывода изменится с высокого уровня на низкий. RISING – прерывание сработает, когда состояние вывода изменится с низкого уровня на высокий CHANGE – прерывание будет срабатывать всякий раз, когда меняется состояние вывода false – чтение в ускоренном цикле контроллера(без прерывания с вклююченым анитидребезгом) метод прерывания параметры: pin_moto_dir, pin_moto_on, pin_move_counter, Interrupt_method_counter, end_min_stop, Interrupt_method_end,name * управление роликовыми ролетами |
| `~~ROLLER_BLINDS~~` | `{{0,false,10,false,"roller blinds 1"}}` |  *(по умолчанию выключен)* |
| `ROLLER_BLINDS` | `{{14, RISING, 9, RISING, "roller blinds 2"}}` | #define ROLLER_BLINDS {{0,false,10,false,"roller blinds 1"}} |

### `src/configs/rs485_gateway_eth01.h`

| Параметр | Значение | Описание |
|---|---|---|
| `CONFIG_FILE` | `"rs485_gateway_eth01"` |  |
| `ETH_PHY_TYPE` | `ETH_PHY_LAN8720` | Wireless-Tag WT32-ETH01 / LAN8720 RMII |
| `ETH_PHY_ADDR` | `1` |  |
| `ETH_PHY_MDC` | `23` |  |
| `ETH_PHY_MDIO` | `18` |  |
| `ETH_PHY_POWER` | `16` |  |
| `ETH_CLK_MODE` | `ETH_CLOCK_GPIO0_IN` |  |
| `NETWORK_PRIORITY_DEFAULT` | `NETWORK_PRIORITY_ETH_ONLY` | Initial gateway mode: Ethernet only, DHCP by default |
| `DISABLE_WIFI_UPDATE` | `` |  |
| `MY_485` | `"MY_485"` |  |
| `MY_485_SERIAL` | `Serial2` |  |
| `MY_485_BAUDRATE` | `9600` |  |
| `MY_485_RX_PIN` | `5` |  |
| `MY_485_TX_PIN` | `17` |  |
| `MY_485_DE_PIN` | `33` |  |
| `MQTT_CLIENT` | `` |  |
| `MQTT_BUFFER_SIZE` | `1024` |  |
| `MQTT_SERVER_DEFAULT` | `"192.168.1.199"` |  |
| `HA_DISCOVERY` | `` |  |

### `src/configs/watch_dog.h`

| Параметр | Значение | Описание |
|---|---|---|
| `CONFIG_FILE` | `"watch_dog"` |  |
| `WATCH_DOG` | `{"WatchDog"}` |  |
| `DIDGI_PINS` | `{0, 13, 12 ,14}` |  |
| `TIME_C` | `0` |  |

### `src/configs/wather_filter.h`

| Параметр | Значение | Описание |
|---|---|---|
| `CONFIG_FILE` | `"wather_filter"` |  |
| `UN_drebizg` | `4` |  |
| `TIME_C` | `0` |  |
| `WIFI_STATUS_LED` | `5` |  |
| `CRONE_NAME` | `"CRONE"` | Планировщик |
| `LOGS` | `"LOGS"` | модуль для логирования локальных переменных |
| `MAX_LOGS_TASK` | `50` |  |
| `ANALOG_PINS` | `{ A6, A5, A7}` | Аналоговые входы |
| `ANALOG_NAME` | `{"T", "TDS in", "TDS out"}` |  |
| `DIDGI_PINS` | `{ 4, 16}` | 4 16 |
| `COUNTER_PINS` | `{23,18}` | 5 18 |
| `COUNTER_MODE` | `{CHANGE, CHANGE}` |  |
| `COUNTER_NAME` | `{"in", "out"}` |  |
| `RESENDER` | `{"Resender"}` | Пересылка сообщений между адресами(можно с протакола в протакол) + простые условия + логика |

## Система

### `src/base/config.h`

| Параметр | Значение | Описание |
|---|---|---|
| `VERSION` | `"3.5.2"` |  |
| `FR_NAME` | `"MHOME"` |  |
| `T_PERIOD` | `10` |  |
| `UART_SPEAD` | `115200` |  |
| `CONFIG_FILE` | `"base"` |  |
| `CONF_H` | `` |  |
| `PRESSURE_TYPE` | `2` |  |
| `PRESSURE_TXT_DEFINED` | `` |  |
| `PIN_WIRE_SDA` | `(4)` |  |
| `PIN_WIRE_SCL` | `(5)` |  |
| `LED_BUILTIN` | `16` |  |

### `src/base/config_f.h`

| Параметр | Значение | Описание |
|---|---|---|
| `CONF_CPP` | `` |  |

### `src/base/convert.h`

| Параметр | Значение | Описание |
|---|---|---|
| `CONVERT_TYPE` | `` |  |

### `src/base/define.h`

| Параметр | Значение | Описание |
|---|---|---|
| `elif` | `else if` |  |

### `src/base/delaySend.h`

| Параметр | Значение | Описание |
|---|---|---|
| `DELAY_SEND` | `` |  |

### `src/base/entity_registry.h`

| Параметр | Значение | Описание |
|---|---|---|
| `ENTITY_REGISTRY_H` | `` |  |
| `ENTITY_REGISTRY_MAX` | `48` |  |

### `src/base/EthernetMY.h`

| Параметр | Значение | Описание |
|---|---|---|
| `ETHERNET_MY` | `` |  |
| `ETH_PHY_POWER` | `-1` |  |

### `src/base/global.h`

| Параметр | Значение | Описание |
|---|---|---|
| `espClient` | `getNetworkClient()` |  |

### `src/base/helpers.h`

| Параметр | Значение | Описание |
|---|---|---|
| `HELPERS_H` | `` |  |

### `src/base/init.h`

| Параметр | Значение | Описание |
|---|---|---|
| `ANALOG_RESOLUTION` | `12` |  |
| `ANALOG_MAX` | `4095` |  |
| `CONFIG_DISABLE_HAL_LOCKS` | `1` |  |
| `ARDUHAL_LOG_LEVEL` | `0` |  |
| `TWO_CORE` | `` |  |
| `SDA` | `21` |  |
| `SCL` | `22` |  |
| `WiFiMode` | `WiFiMode_t` |  |
| `~~uint64~~` | `uint64_t` | #ifndef uint64 *(по умолчанию выключен)* |
| `set_wifi_power` | `esp_wifi_set_max_tx_power` |  |
| `getHeap` | `(String) ESP.getFreeHeap() + "/" + (String)ESP.getHeapSize()` |  |
| `FileFS` | `LittleFS` |  |
| `FS_Name` | `"LittleFS"` |  |
| `~~FileFS~~` | `SPIFFS` | #include <SPIFFS.h> FS* filesystem = &SPIFFS; *(по умолчанию выключен)* |
| `~~FS_Name~~` | `"SPIFFS"` | #include <SPIFFS.h> FS* filesystem = &SPIFFS; #define FileFS SPIFFS *(по умолчанию выключен)* |
| `getEntry` | `` |  |
| `entry` | `file` |  |
| `dir_name` | `entry.name` |  |
| `dir_size` | `entry.size()` |  |
| `dir_open_file` | `File f = FileFS.open("/config" + (String)dir.name())` |  |
| `ENC_TYPE_NONE` | `WIFI_AUTH_OPEN` |  |
| `ENC_TYPE_WEP` | `WIFI_AUTH_WEP` |  |
| `ENC_TYPE_TKIP` | `(WIFI_AUTH_WPA_PSK or WIFI_AUTH_WPA_WPA2_PSK)` |  |
| `ENC_TYPE_CCMP` | `(WIFI_AUTH_WPA2_PSK or WIFI_AUTH_WPA2_ENTERPRISE)` |  |
| `ISR_PREFIX` | `ICACHE_RAM_ATTR` |  |
| `ANALOG_RESOLUTION` | `10` |  |
| `ANALOG_MAX` | `1023` |  |
| `getHeap` | `(String) ESP.getFreeHeap()` |  |
| `set_wifi_power` | `system_phy_set_max_tpw` |  |
| `FS_Name` | `"LittleFS"` |  |
| `FileFS` | `LittleFS` |  |
| `getEntry` | `` |  |
| `entry` | `dir` |  |
| `dir_size` | `entry.fileSize()` |  |
| `dir_name` | `dir.fileName` |  |
| `dir_open_file` | `File f = dir.openFile("r");` |  |
| `ISR_PREFIX` | `ICACHE_RAM_ATTR` |  |
| `set_host` | `WiFi.hostname` |  |

### `src/base/mqtt_client.h`

| Параметр | Значение | Описание |
|---|---|---|
| `MQTT_BUFFER_SIZE` | `128` |  |

### `src/base/net_helper.h`

| Параметр | Значение | Описание |
|---|---|---|
| `NET_HELPER` | `` |  |

### `src/base/network_manager.h`

| Параметр | Значение | Описание |
|---|---|---|
| `NETWORK_MANAGER_H` | `` |  |

### `src/base/rs485_shared.h`

| Параметр | Значение | Описание |
|---|---|---|
| `RS485_SHARED_H` | `` |  |

### `src/base/web_server.h`

| Параметр | Значение | Описание |
|---|---|---|
| `WEB_SERVER` | `` |  |

### `src/base/WiFiMultiMY.h`

| Параметр | Значение | Описание |
|---|---|---|
| `WIFI_SCAN_TIMEOUT` | `5000` |  |
| `WIFI_CONNECT_TIMEOUT` | `WIFI_SCAN_TIMEOUT * 2` |  |
| `WIFI_TIMER_BITS` | `9` |  |
| `WiFiMode` | `WiFiMode_t` |  |
