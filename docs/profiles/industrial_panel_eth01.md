# WT32-ETH01 · панель обліку

Опитує TAC11xx і KWS306L. Обробляє показання ADS1115 та імпульсних лічильників.

**ESP32 · Ethernet** · [Налаштування плати](../../src/configs/industrial_panel_eth01.h)

RS-485 — RX GPIO5, TX GPIO4, 9600 біт/с. I²C — SDA GPIO33, SCL GPIO32. Лічильники — GPIO35, GPIO36, GPIO39.

## Збірка

З кореня MY_HOME виконайте команду.

```bash
pio run -e industrial_panel_eth01
```

## Перевірка плати

1. Відкрийте `/info`. Поле `config_name` має містити `industrial_panel_eth01`.
2. Звірте адреси Modbus, типи приладів та коефіцієнти перерахунку. Профіль використовує `default.csv`.
3. Порівняйте показання з дисплеєм приладу. Перевірте, чи немає повторюваних тайм-аутів.

[Усі профілі](../../README.md)
