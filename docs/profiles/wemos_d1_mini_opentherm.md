# Wemos D1 mini · OpenTherm

Зчитує дані котла й передає вісім сутностей до Home Assistant через MQTT Discovery.

**ESP8266 · Wi-Fi** · [Налаштування плати](../../src/configs/wemos_d1_mini_opentherm.h)

Потрібен адаптер OpenTherm з логікою 3,3 В. IN — D2 (GPIO4), OUT — D1 (GPIO5). Не під’єднуйте котел до GPIO напряму.

## Збірка

З кореня MY_HOME виконайте команду.

```bash
pio run -e wemos_d1_mini_opentherm
```

## Перевірка плати

1. Відкрийте `/info`. Поле `config_name` має містити `wemos_d1_mini_opentherm`.
2. Задайте Wi-Fi і брокер MQTT. Відкрийте [інструкцію для macOS, Windows і Linux](../wemos_d1_mini_opentherm_uk.md). Плата надсилає команди котлу. Запит опалення після запуску вимкнено.
3. На сторінці `/#opentherm` перевірте зв’язок. [Зберіть ID котла та локальні адреси](../wemos_d1_mini_opentherm_uk.md#opentherm-ids). Перевірте MQTT у Home Assistant.

[Усі профілі](../../README.md)
