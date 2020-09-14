http://arduino.ru/forum/programmirovanie/klass-protsessy-i-programma-blink-bottom#comment-209838
http://robotday.ru/2015/04/12/%D0%BA%D0%BB%D0%B0%D1%81%D1%81%D1%8B-%D0%B8-%D0%BE%D0%B1%D1%8A%D0%B5%D0%BA%D1%82%D1%8B-%D0%B2-arduino/
https://habr.com/post/346006/

https://cppforeach.wordpress.com/2008/05/19/around_access_modifiers/
http://ci-plus-plus-snachala.ru/?p=42

https://github.com/tzapu/WiFiManager

   lavel
        1 - общая информация
        2 - важная информация
        3 - критическая информация

    debug_lavel
            0-все
            1-важная информация + критические
            2-критические
            3-отключены
 

 MQTT_CLIENT - включить MQTT
 ESP_auth_def - авторизация для веб конфигурации
 ANALOGS {a1}- аналоговый вход

 CRONE - отпрака сообщений по расписанию
 формат "* * * * * *"
 Содержит последовательно
 - секунда (0 или 00-59)
 - минуты (0 или 00-59)
 - часы (0-24)
 - день (1-31)
 - месяц (1-12)
 - день недели (0-6)

Можно вписать
- * - любое значение
- */2 - четное
- 1/2 - не четное
- 1-3 - от 1 до 3-х
- 1-10/2 - не четное до 10
- 1,3,8 - 1, 3 или 8