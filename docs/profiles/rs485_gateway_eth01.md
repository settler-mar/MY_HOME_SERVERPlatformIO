# WT32-ETH01 · шлюз RS-485

Підключає пристрої MY_485 до Ethernet. Підтримує MQTT та HA Discovery.

**ESP32 · Ethernet** · [Налаштування плати](../../src/configs/rs485_gateway_eth01.h)

Serial2 — RX GPIO5, TX GPIO17, DE GPIO33. Швидкість — 9600 біт/с.

## Збірка

З кореня MY_HOME виконайте команду.

```bash
pio run -e rs485_gateway_eth01
```

## Перевірка плати

1. Відкрийте `/info`. Поле `config_name` має містити `rs485_gateway_eth01`.
2. Вкажіть адресу брокера MQTT і дані доступу. Звірте адреси пристроїв на шині.
3. Перевірте відповіді пристроїв у MY_485. Звірте стан MQTT у вебінтерфейсі.

[Усі профілі](../../README.md)
