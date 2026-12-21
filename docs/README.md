# Конфигурация MY_HOME

Справочник сгенерирован из исходного кода. Интерактивный редактор: [`index.html`](index.html). Для обновления выполните `python3 dev_tool/gen_docs.py`.

Параметры доступа и сетевые адреса установки исключены. Выбирайте готовую конфигурацию в [списке профилей](../README.md). Редактор показывает макросы заголовка без раскрытия вложенных включений.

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

### `src/module/boiler_ctrl.h`

| Параметр | Значение | Описание |
|---|---|---|
| `BOILER_CTRL_MAX_SOURCES` | `4` |  |
| `FBM_CONFIG_VERSION` | `2` |  |
| `FBM_CONFIG_PATH` | `"/config/boiler_ctrl.json"` |  |
| `FBM_CONFIG_TMP` | `"/config/boiler_ctrl.tmp"` |  |
| `FBM_CONFIG_BAK` | `"/config/boiler_ctrl.bak"` |  |
| `FBM_STATE_PATH` | `"/config/boiler_ctrl_state.json"` |  |
| `FBM_STATE_BAK` | `"/config/boiler_ctrl_state.bak"` |  |
| `FBM_JSON_BUF` | `6144` |  |
| `FBM_VALUE_PREFIX` | `"boiler_ctrl"` | Keep the module URL/config path stable, but expose a compact value namespace. |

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

### `src/module/floor_heating.h`

| Параметр | Значение | Описание |
|---|---|---|
| `FLOOR_HEATING_MAX_ZONES` | `12` |  |
| `FLOOR_HEATING_MAX_REMOTE_NODES` | `12` |  |
| `FLOOR_HEATING_FLOORS_PER_ZONE` | `3` |  |
| `FLOOR_HEATING_AIRS_PER_ZONE` | `3` |  |
| `FLOOR_HEATING_CONFIG_VERSION` | `1` |  |
| `FLOOR_HEATING_CONFIG_PATH` | `"/config/floor_heating.json"` |  |
| `FLOOR_HEATING_CONFIG_TMP` | `"/config/floor_heating.tmp"` |  |
| `FLOOR_HEATING_CONFIG_BAK` | `"/config/floor_heating.bak"` |  |
| `FLOOR_HEATING_STATE_PATH` | `"/config/floor_heating_state.json"` |  |
| `FLOOR_HEATING_STATE_BAK` | `"/config/floor_heating_state.bak"` |  |
| `FLOOR_HEATING_JSON_BUF` | `24576` |  |
| `FLOOR_HEATING_HTTP_BUF` | `16384` |  |
| `FH_Q_GOOD_STREAK` | `3` | consecutive valid samples required to recover |
| `FH_BAD_READ_TOLERANCE` | `3` | bad samples ignored before quality recovery resets |
| `FH_RATE_MAX_C_PER_S` | `0.5f` | sensors cannot jump faster than this |
| `FH_FLOOR_TARGET_MIN_C` | `20.0f` |  |
| `FH_FLOOR_TARGET_STEP_C` | `0.10f` |  |
| `FH_FLOOR_BALANCE_LIMIT_C` | `1.0f` |  |
| `FH_FLOOR_AIR_GAIN` | `1.5f` |  |
| `FH_FLOOR_BALANCE_GAIN` | `0.25f` |  |
| `FH_MANUAL_MAX_S` | `3600` | hard cap for any service override |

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

### `src/module/internal_sensors.h`

| Параметр | Значение | Описание |
|---|---|---|
| `INTERNAL_SENSORS_INTERVAL` | `10` |  |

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
| `KWS306L_IDX_ACTIVE_POWER_TOTAL` | `6U` | Must stay in sync with "Alarm Status" / "Relay Status" rows in KWS306L_data_params[] |
| `KWS306L_IDX_FREQUENCY` | `22U` |  |
| `KWS306L_IDX_ENERGY_TOTAL` | `23U` |  |
| `KWS306L_IDX_TEMPERATURE` | `27U` |  |
| `KWS306L_IDX_RUNTIME` | `28U` |  |
| `KWS306L_IDX_ALARM_STATUS` | `29U` |  |
| `KWS306L_IDX_RELAY_STATUS` | `30U` |  |
| `KWS306L_PARAM_MODE_REALTIME` | `1` |  |
| `KWS306L_PARAM_MODE_LOCAL` | `2` |  |
| `KWS306L_PARAM_MODE_COMMAND` | `3` |  |
| `KWS306L_PARAM_MODE_20_CYCLES` | `4` |  |
| `KWS306L_PARAM_MODE_60_CYCLES` | `5` |  |
| `KWS306L_SLOW_PARAM_CYCLES` | `1UL` |  |
| `KWS306L_AUX_PARAM_CYCLES` | `1UL` |  |
| `KWS306L_IDLE_ENERGY_PERIOD_MS` | `60000UL` |  |
| `KWS306L_IDLE_POWER_RAW` | `0` |  |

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
| `MY_485_NT18B07_SCAN_LAST_ADDR` | `16` |  |
| `MY_485_NT18B07_POLL_INTERVAL_MS` | `5000UL` |  |
| `MY_485_NT18B07_PROBE_INTERVAL_MS` | `30000UL` |  |
| `MY_485_NT18B07_RESPONSE_TIMEOUT_MS` | `250UL` |  |
| `MY_485_SENSOR_MQTT_HEARTBEAT_MS` | `300000UL` |  |
| `MY_485_NT18B07_CHANNEL_COUNT` | `7` |  |
| `MY_485_NT38D01_PROFILE` | `0` |  |
| `MY_485_NT38D01_AUTO_BAUD_UPGRADE` | `1` |  |
| `MY_485_KWS303L_ADDR` | `0` |  |
| `MY_485_KWS303L_NAME` | `"KWS-303L"` |  |

### `src/module/my_485/bind.h`

| Параметр | Значение | Описание |
|---|---|---|
| `MY_485_BIND_H` | `` |  |

### `src/module/my_485/curtain.h`

| Параметр | Значение | Описание |
|---|---|---|
| `MY_485_CURTAIN_H` | `` |  |

### `src/module/my_485/ha_discovery.h`

| Параметр | Значение | Описание |
|---|---|---|
| `MY_485_HA_DISCOVERY_H` | `` |  |

### `src/module/my_485/http.h`

| Параметр | Значение | Описание |
|---|---|---|
| `MY_485_HTTP_H` | `` |  |

### `src/module/my_485/nt18b07.h`

| Параметр | Значение | Описание |
|---|---|---|
| `MY_485_NT18B07_H` | `` |  |

### `src/module/my_485/protocol.h`

| Параметр | Значение | Описание |
|---|---|---|
| `MY_485_PROTOCOL_H` | `` |  |

### `src/module/my_485/relay.h`

| Параметр | Значение | Описание |
|---|---|---|
| `MY_485_RELAY_H` | `` |  |

### `src/module/my_home_link.h`

| Параметр | Значение | Описание |
|---|---|---|
| `MY_HOME_LINK_H` | `` |  |
| `MY_HOME_LINK_MAX_PEERS` | `12` |  |
| `MY_HOME_LINK_MAX_CHANNELS` | `24` |  |
| `MY_HOME_LINK_MAX_DISCOVERED` | `4` |  |
| `MY_HOME_LINK_PACKET_SIZE` | `64` |  |
| `MY_HOME_LINK_MQTT_ONLY_CHANNELS` | `1` |  |
| `MY_HOME_LINK_PORT` | `19777` |  |

### `src/module/opentherm.h`

| Параметр | Значение | Описание |
|---|---|---|
| `MY_HOME_OPENTHERM_H` | `` |  |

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

### `src/module/reSender/ntc.h`

| Параметр | Значение | Описание |
|---|---|---|
| `NTC_INVALID_TEMPERATURE` | `19.0f` |  |

### `src/module/system_metrics.h`

| Параметр | Значение | Описание |
|---|---|---|
| `SYSTEM_METRICS_H` | `` |  |
| `SYSTEM_CPU_STATS` | `` |  |

### `src/module/system_status.h`

| Параметр | Значение | Описание |
|---|---|---|
| `SYSTEM_STATUS_H` | `` |  |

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
| `TAC11xx_CURRENT_PARAM` | `1` |  |
| `TAC11xx_ACTIVE_POWER_PARAM` | `2` |  |
| `TAC11xx_TOTAL_ACTIVE_ENERGY_PARAM` | `14` |  |
| `TAC11xx_RELAY_PARAM` | `18` |  |
| `TAC11xx_POWER_FACTOR_PARAM` | `19` |  |
| `TAC11xx_TEMPERATURE_PARAM` | `20` |  |
| `TAC11xx_RUNTIME_PARAM` | `21` |  |
| `TAC11xx_ALARM_STATUS_PARAM` | `22` |  |
| `TAC11xx_PARAM_MODE_REALTIME` | `1` |  |
| `TAC11xx_PARAM_MODE_LOCAL` | `2` |  |
| `TAC11xx_PARAM_MODE_COMMAND` | `3` |  |
| `TAC11xx_PARAM_MODE_20_CYCLES` | `4` |  |
| `TAC11xx_PARAM_MODE_60_CYCLES` | `5` |  |
| `TAC11xx_SLOW_PARAM_CYCLES` | `1UL` |  |
| `TAC11xx_AUX_PARAM_CYCLES` | `1UL` |  |
| `TAC11xx_SMART_IDLE_ENERGY_PERIOD_MS` | `60000UL` |  |
| `TAC11xx_SMART_IDLE_POWER_RAW` | `0` |  |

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
| `NETWORK_ETHERNET_ONLY` | `` |  |
| `NETWORK_WIFI_ONLY` | `` |  |
| `ETHERNET_ONLY` | `` | Compatibility alias for existing platform guards. |
| `NETWORK_PRIORITY_DEFAULT` | `NETWORK_PRIORITY_ETH_ONLY` |  |
| `NETWORK_PRIORITY_DEFAULT` | `NETWORK_PRIORITY_ETH` | The only supported dual-interface policy: Ethernet primary, WiFi fallback. |
| `NETWORK_PRIORITY_DEFAULT` | `NETWORK_PRIORITY_WIFI_ONLY` |  |
| `SYSTEM_SUPERVISOR` | `` |  |
| `SYSTEM_SUPERVISOR_TIMEOUT_MS` | `45000UL` |  |
| `VCC` | `3.3` |  |
| `wifi_ota` | `` | Нет файла |
| `wifi_update` | `` |  |
| `WIFI_SCAN_TIMEOUT` | `10000` |  |
| `WIFI_CONNECT_TIMEOUT` | `5500` |  |
| `MQTT_RECONNECT_INTERVAL_MS` | `5000UL` |  |
| `MQTT_RECONNECT_MAX_INTERVAL_MS` | `60000UL` |  |
| `MY_HOME_LINK_MAX_PEERS` | `12` |  |
| `MY_HOME_LINK_MAX_CHANNELS` | `24` |  |
| `MY_HOME_LINK_MAX_DISCOVERED` | `4` |  |
| `MY_HOME_LINK_PACKET_SIZE` | `64` |  |
| `MY_HOME_LINK_MQTT_ONLY_CHANNELS` | `1` |  |
| `MY_HOME_LINK_MQTT_ONLY_CHANNELS` | `0` |  |
| `FLOOR_HEATING_BOILER_FEEDBACK_DEFAULT` | `0` |  |
| `~~WIFI_STATUS_LED~~` | `16` |  *(по умолчанию выключен)* |
| `WEB_DEBUG` | `` |  |
| `WEB_COREDUMP` | `` |  |
| `~~Multicast~~` | `` |  *(по умолчанию выключен)* |
| `~~NetBios~~` | `` | #define Multicast *(по умолчанию выключен)* |
| `~~NOT_DEVISE_ON_DEBUG~~` | `` | Не грузить перефирию при дебаг режиме *(по умолчанию выключен)* |
| `SSDP_MODE` | `` |  |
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
| `~~INTERNAL_SENSORS~~` | `` | Внутренние датчики и диагностика ESP32. Выберите один или несколько источников данных: *(по умолчанию выключен)* |
| `~~INTERNAL_SENSORS_TEMPERATURE~~` | `` | Внутренние датчики и диагностика ESP32. Выберите один или несколько источников данных: #define INTERNAL_SENSORS *(по умолчанию выключен)* |
| `~~INTERNAL_SENSORS_HALL~~` | `` | только классический ESP32 *(по умолчанию выключен)* |
| `~~INTERNAL_SENSORS_EFUSE~~` | `` | eFuse MAC, ревизия, package и ADC calibration *(по умолчанию выключен)* |
| `~~INTERNAL_SENSORS_BROWNOUT~~` | `` | признак последнего сброса по просадке питания *(по умолчанию выключен)* |
| `~~INTERNAL_SENSORS_INTERVAL~~` | `10` | Внутренние датчики и диагностика ESP32. Выберите один или несколько источников данных: #define INTERNAL_SENSORS #define INTERNAL_SENSORS_TEMPERATURE #define INTERNAL_SENSORS_HALL       // только классический ESP32 #define INTERNAL_SENSORS_EFUSE      // eFuse MAC, ревизия, package и ADC calibration #define INTERNAL_SENSORS_BROWNOUT   // признак последнего сброса по просадке питания *(по умолчанию выключен)* |
| `~~ANALOG_TO_TEMPERATURE_A~~` | `3.822592456` | Внутренние датчики и диагностика ESP32. Выберите один или несколько источников данных: #define INTERNAL_SENSORS #define INTERNAL_SENSORS_TEMPERATURE #define INTERNAL_SENSORS_HALL       // только классический ESP32 #define INTERNAL_SENSORS_EFUSE      // eFuse MAC, ревизия, package и ADC calibration #define INTERNAL_SENSORS_BROWNOUT   // признак последнего сброса по просадке питания #define INTERNAL_SENSORS_INTERVAL 10 https://wiki.iarduino.ru/page/TDS-EC-i2c/ https://www.thinksrs.com/downloads/programs/Therm%20Calc/NTCCalibrator/NTCcalculator.htm https://www.electronicwings.com/arduino/thermistor-interfacing-with-arduino-uno https://www.ametherm.com/blog/thermistor/arduino-and-thermistors https://www.circuitbasics.com/arduino-thermistor-temperature-sensor-tutorial/ *(по умолчанию выключен)* |
| `~~ANALOG_TO_TEMPERATURE_B~~` | `-1.865400299` | Внутренние датчики и диагностика ESP32. Выберите один или несколько источников данных: #define INTERNAL_SENSORS #define INTERNAL_SENSORS_TEMPERATURE #define INTERNAL_SENSORS_HALL       // только классический ESP32 #define INTERNAL_SENSORS_EFUSE      // eFuse MAC, ревизия, package и ADC calibration #define INTERNAL_SENSORS_BROWNOUT   // признак последнего сброса по просадке питания #define INTERNAL_SENSORS_INTERVAL 10 https://wiki.iarduino.ru/page/TDS-EC-i2c/ https://www.thinksrs.com/downloads/programs/Therm%20Calc/NTCCalibrator/NTCcalculator.htm https://www.electronicwings.com/arduino/thermistor-interfacing-with-arduino-uno https://www.ametherm.com/blog/thermistor/arduino-and-thermistors https://www.circuitbasics.com/arduino-thermistor-temperature-sensor-tutorial/ #define ANALOG_TO_TEMPERATURE_A 3.822592456 *(по умолчанию выключен)* |
| `~~ANALOG_TO_TEMPERATURE_C~~` | `-9.693597682` | Внутренние датчики и диагностика ESP32. Выберите один или несколько источников данных: #define INTERNAL_SENSORS #define INTERNAL_SENSORS_TEMPERATURE #define INTERNAL_SENSORS_HALL       // только классический ESP32 #define INTERNAL_SENSORS_EFUSE      // eFuse MAC, ревизия, package и ADC calibration #define INTERNAL_SENSORS_BROWNOUT   // признак последнего сброса по просадке питания #define INTERNAL_SENSORS_INTERVAL 10 https://wiki.iarduino.ru/page/TDS-EC-i2c/ https://www.thinksrs.com/downloads/programs/Therm%20Calc/NTCCalibrator/NTCcalculator.htm https://www.electronicwings.com/arduino/thermistor-interfacing-with-arduino-uno https://www.ametherm.com/blog/thermistor/arduino-and-thermistors https://www.circuitbasics.com/arduino-thermistor-temperature-sensor-tutorial/ #define ANALOG_TO_TEMPERATURE_A 3.822592456 #define ANALOG_TO_TEMPERATURE_B -1.865400299 *(по умолчанию выключен)* |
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
| `~~ROLLER_BLINDS_COUNT~~` | `1` | FALLING – прерывание сработает, когда состояние вывода изменится с высокого уровня на низкий. RISING – прерывание сработает, когда состояние вывода изменится с низкого уровня на высокий CHANGE – прерывание будет срабатывать всякий раз, когда меняется состояние вывода false – чтение в ускоренном цикле контроллера(без прерывания с вклююченым анитидребезгом) метод прерывания Interrupt_method_end,name параметры: pin_moto_dir, pin_moto_on, pin_move_counter, Interrupt_method_counter, end_min_stop, * управление роликовыми ролетами *(по умолчанию выключен)* |
| `~~ROLLER_BLINDS~~` | `{{7,9,0,false,10,false,"roller blinds 1"}}` | FALLING – прерывание сработает, когда состояние вывода изменится с высокого уровня на низкий. RISING – прерывание сработает, когда состояние вывода изменится с низкого уровня на высокий CHANGE – прерывание будет срабатывать всякий раз, когда меняется состояние вывода false – чтение в ускоренном цикле контроллера(без прерывания с вклююченым анитидребезгом) метод прерывания Interrupt_method_end,name параметры: pin_moto_dir, pin_moto_on, pin_move_counter, Interrupt_method_counter, end_min_stop, * управление роликовыми ролетами #define ROLLER_BLINDS_COUNT 1 *(по умолчанию выключен)* |
| `~~ROLLER_BLINDS~~` | `{{6,8,14,false,11,false,"roller blinds 2"}}` | FALLING – прерывание сработает, когда состояние вывода изменится с высокого уровня на низкий. RISING – прерывание сработает, когда состояние вывода изменится с низкого уровня на высокий CHANGE – прерывание будет срабатывать всякий раз, когда меняется состояние вывода false – чтение в ускоренном цикле контроллера(без прерывания с вклююченым анитидребезгом) метод прерывания Interrupt_method_end,name параметры: pin_moto_dir, pin_moto_on, pin_move_counter, Interrupt_method_counter, end_min_stop, * управление роликовыми ролетами #define ROLLER_BLINDS_COUNT 1 #define ROLLER_BLINDS {{7,9,0,false,10,false,"roller blinds 1"}} *(по умолчанию выключен)* |
| `~~ROLLER_BLINDS~~` | `{{6,8,14,false,11,false,"roller blinds 2"}}` | FALLING – прерывание сработает, когда состояние вывода изменится с высокого уровня на низкий. RISING – прерывание сработает, когда состояние вывода изменится с низкого уровня на высокий CHANGE – прерывание будет срабатывать всякий раз, когда меняется состояние вывода false – чтение в ускоренном цикле контроллера(без прерывания с вклююченым анитидребезгом) метод прерывания Interrupt_method_end,name параметры: pin_moto_dir, pin_moto_on, pin_move_counter, Interrupt_method_counter, end_min_stop, * управление роликовыми ролетами #define ROLLER_BLINDS_COUNT 1 #define ROLLER_BLINDS {{7,9,0,false,10,false,"roller blinds 1"}} #define ROLLER_BLINDS {{6,8,14,false,11,false,"roller blinds 2"}} *(по умолчанию выключен)* |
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

### `src/configs/boards/hkl_ea8_io.h`

| Параметр | Значение | Описание |
|---|---|---|
| `HKL_EA8_IO_H` | `` |  |
| `I2C_SDA_PIN` | `4` | HKL-EA8 hardware profile. Logical channel assignments remain runtime-configurable. |
| `I2C_SCL_PIN` | `5` |  |
| `MY_485_RX_PIN` | `14` |  |
| `MY_485_TX_PIN` | `13` |  |
| `GPIO_EXP` | `\` | PCF8574 outputs are active-low; inputs are reported active-low by the board. |
| `DIDGI_PINS` | `{12}` | The active buzzer is controlled by a dedicated direct GPIO channel. |
| `DIDGI_NAME` | `"HKL-EA8 buzzer"` |  |
| `DIDGI_URL` | `"buzzer"` |  |
| `DIDGI_CONFIG_ADDR` | `0xEA` |  |
| `DIDGI_DEFAULT_ROLE` | `0x00` |  |
| `DIDGI_DEFAULT_INVERT` | `0x00` |  |
| `DIDGI_DEFAULT_MODE` | `0x00` |  |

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

### `src/configs/dingtian_dt_r002.h`

| Параметр | Значение | Описание |
|---|---|---|
| `CONFIG_FILE` | `"dingtian_dt_r002"` |  |
| `NETWORK_ETHERNET_ONLY` | `` | Dingtian DT-R002: ESP32 + JL1101 Ethernet. |
| `NETWORK_PRIORITY_DEFAULT` | `NETWORK_PRIORITY_ETH_ONLY` |  |
| `ETH_PHY_TYPE` | `ETH_PHY_JL1101` |  |
| `ETH_PHY_ADDR` | `1` | Dingtian DT-R002 JL1101 lives at PHY address 1 (Tasmota default) |
| `ETH_PHY_MDC` | `23` |  |
| `ETH_PHY_MDIO` | `18` |  |
| `ETH_PHY_POWER` | `0` |  |
| `ETH_CLK_MODE` | `ETH_CLOCK_GPIO17_OUT` |  |
| `ETH_STATUS_LED` | `32` |  |
| `ETH_STATUS_LED_INVERTED` | `` |  |
| `MQTT_CLIENT` | `` |  |
| `MQTT_BUFFER_SIZE` | `1024` |  |
| `HA_DISCOVERY` | `` |  |
| `DIDGI_NAME` | `"dt_r002_io"` | Relays 1/2 drive the two motor directions; inputs are the two local switches. |
| `DIDGI_PINS` | `{16, 2, 36, 39}` |  |
| `DIDGI_DEFAULT_ROLE` | `0b1100` |  |
| `DIDGI_DEFAULT_MODE` | `0` |  |
| `DIDGI_DEFAULT_INVERT` | `0` |  |
| `TAC11xx_DISABLED_FOR_BRINGUP` | `` | KWS-303L on the onboard half-duplex RS-485 interface. NOTE: Serial2 is remapped onto GPIO1/3 which are also the USB-service UART0 pins. Enabling TAC11xx therefore kills the USB serial console; keep it off during bring-up and re-enable once Ethernet is confirmed working. |
| `RS485_SHARED_BUS` | `` |  |
| `TAC11xx_SERIAL` | `Serial2` |  |
| `TAC11xx_MAX_CNT` | `1` |  |
| `TAC11xx_BAUDRATE` | `9600` |  |
| `TAC11xx_RX_PIN` | `3` |  |
| `TAC11xx_TX_PIN` | `1` |  |
| `TAC11xx_DE_PIN` | `33` |  |
| `TAC11xx_DEFAULT_ADDRS` | `{1}` |  |
| `TAC11xx_DEFAULT_TYPES` | `{TAC11XX_DEVICE_KWS303L}` |  |
| `TAC11xx_DEFAULT_PARAM_MASKS` | `{278543UL}` |  |
| `TAC11xx_DEFAULT_OUT_ADDR` | `"mmy_home/panel/power/kws303l"` |  |

### `src/configs/hkl_ea8.h`

| Параметр | Значение | Описание |
|---|---|---|
| `CONFIG_FILE` | `"hkl_ea8"` |  |

### `src/configs/hkl_ea8_base.h`

| Параметр | Значение | Описание |
|---|---|---|
| `HKL_EA8_BASE_H` | `` |  |
| `NETWORK_ETHERNET_ONLY` | `` | Ethernet-only production profile. SSDP, WebSocket and the browser file manager stay enabled. |
| `NETWORK_PRIORITY_DEFAULT` | `NETWORK_PRIORITY_ETH_ONLY` |  |
| `ETH_PHY_TYPE` | `ETH_PHY_LAN8720` | Ethernet configuration - LAN8720 PHY |
| `ETH_PHY_ADDR` | `0` |  |
| `ETH_PHY_MDC` | `23` |  |
| `ETH_PHY_MDIO` | `18` |  |
| `ETH_PHY_POWER` | `-1` |  |
| `ETH_CLK_MODE` | `ETH_CLOCK_GPIO17_OUT` |  |
| `MY_485` | `` |  |
| `MY_485_SERIAL` | `Serial2` |  |
| `MY_485_BAUDRATE` | `9600` |  |
| `MY_485_NT18B07` | `` |  |
| `MY_485_NT18B07_CHANNEL_COUNT` | `7` |  |
| `MY_485_NT18B07_SCAN_LAST_ADDR` | `16` |  |
| `MY_485_NT38D01_PROFILE` | `0` | NT38D01 profile: 0 = 4800 baud, 1 = 9600 baud. |
| `MY_HOME_LINK` | `` | Direct MY_HOME node-to-node link. Runtime role, peers and channels are stored in LittleFS. |
| `DISABLE_MQTT` | `` | MQTT and MQTT-based Home Assistant discovery are disabled for this profile. |
| `SYSTEM_SUPERVISOR` | `` |  |
| `SYSTEM_SUPERVISOR_TIMEOUT_MS` | `45000UL` |  |
| `FLOOR_HEATING` | `` | Floor heating controller. Zones, valves, sensors and runtime links live in LittleFS. |
| `FLOOR_HEATING_BOILER_FEEDBACK_DEFAULT` | `0` | Set to 1 in a device config when an independent boiler-ready feedback path is available. The runtime web setting can temporarily override this. |
| `SYSTEM_STATUS` | `` |  |
| `INTERNAL_SENSORS` | `` | Chip diagnostics shown in the main values page. |
| `INTERNAL_SENSORS_TEMPERATURE` | `` |  |
| `INTERNAL_SENSORS_EFUSE` | `` |  |
| `INTERNAL_SENSORS_BROWNOUT` | `` |  |
| `INTERNAL_SENSORS_INTERVAL` | `10` |  |

### `src/configs/hkl_ea8_master.h`

| Параметр | Значение | Описание |
|---|---|---|
| `HKL_EA8_MASTER_H` | `` |  |
| `CONFIG_FILE` | `"hkl_ea8_master"` |  |
| `BOILER_CTRL` | `` |  |
| `BOILER_CTRL_SMALL_DEMAND_LOAD` | `1.0f` |  |
| `BOILER_CTRL_SMALL_DEMAND_DELAY_S` | `180` |  |
| `OPENTHERM` | `` | Dedicated OpenTherm transport on the exposed HMI/1-Wire header. |
| `OPENTHERM_IN_PIN` | `15` |  |
| `OPENTHERM_OUT_PIN` | `16` |  |
| `OPENTHERM_POLL_IDS` | `3, 5, 6, 15, 17, 25, 26, 33, 35, 48, 49, 56, 57, 115, 125` |  |

### `src/configs/hkl_ea8_slave.h`

| Параметр | Значение | Описание |
|---|---|---|
| `HKL_EA8_SLAVE_H` | `` |  |
| `CONFIG_FILE` | `"hkl_ea8_slave"` |  |
| `LOOP_CORE0_STACK_BYTES` | `(18 * 1024)` |  |
| `LOOP_CORE1_STACK_BYTES` | `(14 * 1024)` |  |
| `HEAP_FAILURE_DIAGNOSTICS` | `` |  |
| `WEB_VALUES_STATIC_BUFFER` | `` |  |

### `src/configs/industrial_panel_eth01.h`

| Параметр | Значение | Описание |
|---|---|---|
| `CONFIG_FILE` | `"industrial_panel_eth01"` |  |
| `NETWORK_ETHERNET_ONLY` | `` | Wireless-Tag WT32-ETH01 / LAN8720 RMII. Ethernet only, DHCP by default. |
| `ETH_PHY_TYPE` | `ETH_PHY_LAN8720` |  |
| `ETH_PHY_ADDR` | `1` |  |
| `ETH_PHY_MDC` | `23` |  |
| `ETH_PHY_MDIO` | `18` |  |
| `ETH_PHY_POWER` | `16` |  |
| `ETH_PHY_ENABLE_PIN` | `16` |  |
| `ETH_CLK_MODE` | `ETH_CLOCK_GPIO17_OUT` |  |
| `ETH_BEGIN_POWER` | `-1` |  |
| `ETH_BEGIN_CLK_MODE` | `ETH_CLOCK_GPIO17_OUT` |  |
| `NETWORK_PRIORITY_DEFAULT` | `NETWORK_PRIORITY_ETH_ONLY` |  |
| `~~ETH_PHY_PROBE~~` | `` | Diagnostic one-shot: toggles GPIO16 visibly and samples GPIO0 for RMII REF_CLK activity before ETH.begin(). Enable while chasing a dead PHY. 2026-11-13 probe on this board: GPIO0 ones=993/1000, 8 transitions -> no 50 MHz REF_CLK; LAN8720 or its 25 MHz crystal is dead, needs rework. *(по умолчанию выключен)* |
| `WEB_VALUES_PAGE_CAPACITY` | `4096` |  |
| `RS485_SHARED_BUS` | `` | Shared automatic-direction RS485 bus. |
| `TAC11xx_SERIAL` | `Serial2` |  |
| `TAC11xx_MAX_CNT` | `15` |  |
| `TAC11xx_BAUDRATE` | `9600` |  |
| `TAC11xx_RX_PIN` | `5` |  |
| `TAC11xx_TX_PIN` | `4` |  |
| `TAC11xx_READ_PERIOD` | `100` |  |
| `TAC11xx_SMART_KWS_SCAN` | `` |  |
| `TAC11xx_SMART_TAC_SCAN` | `` |  |
| `TAC11xx_REQUIRE_TOTAL_ACTIVE_ENERGY` | `` |  |
| `TAC11xx_SMART_IDLE_ENERGY_PERIOD_MS` | `60000UL` |  |
| `TAC11xx_SMART_IDLE_POWER_RAW` | `0` |  |
| `TAC11xx_SHARED_PARAM_MASK` | `((1UL << 0) \| (1UL << 5) \| (1UL << 20))` |  |
| `TAC11xx_DEFAULT_SHARED_GROUPS` | `{1, 1, 1, 0}` |  |
| `TAC11xx_SLOW_PARAM_MASK` | `((1UL << 0) \| (1UL << 5))` |  |
| `TAC11xx_SLOW_PARAM_CYCLES` | `20UL` |  |
| `TAC11xx_AUX_PARAM_MASK` | `((1UL << 20) \| (1UL << 21) \| (1UL << 22))` |  |
| `TAC11xx_AUX_PARAM_CYCLES` | `60UL` |  |
| `TAC11xx_DEFAULT_ADDRS` | `{001, 002, 003, 000}` |  |
| `TAC11xx_DEFAULT_TYPES` | `{TAC11XX_DEVICE_TAC, TAC11XX_DEVICE_TAC, TAC11XX_DEVICE_TAC, TAC11XX_DEVICE_TAC}` |  |
| `TAC11xx_DEFAULT_PARAM_MASKS` | `{16399UL, 16399UL, 16389UL, 16384UL}` | Bits: 0=V, 1=I, 2=P_active, 3=P_reactive, 14=Total_active_energy, 18=Relay. Addr 001 — generator output. Addr 002 — inverter output. Both TAC (no relay). Relay bit (18) is effective only when the address is configured as KWS-303L. |
| `TAC11xx_DEFAULT_OUT_ADDR` | `"mmy_home/panel/power/meters"` |  |
| `KWS306L_SERIAL` | `Serial2` |  |
| `KWS306L_MAX_CNT` | `1` |  |
| `KWS306L_BAUDRATE` | `9600` |  |
| `KWS306L_RX_PIN` | `5` |  |
| `KWS306L_TX_PIN` | `4` |  |
| `KWS306L_READ_PERIOD` | `100` |  |
| `~~KWS306L_SMART_SCAN~~` | `` | disabled: skipped reads leave HA entities "unknown" when load is 0 *(по умолчанию выключен)* |
| `KWS306L_REQUIRE_TOTAL_ACTIVE_ENERGY` | `` | #define KWS306L_SMART_SCAN  // disabled: skipped reads leave HA entities "unknown" when load is 0 |
| `KWS306L_IDLE_ENERGY_PERIOD_MS` | `60000UL` |  |
| `KWS306L_IDLE_POWER_RAW` | `0` |  |
| `KWS306L_SLOW_PARAM_MASK` | `((1ULL << 0) \| (1ULL << 1) \| (1ULL << 2) \| (1ULL << 22))` |  |
| `KWS306L_SLOW_PARAM_CYCLES` | `20UL` |  |
| `KWS306L_AUX_PARAM_MASK` | `((1ULL << 27) \| (1ULL << 28) \| (1ULL << 29))` |  |
| `KWS306L_AUX_PARAM_CYCLES` | `60UL` |  |
| `KWS306L_DEFAULT_ADDRS` | `{004}` |  |
| `KWS306L_DEFAULT_PARAM_MASKS` | `{1199587327ULL}` | Bits per KWS306L_data_params[] — per-phase + totals + relay: 0..2  V A/B/C          3..5  I A/B/C 6 P_act_total          7..9  P_act A/B/C 10 P_react_total       11..13 P_react A/B/C 23 E_total             24..26 E A/B/C 30 Relay_status |
| `KWS306L_DEFAULT_OUT_ADDR` | `"mmy_home/panel/power/kws306l"` |  |
| `I2C_SDA_PIN` | `33` | ADS1115 and pressure conversion through ReSender. |
| `I2C_SCL_PIN` | `32` |  |
| `ADS1115_ADDR` | `{0x48}` |  |
| `ADS1115_NAME` | `{"Pressure 4-20 mA"}` |  |
| `ADS1115_MODE` | `{1}` |  |
| `ADS1115_SPIKE_CHANNEL` | `2` |  |
| `ADS1115_SPIKE_THRESHOLD_MV` | `250` |  |
| `RESENDER` | `{"Panel recalc"}` |  |
| `RESENDER_DEFAULT_CONFIG` | `R"json([{"type":3,"addr":"lads1115-48.3","param":{"addr_out":"lpanel.pressure","in_min":0.5,"in_max":4.5,"out_min":0,"out_max":12.2366,"publish_value":1,"unit":"atm"}},{"type":14,"addr":"lpanel.geiger.rate_sample","param":{"addr_out":"lpanel.geiger.radiation","depth":12,"trim_lo":4,"trim_hi":4,"publish_value":1,"unit":"µSv/h"}}])json"` |  |
| `RESENDER_DEFAULT_EXTRA_RULE` | `R"json({"type":3,"addr":"lads1115-48.2","param":{"addr_out":"lpanel.pressure_ch2","in_min":0.5,"in_max":4.5,"out_min":0,"out_max":6.8046,"publish_value":1,"unit":"atm"}})json"` | AIN2: 100 psi = 6.8046 atm; входные напряжения калибруются в Panel recalc. |
| `RESENDER_OUTPUTS` | `{ \` | Transport-neutral: {state_topic, name, unit, device_class}. Picked up by the EntityRegistry; HA Discovery (and any future bridge) publishes it. |
| `COUNTER_PINS` | `{35, 36, 39}` | Pulse inputs from the current schematic: two water meters and Geiger counter. GPIO35/36/39 are input-only; the board provides external input conditioning. |
| `COUNTER_MODE` | `{FALLING, FALLING, FALLING}` |  |
| `COUNTER_INPUT_MODE` | `{INPUT, INPUT, INPUT}` |  |
| `COUNTER_MIN_PULSE_INTERVAL_US` | `{0UL, 0UL, 500UL}` |  |
| `COUNTER_NAME` | `{"House water input", "Hygienic shower", "Geiger"}` |  |
| `COUNTER_INTERVAL` | `{10, 10, 5}` |  |
| `COUNTER_DIVISION` | `{205.83333f, 1.0f, 1.0f}` | House water input: 1235 pulses = 6 L, therefore 205.83333 pulses/L. |
| `COUNTER_RATE_DIVISION` | `{205.83333f, 1.0f, 175.0f}` |  |
| `COUNTER_AVERAGE_SAMPLES` | `{1, 1, 1}` | Geiger: emit per-sample rate (no counter-side averaging). A ReSender trim_mean filter picks it up at lpanel.geiger.rate_sample, keeps a window of 12 samples, drops the 4 lowest and 4 highest outliers, and publishes the averaged middle (4 samples over a 60 s window) to MQTT. |
| `COUNTER_ADDR_COUNTER` | `{"mmy_home/panel/water/in_pulses", "mmy_home/panel/water/hygienic_shower_pulses", "mmy_home/panel/geiger/pulses"}` |  |
| `COUNTER_ADDR_RECALC` | `{"mmy_home/panel/water/in_total", "mmy_home/panel/water/hygienic_shower_total", "mmy_home/panel/geiger/total_pulses"}` |  |
| `COUNTER_ADDR_RATE` | `{"mmy_home/panel/water/in_flow", "mmy_home/panel/water/hygienic_shower_flow", "lpanel.geiger.rate_sample"}` | Geiger goes to a local address so the trim_mean ReSender can filter it before it hits MQTT. See RESENDER_DEFAULT_CONFIG above. |
| `COUNTER_ADDR_RATE_RAW` | `{"lpanel.water.in_ppm", "lpanel.water.hygienic_shower_ppm", "mmy_home/panel/geiger/cpm"}` |  |
| `COUNTER_TOTAL_UNIT` | `{"L", "L", "pulses"}` |  |
| `COUNTER_RATE_UNIT` | `{"L/min", "L/min", "µSv/h"}` |  |
| `COUNTER_RATE_RAW_UNIT` | `{"pulses/min", "pulses/min", "CPM"}` |  |
| `COUNTER_HA_DEVICE_CLASS` | `{"water", "water", ""}` |  |

### `src/configs/kc868_a2_curtain_master.h`

| Параметр | Значение | Описание |
|---|---|---|
| `CONFIG_FILE` | `"kc868_a2_curtain_master"` |  |
| `NETWORK_ETHERNET_ONLY` | `` | --- Сеть: LAN8720A, Ethernet-only, DHCP ------------------------------------ |
| `ETH_PHY_TYPE` | `ETH_PHY_LAN8720` |  |
| `ETH_PHY_ADDR` | `0` |  |
| `ETH_PHY_MDC` | `23` |  |
| `ETH_PHY_MDIO` | `18` |  |
| `ETH_PHY_POWER` | `-1` |  |
| `ETH_CLK_MODE` | `ETH_CLOCK_GPIO17_OUT` |  |
| `NETWORK_PRIORITY_DEFAULT` | `NETWORK_PRIORITY_ETH_ONLY` |  |
| `RESENDER` | `{"ReSender"}` |  |
| `RESENDER_DEFAULT_CONFIG` | `"[]"` |  |
| `ENABLE_RESENDER_TRACE` | `` |  |
| `SYSTEM_STATUS` | `` | --- Общая шина RS-485: шторы MY_485 и счётчик KWS-303 ----------------------- Оба модуля используют один UART и общий арбитраж шины. |
| `RS485_SHARED_BUS` | `` |  |
| `MY_485` | `"MY_485"` |  |
| `MY_485_SERIAL` | `Serial2` |  |
| `MY_485_BAUDRATE` | `9600` | совпадает с curtain_rs485_driver (8N1) |
| `MY_485_RX_PIN` | `35` |  |
| `MY_485_TX_PIN` | `32` |  |
| `MY_485_NT18B07` | `` |  |
| `MY_485_NT38D01_PROFILE` | `1` |  |
| `TAC11xx_SERIAL` | `Serial2` | KWS-303L на адресе 42 обслуживается штатным TAC11xx модулем. |
| `TAC11xx_MAX_CNT` | `1` |  |
| `TAC11xx_BAUDRATE` | `9600` |  |
| `TAC11xx_RX_PIN` | `35` |  |
| `TAC11xx_TX_PIN` | `32` |  |
| `TAC11xx_READ_PERIOD` | `30` |  |
| `TAC11xx_SMART_KWS_SCAN` | `` |  |
| `TAC11xx_DEFAULT_ADDRS` | `{42}` |  |
| `TAC11xx_DEFAULT_TYPES` | `{TAC11XX_DEVICE_KWS303L}` |  |
| `TAC11xx_DEFAULT_PARAM_MASKS` | `{8142887UL}` |  |
| `TAC11xx_DEFAULT_OUT_ADDR` | `"mmy_home/heating/towel_warmers"` |  |
| `DIDGI_NAME` | `"io"` | --- Бортовые GPIO: 2 реле + 2 сухих контакта ------------------------------ Единая didgi-модель (TYPE_DIDGI в gpio_exp): первая половина пинов по умолчанию назначается выходами, вторая — входами. Порядок {R1, R2, DI1, DI2} даёт роль 0b0011 — реле как выходы, оптопары как входы. Переназначить режим и инверсию можно потом из web-интерфейса без перепрошивки. |
| `DIDGI_PINS` | `{15, 2, 36, 39}` |  |
| `DIDGI_DEFAULT_ROLE` | `0b1100` | Маска ролей: 1 = input, 0 = output. Биты по порядку пинов из DIDGI_PINS. {R1=15, R2=2, DI1=36, DI2=39} → 0b1100 = 12 (реле на выход, оптопары на вход). |
| `DIDGI_DEFAULT_MODE` | `0` |  |
| `DIDGI_DEFAULT_INVERT` | `0` |  |
| `I2C_SDA_PIN` | `4` | --- I2C (разъём на плате) -------------------------------------------------- Пины отличаются от стандартных ESP32 (21/22) — задаём явно, чтобы Wire.begin() в main.cpp стартовал на правильных GPIO. Сам bus «молчит», пока не включены модули конкретных датчиков (BH1750_ADDR, BME_280, CCS811 и т.п.). |
| `I2C_SCL_PIN` | `16` |  |

### `src/configs/rs485_gateway_eth01.h`

| Параметр | Значение | Описание |
|---|---|---|
| `CONFIG_FILE` | `"rs485_gateway_eth01"` |  |
| `NETWORK_ETHERNET_ONLY` | `` | Wireless-Tag WT32-ETH01 / LAN8720 RMII |
| `ETH_PHY_TYPE` | `ETH_PHY_LAN8720` |  |
| `ETH_PHY_ADDR` | `1` |  |
| `ETH_PHY_MDC` | `23` |  |
| `ETH_PHY_MDIO` | `18` |  |
| `ETH_PHY_POWER` | `16` |  |
| `ETH_CLK_MODE` | `ETH_CLOCK_GPIO0_IN` |  |
| `NETWORK_PRIORITY_DEFAULT` | `NETWORK_PRIORITY_ETH_ONLY` | Initial gateway mode: Ethernet only, DHCP by default |
| `MY_485` | `"MY_485"` |  |
| `MY_485_SERIAL` | `Serial2` |  |
| `MY_485_BAUDRATE` | `9600` |  |
| `MY_485_RX_PIN` | `5` |  |
| `MY_485_TX_PIN` | `17` |  |
| `MY_485_DE_PIN` | `33` |  |
| `MQTT_CLIENT` | `` |  |
| `MQTT_BUFFER_SIZE` | `1024` |  |
| `HA_DISCOVERY` | `` |  |

### `src/configs/wather_filter.h`

| Параметр | Значение | Описание |
|---|---|---|
| `CONFIG_FILE` | `"wather_filter"` |  |
| `UN_drebizg` | `4` |  |
| `TIME_C` | `0` |  |
| `WIFI_STATUS_LED` | `5` |  |
| `CRONE_NAME` | `"CRONE"` | Планировщик |
| `MQTT_CLIENT` | `` |  |
| `MQTT_BUFFER_SIZE` | `1024` | HA Discovery payloads run 300–800 bytes; the default 128-byte MQTT buffer drops them silently and HA never sees the entities. 1024 covers the biggest osmos payload with headroom. Applies on the next firmware flash — this env has no wifi_ota in platformio.ini, so OTA is not available. |
| `HA_DISCOVERY` | `` |  |
| `NTC_INVALID_TEMPERATURE` | `19.0f` |  |
| `ANALOG_PINS` | `{ A6, A5, A7}` | Аналоговые входы |
| `ANALOG_NAME` | `{"T", "TDS in", "TDS out"}` |  |
| `DIDGI_PINS` | `{ 4, 16}` | 4 16 |
| `COUNTER_PINS` | `{23,18}` | 5 18 |
| `COUNTER_MODE` | `{CHANGE, CHANGE}` |  |
| `COUNTER_NAME` | `{"in", "out"}` |  |
| `COUNTER_INTERVAL` | `{10, 10}` |  |
| `COUNTER_DIVISION` | `{1.0f, 1.0f}` |  |
| `COUNTER_RATE_DIVISION` | `{1.0f, 1.0f}` |  |
| `COUNTER_MIN_PULSE_INTERVAL_US` | `{100000UL, 100000UL}` |  |
| `COUNTER_ADDR_COUNTER` | `{"mmy_home/osmosis/water/in_pulses", "mmy_home/osmosis/water/out_pulses"}` |  |
| `COUNTER_ADDR_RECALC` | `{"mmy_home/osmosis/water/in_total", "mmy_home/osmosis/water/out_total"}` |  |
| `COUNTER_ADDR_RATE` | `{"mmy_home/osmosis/water/in_flow", "mmy_home/osmosis/water/out_flow"}` |  |
| `COUNTER_ADDR_RATE_RAW` | `{"mmy_home/osmosis/water/in_pulses_per_min", "mmy_home/osmosis/water/out_pulses_per_min"}` |  |
| `COUNTER_TOTAL_UNIT` | `{"L", "L"}` |  |
| `COUNTER_RATE_UNIT` | `{"L/min", "L/min"}` |  |
| `COUNTER_RATE_RAW_UNIT` | `{"pulses/min", "pulses/min"}` |  |
| `COUNTER_HA_DEVICE_CLASS` | `{"water", "water"}` |  |
| `RESENDER` | `{"Resender"}` | Пересылка сообщений между адресами(можно с протакола в протакол) + простые условия + логика |
| `RESENDER_DEFAULT_CONFIG` | `R"json([{"type":11,"addr":"lanalog-34","param":{"vcc":3.3,"val_a":2.108508173,"val_b":0.7979204727,"val_c":6.535076315,"r_bals":4300,"connect":1,"addr_out":""}},{"type":12,"addr":"lanalog-33","param":{"temp_addr":"lrewriter-0-11:id=0","addr_out":"ltds_in"}},{"type":14,"addr":"ltds_in","param":{"addr_out":"ltds_in_filtered","depth":10,"trim_lo":2,"trim_hi":4}},{"type":12,"addr":"lanalog-35","param":{"temp_addr":"lrewriter-0-11:id=0","addr_out":"ltds_out"}},{"type":14,"addr":"ltds_out","param":{"addr_out":"ltds_out_filtered","depth":10,"trim_lo":2,"trim_hi":4}},{"type":10,"addr":"lcounter-18.reacalc_dif","param":{"mode":1,"mode_v1":1,"mode_v2":2,"input2":"lcounter-23.reacalc_dif","out_left":"","out_right":"l","addr_out":"lcounter"}},{"type":9,"addr":"lcounter-18.reacalc","param":{"interval":100,"interval_type":0,"mehod":0,"mehod_fix_value":"255","mode":0,"values":["lcounter","lcounter-23.reacalc","lcounter-18.reacalc","lrewriter-0-10:id=3.right","ltds_in_filtered","ltds_out_filtered","lrewriter-0-11:id=0","lcounter-23.reacalc","lcounter-18.reacalc"],"values_out":["lcounter_k","lcounter_in","lcounter_out_dark","lcounter_out_clean","ltds__in","ltds__out","ltemp_in","lcounter-23.reacalc_dif","lcounter-18.reacalc_dif"],"values_method":[1,1,1,1,1,1,1,2,2],"values_method_fix_value":[0,0,0,0,0,0,0,0,0],"values_mode":[0,0,0,0,0,0,0,0,0],"addr_out":"l"}},{"type":1,"addr":"lrewriter-0-11:id=0","param":{"addr_out":"mmy_home/osmosis/temperature"}},{"type":1,"addr":"ltds_in_filtered","param":{"addr_out":"mmy_home/osmosis/tds/in"}},{"type":1,"addr":"ltds_out_filtered","param":{"addr_out":"mmy_home/osmosis/tds/out"}}])json"` |  |
| `RESENDER_OUTPUTS` | `{ \` |  |

### `src/configs/wemos_d1_mini_opentherm.h`

| Параметр | Значение | Описание |
|---|---|---|
| `CONFIG_FILE` | `"wemos_d1_mini_opentherm"` |  |
| `MQTT_CLIENT` | `` |  |
| `MQTT_BUFFER_SIZE` | `1024` |  |
| `HA_DISCOVERY` | `` |  |
| `OPENTHERM_HA` | `` |  |
| `I2C_SDA_PIN` | `12` | Keep the I2C scanner off D2 and D1. |
| `I2C_SCL_PIN` | `14` |  |
| `OPENTHERM` | `` |  |
| `OPENTHERM_IN_PIN` | `4` |  |
| `OPENTHERM_OUT_PIN` | `5` |  |
| `OPENTHERM_POLL_IDS` | `3, 5, 6, 15, 17, 25, 26, 33, 35, 48, 49, 56, 57, 115, 125` |  |

## Система

### `src/base/base_module.h`

| Параметр | Значение | Описание |
|---|---|---|
| `PUB_VALUE_T_MAX` | `64` |  |

### `src/base/base_module_pre.h`

| Параметр | Значение | Описание |
|---|---|---|
| `WEB_VALUES_PAGE_CAPACITY` | `webValuesCapacity` |  |

### `src/base/config.h`

| Параметр | Значение | Описание |
|---|---|---|
| `VERSION` | `"3.9.5-6"` |  |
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
| `MY_JSON_FILE_HELPERS` | `` |  |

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

### `src/base/EthernetMY.h`

| Параметр | Значение | Описание |
|---|---|---|
| `ETHERNET_MY` | `` |  |
| `ETH_PHY_POWER` | `-1` |  |
| `ETH_BEGIN_POWER` | `ETH_PHY_POWER` |  |
| `ETH_BEGIN_CLK_MODE` | `ETH_CLK_MODE` |  |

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
| `ETHERNET_ONLY` | `` |  |
| `ANALOG_RESOLUTION` | `12` |  |
| `ANALOG_MAX` | `4095` |  |
| `CONFIG_DISABLE_HAL_LOCKS` | `1` |  |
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

### `src/base/local_tasks.h`

| Параметр | Значение | Описание |
|---|---|---|
| `RESENDER_TRACE` | `` |  |
| `SOCKET_VALUE_CACHE_MAX` | `256` |  |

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

### `src/base/retained_state.h`

| Параметр | Значение | Описание |
|---|---|---|
| `MY_HOME_RETAINED_STATE_H` | `` |  |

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
| `WIFI_CONFIG_MAX` | `10` |  |
