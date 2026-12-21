# Wemos D1 mini, OpenTherm і Home Assistant

Профіль `wemos_d1_mini_opentherm` призначено для **ESP8266 з 4 МБ флешпам’яті**. Плата працює як ведучий пристрій OpenTherm. Home Assistant (HA) отримує дані через MQTT Discovery. Профіль не додає команд керування котлом через MQTT.

**Важливо для опалення.** Плата активно надсилає команди котлу. Після запуску запит на опалення вимкнено. Початкова задана температура подачі становить 40 °C. Гаряче водопостачання (ГВП) за замовчуванням дозволено. Для постійного опалення потрібен регулятор, який оновлює обидві команди `lopentherm.ch_enable` і `lopentherm.supply_set` частіше ніж раз на 120 с. Після спливу цього часу плата знімає запит. До перевірки регулятора не замінюйте робочий термостат цією платою.

[Перейти до пошуку ID та локальних адрес котла](#opentherm-ids)

## 1. Підготуйте обладнання

Потрібні Wemos D1 mini, USB-кабель для передавання даних, адаптер OpenTherm Master з логікою 3,3 В, чотири з’єднувальні проводи та двожильний кабель до котла. Перевірте підтримку OpenTherm у документації котла. Для мережі потрібні Wi-Fi 2,4 ГГц, брокер MQTT та Home Assistant.

| Wemos | Контакт адаптера | Напрямок сигналу |
| --- | --- | --- |
| D2 (GPIO4) | In | Від адаптера до входу ESP |
| D1 (GPIO5) | Out | Від виходу ESP до адаптера |
| 3V3 | +3V3 | Живлення сумісного адаптера |
| GND | GND | Спільний провід логічної частини |

Таблиця відповідає [адаптеру з документації проєкту](opentherm.md). Інші виробники можуть позначати In і Out з боку адаптера. Звірте напрямок сигналів зі схемою вашої плати. Не подавайте 5 В на GPIO. Сканер I²C використовує D6 (GPIO12, SDA) і D5 (GPIO14, SCL). Залиште ці контакти вільними.

1. Спочатку прошийте Wemos через USB без котла й адаптера.
2. Перевірте Wi-Fi та MQTT за розділами 2–5.
3. Від’єднайте USB перед монтажем адаптера.
4. З’єднайте логічні контакти за таблицею.
5. Доручіть фахівцю знеструмити котел і під’єднати клеми OT котла до клем OT або BOILR адаптера за інструкцією котла. Не під’єднуйте шину до GPIO, клем 230 В або виходу реле. Не підключайте другий ведучий термостат паралельно.
6. Після перевірки монтажу відновіть живлення за інструкцією котла.

## 2. Установіть PlatformIO та зберіть прошивку

Виберіть **один** підрозділ для своєї системи. Після нього виконайте кроки 2.4 та розділ 3. Потрібна повна копія проєкту MY_HOME з файлами `platformio.ini`, `config.h` і каталогами `src`, `lib`, `data`. Замініть шлях у прикладі на свій. Для першої збірки потрібен доступ до GitHub і реєстру PlatformIO.

| Система | Де вводити команди | Приклад порту |
| --- | --- | --- |
| macOS | Terminal, zsh | `/dev/cu.usbserial-110` |
| Windows 10/11 | PowerShell | `COM5` |
| Linux (Ubuntu або Debian) | Термінал, Bash | `/dev/ttyUSB0` |

Виконуйте команди в одному вікні. Після помилки зупиніться й усуньте причину. Якщо в новому терміналі вже доступні `python`, `git` та `pio`, пропустіть установлення. Перейдіть до каталогу проєкту й задайте змінну `ENV_NAME` для своєї системи.

### 2.1. macOS

1. Перевірте `python3 --version` і `git --version`. Якщо бракує Python 3, установіть [Python для macOS](https://www.python.org/downloads/macos/). Для встановлення Git можна виконати `xcode-select --install`.
2. Створіть середовище Python і встановіть PlatformIO.

   ```bash
   python3 -m venv "$HOME/.venvs/my-home-pio"
   source "$HOME/.venvs/my-home-pio/bin/activate"
   python -m pip install platformio
   ```

3. Відкрийте проєкт і виберіть профіль.

   ```bash
   cd "$HOME/PlatformIO/Projects/MY_HOME"
   ENV_NAME=wemos_d1_mini_opentherm
   ```

### 2.2. Windows 10/11

1. Установіть [Python 3 для Windows](https://www.python.org/downloads/windows/) і [Git for Windows](https://git-scm.com/download/win). Відкрийте нове вікно **PowerShell**. Перевірте `py -3 --version` і `git --version`. Якщо доступна лише команда `python`, замініть `py -3` на `python`.
2. Створіть середовище Python. Додайте його до шляху пошуку команд у цьому вікні. Змінювати політику виконання скриптів не потрібно.

   ```powershell
   py -3 -m venv "$HOME\.venvs\my-home-pio"
   $env:Path = "$HOME\.venvs\my-home-pio\Scripts;$env:Path"
   python -m pip install platformio
   ```

3. Відкрийте проєкт і виберіть профіль.

   ```powershell
   Set-Location -LiteralPath "C:\PlatformIO\Projects\MY_HOME"
   $ENV_NAME = "wemos_d1_mini_opentherm"
   ```

### 2.3. Linux (Ubuntu або Debian)

1. Установіть потрібні пакети.

   ```bash
   sudo apt update
   sudo apt install python3 python3-venv git
   ```

2. Створіть середовище Python і встановіть PlatformIO.

   ```bash
   python3 -m venv "$HOME/.venvs/my-home-pio"
   source "$HOME/.venvs/my-home-pio/bin/activate"
   python -m pip install platformio
   ```

3. Відкрийте проєкт і виберіть профіль.

   ```bash
   cd /mnt/Files/PlatformIO/Projects/MY_HOME
   ENV_NAME=wemos_d1_mini_opentherm
   ```

### 2.4. Збірка для всіх систем

1. Перевірте інструменти та профіль. Остання команда має вивести `wemos_d1_mini_opentherm`.

   ```text
   python --version
   pio --version
   echo "$ENV_NAME"
   ```

2. Зберіть прошивку.

   ```text
   pio run -e "$ENV_NAME"
   ```

Очікуйте `SUCCESS`. Результат — `.pio/build/wemos_d1_mini_opentherm/firmware.bin`. Завжди вказуйте `-e`. Типовий профіль призначено для іншої плати. Параметри плати задано в [platformio.ini](../platformio.ini), а контакти й MQTT Discovery — у [профілі Wemos](../src/configs/wemos_d1_mini_opentherm.h).

## 3. Підготуйте Wi-Fi, MQTT і LittleFS

Для першого запуску створіть окремий образ LittleFS. У `data/config` можуть бути дані інших пристроїв. Наступні команди копіюють вебінтерфейс у тимчасовий каталог і пропускають `config` та `logs`. Початкові файли проєкту залишаються без змін.

### 3.1. Створіть тимчасовий каталог

**macOS і Linux**

```bash
export PLATFORMIO_DATA_DIR="$(mktemp -d)/wemos"
echo "$PLATFORMIO_DATA_DIR"
```

**Windows PowerShell**

```powershell
$env:PLATFORMIO_DATA_DIR = Join-Path ([System.IO.Path]::GetTempPath()) ("wemos-" + [guid]::NewGuid().ToString())
$env:PLATFORMIO_DATA_DIR
```

Запишіть шлях для подальшої перевірки. Якщо ви закрили термінал, відновіть середовище Python і профіль із розділу 2. Повторіть розділ 3 перед записом LittleFS.

### 3.2. Введіть дані на будь-якій із трьох систем

Виконайте кожну команду окремо. Копіюйте довгий рядок повністю. Паролі вводьте лише у відповідь на запит Python. Якщо з’явиться попередження про видимий пароль, натисніть Ctrl+C та відкрийте звичайний інтерактивний термінал.

1. Скопіюйте файли вебінтерфейсу.

   ```text
   python -c "import os,shutil,pathlib; d=pathlib.Path(os.environ['PLATFORMIO_DATA_DIR']); shutil.copytree('data',d,ignore=shutil.ignore_patterns('config','logs')); (d/'config').mkdir(); print(d)"
   ```

2. Уведіть назву мережі Wi-Fi 2,4 ГГц і пароль. Команда створить `config/wifi.jsonl`.

   ```text
   python -c "import os,json,pathlib,getpass; f=pathlib.Path(os.environ['PLATFORMIO_DATA_DIR'])/'config'/'wifi.jsonl'; v=dict(ssid=input('Wi-Fi SSID: '),password=getpass.getpass('Wi-Fi password: ')); f.write_text(json.dumps(v,ensure_ascii=False)+chr(10),encoding='utf-8')"
   ```

3. Уведіть локальну IP-адресу брокера без протоколу й порту. Потім уведіть ім’я користувача MQTT та його пароль. Плата використовує TCP 1883. Команда створить `config/mqtt.json` і залишить поле `mqtt_topic_on_connect` порожнім.

   ```text
   python -c "import os,json,pathlib,getpass; f=pathlib.Path(os.environ['PLATFORMIO_DATA_DIR'])/'config'/'mqtt.json'; v=dict(mqtt_server=input('MQTT IP: '),mqtt_user=input('MQTT user: '),mqtt_pass=getpass.getpass('MQTT password: '),mqtt_topic_on_connect=''); f.write_text(json.dumps(v,ensure_ascii=False)+chr(10),encoding='utf-8')"
   ```

4. Зберіть образ.

   ```text
   pio run -e "$ENV_NAME" -t buildfs
   ```

5. Перевірте рядок `Building file system image from`. Шлях має збігатися зі шляхом із розділу 3.1. У папці `config` мають бути тільки `wifi.jsonl` і `mqtt.json`. Якщо бачите інший каталог або зайві файли, зупиніться. Образ `littlefs.bin` містить паролі. Не передавайте його іншим людям.

## 4. Запишіть прошивку через USB

**Увага.** Команда `uploadfs` замінює файлову систему й налаштування плати. Для вже налаштованої плати спочатку створіть резервну копію. Для оновлення лише прошивки пропустіть розділ 3 і крок 4.3.

### 4.1. Знайдіть порт

1. Виконайте `pio device list` без підключеної плати.
2. Підключіть Wemos через USB.
3. Повторіть `pio device list`. Знайдіть новий порт. У Windows його також видно в **Диспетчері пристроїв → Порти (COM і LPT)**.
4. Виконайте рядок для своєї системи. Замініть приклад на фактичний порт.

| Система | Команда |
| --- | --- |
| macOS | `PORT=/dev/cu.usbserial-110` |
| Windows PowerShell | `$PORT = "COM5"` |
| Linux | `PORT=/dev/ttyUSB0` |

Якщо порт не з’явився, перевірте USB-кабель і тип USB–UART на платі. Для CH340 див. [сторінку Wemos](https://www.wemos.cc/en/latest/d1/d1_mini.html). У Linux за помилки `Permission denied` перевірте права командою `ls -l "$PORT"`. Якщо порт належить групі `dialout`, виконайте `sudo usermod -aG dialout "$USER"`. Вийдіть із системи та увійдіть знову. Відновіть змінні за розділами 2–4. Не запускайте PlatformIO через `sudo`.

### 4.2. Запишіть прошивку на будь-якій системі

Закрийте монітор порту та інші програми, які використовують Wemos. Перевірте значення `echo "$PORT"`. Виконайте команду й дочекайтеся `SUCCESS`.

```text
pio run -e "$ENV_NAME" -t upload --upload-port "$PORT"
```

### 4.3. Запишіть LittleFS для першого запуску

Виконайте лише блок для своєї системи в тому самому терміналі, де створили образ. Команди перевіряють наявність обох файлів перед записом.

**macOS і Linux**

```bash
test -s "${PLATFORMIO_DATA_DIR:?}/config/wifi.jsonl" &&
test -s "$PLATFORMIO_DATA_DIR/config/mqtt.json" &&
pio run -e "$ENV_NAME" -t uploadfs --upload-port "$PORT"
```

**Windows PowerShell**

```powershell
& {
    if (-not $env:PLATFORMIO_DATA_DIR) { throw "Missing PLATFORMIO_DATA_DIR" }
    foreach ($file in "wifi.jsonl", "mqtt.json") {
        $path = Join-Path $env:PLATFORMIO_DATA_DIR "config\$file"
        if ((Get-Item -LiteralPath $path -ErrorAction Stop).Length -eq 0) { throw "Empty file: $file" }
    }
    pio run -e "$ENV_NAME" -t uploadfs --upload-port "$PORT"
}
```

### 4.4. Перевірте запуск на будь-якій системі

1. Після `SUCCESS` відкрийте монітор порту.

   ```text
   pio device monitor -p "$PORT" -b 115200
   ```

2. Натисніть RST на платі. Для виходу з монітора натисніть Ctrl+C.
3. Знайдіть IP-адресу плати в таблиці DHCP маршрутизатора.
4. Відкрийте `http://<IP-плати>/info`. Звірте версію з файлом `VERSION`. Запишіть `chip_id`.
5. Відкрийте `http://<IP-плати>/`. Перевірте сторінки Wi-Fi, MQTT і OpenTherm.
6. Після перевірки видаліть тимчасовий каталог із розділу 3.1 і локальний файл `.pio/build/wemos_d1_mini_opentherm/littlefs.bin`, якщо вони більше не потрібні. Закрийте термінал, щоб скинути тимчасові змінні.

## 5. Налаштуйте Home Assistant

1. У HA відкрийте **Налаштування → Пристрої та служби**.
2. Додайте інтеграцію **MQTT**, якщо її ще немає. Підключіть HA до того самого брокера. Якщо використовуєте Mosquitto в HA, у Wemos вкажіть доступну з локальної мережі адресу сервера.
3. Перевірте, що MQTT Discovery увімкнено. Стандартний префікс на обох сторонах — `homeassistant`. На платі відкрийте сторінку **Home Assistant Discovery**.
4. У налаштуваннях MQTT в HA запустіть прослуховування теми `my_home/+/opentherm/state`. Замість `+` можна вказати `chip_id` з `/info`.
5. Зачекайте до 60 с. Без котла очікуйте `{"connected":"OFF"}`. Після підключення котла перевірте `{"connected":"ON"}` та інші поля в тому самому повідомленні.
6. Відкрийте пристрій MY_HOME в інтеграції MQTT. Перевірте вісім сутностей. Додавати їх вручну до `configuration.yaml` не потрібно.

| Поле MQTT | Що показує |
| --- | --- |
| connected | Зв’язок із котлом |
| fault | Сигнал аварії |
| flame | Наявність полум’я |
| ch_active | Активне опалення |
| dhw_active | Активне ГВП |
| supply | Фактична температура подачі, °C |
| dhw_temperature | Температура ГВП, °C |
| modulation | Модуляція пальника, % |

Плата надсилає одне повідомлення при зміні стану та після відновлення MQTT. За сталого стану вона повторює повідомлення кожні 60 с. Через 150 с без повідомлень HA позначає дані як недоступні. Якщо котел не відповідає на запит статусу протягом 10 с, плата передає `connected=OFF`. Показання без свіжої відповіді протягом 120 с зникають із повідомлення. Відсутнє значення не означає нуль.

<a id="opentherm-ids"></a>

## 6. Як знайти доступні параметри котла

**OpenTherm ID** — номер параметра в протоколі котла. **Локальна адреса** — назва значення в MY_HOME. **Поле MQTT** — ключ у повідомленні для Home Assistant. Наприклад, ID 25 відповідає адресі `lopentherm.supply` та полю `supply`. Усі три позначення стосуються фактичної температури подачі.

### 6.1. Зберіть список ID без зміни налаштувань

1. Відкрийте `http://<IP-плати>/#opentherm`.
2. Перевірте поле **«Связь с котлом»**. Дочекайтеся **«Есть связь»**.
3. Знайдіть **«Проверка параметров котла»**. Натисніть **«Запустить проверку»** один раз. Кнопки запиту опалення для цього не потрібні.
4. Натискайте **«Обновить результат»**, доки не побачите **«Проверка завершена (30/30)»**. Якщо зв’язок зник, відновіть його й повторіть перевірку.
5. Скопіюйте **«Подтверждённые ID»** і **«Ответы котла»**. Запишіть модель котла, режим роботи та дату. Результат сканування зберігається в оперативній пам’яті до нового сканування або перезапуску.
6. Повторіть перевірку під час звичайної роботи опалення та ГВП. Об’єднайте підтверджені ID без повторів. Деякі параметри доступні лише в певному режимі.

Прошивка перевіряє **30 відомих ID для читання**, зокрема ті, які пропускає під час звичайного опитування. Число 30/30 означає завершення перевірки. Котел може підтримувати лише частину цих параметрів. Штатні команди та обмін статусом тривають. Сканування не визначає, чи дозволяє котел запис у параметр.

| Відповідь у вебінтерфейсі | Як діяти |
| --- | --- |
| «Поддерживается» | Котел підтвердив читання (READ-ACK). Збережіть ID |
| «Неизвестный ID» | Котел не розпізнав ID. Пропустіть його |
| «Данные недоступны» | Повторіть перевірку в іншому режимі роботи |
| «Нет ответа» | Перевірте зв’язок і лічильник `exchange_timeouts`. Повторіть перевірку |
| «Некорректный ответ» | Не використовуйте значення. Перевірте адаптер і повторіть запит |

Щоб зберегти результат у файл, після завершення відкрийте `http://<IP-плати>/opentherm` **без символу #**. Збережіть відповідь JSON у браузері. Поле `scan_progress` містить стан перевірки, `scan_ids` — підтверджені номери, `scan_results` — відповіді, `telemetry` — свіжі показання. Символ «—» у `scan_ids` означає, що підтверджених ID поки немає.

**Як отримати готовий список адрес із JSON.** Збережіть відповідь як `opentherm.json`. Відкрийте термінал у каталозі цього файлу. В активному середовищі Python з розділу 2 виконайте команду. Вона читає локальний файл і виводить тільки підтверджені ID та адреси.

```text
python -c "import json,pathlib; d=json.loads(pathlib.Path('opentherm.json').read_text(encoding='utf-8-sig')); ids=set(d['scan_ids'].split(', ')); print(d['scan_progress']); print(chr(10).join(a[0][3:]+'  lopentherm.'+a[1] for a in (line.split(' · ') for line in d['scan_results'].split('<br>')) if len(a)>1 and a[0][3:] in ids))"
```

Якщо виведено лише стан перевірки, перевірте поле `scan_ids`. Використовуйте повний список після завершення 30/30.

### 6.2. Зіставте ID з адресами MY_HOME

У полі «Ответы котла» знайдіть назву після номера ID. Додайте перед нею `lopentherm.`. Наприклад, для рядка `ID 18 · pressure · Поддерживается: 1.40` локальна адреса — `lopentherm.pressure`. Це приклад, а не вимірювання вашого котла.

| ID | Локальна адреса | Значення |
| --- | --- | --- |
| 3 | `lopentherm.slave_config` | Конфігурація котла, код |
| 5 | `lopentherm.fault_flags_code` | Ознаки аварії та код виробника |
| 6 | `lopentherm.remote_parameter_flags` | Ознаки доступу до параметрів |
| 15 | `lopentherm.capacity_min_modulation` | Потужність і мінімальна модуляція, два байти |
| 17 | `lopentherm.modulation` | Поточна модуляція, % |
| 18 | `lopentherm.pressure` | Тиск у контурі опалення, бар |
| 19 | `lopentherm.dhw_flow` | Витрата ГВП, л/хв |
| 25 | `lopentherm.supply` | Температура подачі, °C |
| 26 | `lopentherm.dhw_temperature` | Температура ГВП, °C |
| 27 | `lopentherm.outside` | Зовнішня температура, °C |
| 28 | `lopentherm.return` | Температура зворотної води, °C |
| 29 | `lopentherm.storage` | Температура бака сонячної системи, °C |
| 33 | `lopentherm.exhaust` | Температура димових газів, °C |
| 34 | `lopentherm.heat_exchanger` | Температура теплообмінника, °C |
| 35 | `lopentherm.fan_speed` | Задана й фактична швидкість вентилятора, два байти |
| 36 | `lopentherm.flame_current` | Струм іонізації полум’я, мкА |
| 48 | `lopentherm.dhw_bounds` | Межі температури ГВП, два байти |
| 49 | `lopentherm.supply_bounds` | Межі температури подачі, два байти |
| 56 | `lopentherm.dhw_setpoint` | Задана температура ГВП, °C |
| 57 | `lopentherm.max_supply_setpoint` | Максимальна задана температура подачі, °C |
| 115 | `lopentherm.diagnostic_code` | Діагностичний код виробника |
| 116 | `lopentherm.burner_starts` | Пуски пальника |
| 117 | `lopentherm.ch_pump_starts` | Пуски насоса опалення |
| 118 | `lopentherm.dhw_pump_starts` | Пуски насоса або перемикання клапана ГВП |
| 119 | `lopentherm.dhw_burner_starts` | Пуски пальника для ГВП |
| 120 | `lopentherm.burner_hours` | Час роботи пальника, год |
| 121 | `lopentherm.ch_pump_hours` | Час роботи насоса опалення, год |
| 122 | `lopentherm.dhw_pump_hours` | Час роботи насоса або клапана ГВП, год |
| 123 | `lopentherm.dhw_burner_hours` | Час роботи пальника для ГВП, год |
| 125 | `lopentherm.slave_version` | Версія протоколу котла |

Для складених значень є окремі поля з префіксом `lopentherm.` — `fault_flags` і `oem_fault` для ID 5, `capacity_kw` і `min_modulation` для ID 15, `dhw_min` і `dhw_max` для ID 48. Значення кодів звіряйте з документацією котла.

### 6.3. Увімкніть постійне опитування

Після сканування список постійного опитування **не змінюється**. Якщо потрібні ID уже є в профілі, пропустіть цей крок.

1. Відкрийте [профіль Wemos](../src/configs/wemos_d1_mini_opentherm.h).
2. Знайдіть рядок `#define OPENTHERM_POLL_IDS`. Замініть у ньому список номерів. Виберіть потрібні підтверджені ID. Не створюйте другий рядок із цим макросом.
3. Наприклад, якщо котел підтвердив саме ці шість ID, використайте такий рядок.

   ```cpp
   #define OPENTHERM_POLL_IDS 5, 17, 18, 25, 26, 28
   ```

4. Зберіть прошивку за розділом 2.4. Запишіть її за розділами 4.1–4.2. Для зміни списку ID записувати LittleFS повторно не потрібно.
5. Після перезапуску відкрийте **«Свежие показания»**. Перевірте появу потрібних ID без нового сканування. Порівняйте значення з дисплеєм котла.

Без визначення `OPENTHERM_POLL_IDS` модуль опитує всі 30 ID. Статус ID 0 обробляється окремо. Додавати його до списку не потрібно. ID 1 і 14 використовуються для команд. Адреса `lopentherm.supply` передає виміряну температуру, а `lopentherm.supply_set` задає температуру подачі.

### 6.4. Що з’явиться в Home Assistant

У профілі Wemos датчики MQTT Discovery задані в коді. Для трьох числових датчиків залиште в опитуванні ID 17, 25 і 26, якщо котел їх підтримує. П’ять інших сутностей показують зв’язок і біти статусу. Перелік наведено в розділі 5.

**Приклад із тиском.** Якщо ви додали ID 18, шукайте `pressure` у «Свежие показания» та використовуйте `lopentherm.pressure` усередині MY_HOME. MQTT-повідомлення цього профілю не містить поля `pressure`. Для окремої сутності тиску в HA потрібно додати поле до `publishHA()` та опис датчика до `haDiscovery()` у [модулі OpenTherm](../src/module/opentherm.h). Саме сканування не створює нових сутностей.

## 7. Перевірте роботу

| Ознака | Що перевірити |
| --- | --- |
| Плата не підключається до Wi-Fi | Перевірте мережу 2,4 ГГц і дані у wifi.jsonl. Якщо плата запустила точку доступу, її параметри задано у `config.h` як `wifi_ssid` і `wifi_password`. Відкрийте `http://192.168.4.1/` після підключення |
| Немає вебінтерфейсу | Перевірте результат `uploadfs` і наявність `index.html.gz` в образі |
| MQTT працює, але HA не бачить датчиків | Перевірте префікс і дозвіл брокера на публікацію в `homeassistant/+/+/config` та `my_home/+/opentherm/state` |
| `connected=OFF` | Відкрийте `http://<IP-плати>/opentherm`. Перевірте `exchange_timeouts`. Звірте напрямки In та Out і тип інтерфейсу котла |
| Є зв’язок, але бракує температури | Перевірте підтримку ID 25 та 26 у котлі. Для модуляції потрібен ID 17 |

Джерела — [параметри протоколу OpenTherm](https://otgw.tclcode.com/firmware.html), [Wemos D1 mini](https://www.wemos.cc/en/latest/d1/d1_mini.html), [адаптер OpenTherm](https://ihormelnyk.com/opentherm_adapter), [MQTT Discovery в Home Assistant](https://www.home-assistant.io/integrations/mqtt/#mqtt-discovery).

PlatformIO — [установлення](https://docs.platformio.org/en/latest/core/installation/methods/pip.html), [доступ до USB у Linux](https://docs.platformio.org/en/latest/core/installation/udev-rules.html), [каталог даних](https://docs.platformio.org/en/latest/projectconf/sections/platformio/options/directory/data_dir.html).
