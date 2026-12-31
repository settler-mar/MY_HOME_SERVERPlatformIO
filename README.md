# MY_HOME

Прошивка для контролерів ESP8266 та ESP32. Підтримує локальне керування, вебінтерфейс, ReSender, RS-485, OpenTherm і Home Assistant. Набір функцій залежить від профілю.

## Вибір плати

Для встановленої плати відкрийте `http://<IP-плати>/info`. Звірте `config_name` із першим стовпцем. Перейдіть за посиланням, щоб перевірити контакти, параметри та команду збірки.

| Профіль PlatformIO | Призначення | Платформа та мережа |
| --- | --- | --- |
| [`didgi_big_clock`](docs/profiles/didgi_big_clock.md) | Великий годинник | ESP8266 · Wi-Fi |
| [`didgi_clock`](docs/profiles/didgi_clock.md) | Годинник | ESP8266 · Wi-Fi |
| [`box_fingerprint`](docs/profiles/box_fingerprint.md) | Сканер відбитків пальців | ESP32 · Wi-Fi |
| [`hkl_ea8`](docs/profiles/hkl_ea8.md) | HKL-EA8 · сумісність | ESP32 · Ethernet |
| [`hkl_ea8_master`](docs/profiles/hkl_ea8_master.md) | HKL-EA8 · головний контролер | ESP32 · Ethernet |
| [`hkl_ea8_slave`](docs/profiles/hkl_ea8_slave.md) | HKL-EA8 · контролер поверху | ESP32 · Ethernet |
| [`rs485_gateway_eth01`](docs/profiles/rs485_gateway_eth01.md) | WT32-ETH01 · шлюз RS-485 | ESP32 · Ethernet |
| [`dingtian_dt_r002`](docs/profiles/dingtian_dt_r002.md) | Dingtian DT-R002 | ESP32 · Ethernet |
| [`kc868_a2_curtain_master`](docs/profiles/kc868_a2_curtain_master.md) | KC868-A2 · штори | ESP32 · Ethernet |
| [`industrial_panel_eth01`](docs/profiles/industrial_panel_eth01.md) | WT32-ETH01 · панель обліку | ESP32 · Ethernet |
| [`wather_filter`](docs/profiles/wather_filter.md) | Водопідготовка | ESP32 · Wi-Fi |
| [`wemos_d1_mini_opentherm`](docs/profiles/wemos_d1_mini_opentherm.md) | Wemos D1 mini · OpenTherm | ESP8266 · Wi-Fi |

Базові середовища [nodemcu](docs/profiles/nodemcu.md) та [esp32](docs/profiles/esp32.md) задають спільні параметри збірки. Для пристрою виберіть один із 12 профілів таблиці. Типовий профіль — `hkl_ea8`.

## Збірка

Після клонування виконайте `git submodule update --init --recursive` у корені проєкту.
Перевірте наявність `lib/Ticker/Ticker.h`, `lib/Timezone/src/Timezone.h` та [таблиці розділів ESP32](partitions_my_home.csv).
Для нової копії вебінтерфейсу встановіть залежності командою `npm ci` в каталозі `web_app` з Node.js 18.19.0.

1. Установіть Git, Python 3 і PlatformIO Core. [Команди для macOS, Windows і Linux](docs/wemos_d1_mini_opentherm_uk.md) наведено в розділі 2. Змініть назву профілю відповідно до плати.
2. Відкрийте каталог з [platformio.ini](platformio.ini). Для прикладу зберіть прошивку Wemos.

   ```bash
   pio run -e wemos_d1_mini_opentherm
   ```

3. Перевірте `SUCCESS`. Файл прошивки — `.pio/build/<профіль>/firmware.bin`. Збірка не записує прошивку на плату.
4. Перед оновленням перевірте профіль, версію, таблицю розділів і резервну копію. Після запису звірте `/info` із [VERSION](VERSION).

**Вебінтерфейс зберігається окремо.** OTA прошивки не оновлює LittleFS. Команди `pio run -e <env> -t resources` та `pio run -e <env> -t buildfs` створюють комплект ресурсів вибраного профілю без запису на плату. Початковий каталог `data/` залишається без змін. Правила відбору всіх профілів задані в `resources.json`. Команда `python3 tools/resource_catalog.py <env>` повертає список ресурсів у JSON без окремого маніфесту.

**Увага:** `pio run -e <env> -t uploadfs` замінює весь розділ LittleFS. Команда видаляє налаштування, екрани, журнали та інші файли, які вже є на платі. Використовуйте її лише для явної повної заміни після резервного копіювання. Для налаштованої плати використовуйте вибіркове оновлення за [контрактом ресурсів](docs/resource-update/CONTRACT.md).

Для перевірки збірки на обох платформах використовуйте `pio run -e hkl_ea8 -e wemos_d1_mini_opentherm`. Для перевірки ReSender на ESP8266 виберіть `didgi_clock`. Звіти попередніх версій містять назви профілів, які діяли на дату перевірки.

## Адреси MY_HOME

| Префікс | Призначення |
| --- | --- |
| `l` | Локальне значення, наприклад `lopentherm.supply` |
| `m` | Тема MQTT |
| `n` | Публікація Narodmon |
| `e` | Передавання між модулями у форматі `e<module_local_url>:<local_addr>` |

## Документація

- [Wemos, підключення OpenTherm, пошук ID котла й MQTT Discovery](docs/wemos_d1_mini_opentherm_uk.md)
- [Ролі HKL-EA8](docs/hkl_ea8_profiles.md), [запит тепла](docs/heat_request.md), [опалювальний сезон](docs/heating_season.md)
- [Довідник конфігурації](docs/README.md) та [локальний редактор](docs/index.html)
- [Приклади CRONE, ReSender і SCREEN](docs/module_examples.md)
- [Обмін із Home Assistant](docs/ha_values_ws_contract.txt)
- [План робіт](docs/MY_HOME_ROADMAP.md) та [версії прошивки](docs/versioning.md)
