#define CONFIG_FILE

//Пересылка сообщений между адресами(можно с протакола в протакол) + простые условия
//#define RESENDER {"Resender"}

// Планировщик
//#define CRONE_NAME "CRONE"


//cant use GPIO 6,7,8,11 for esp8266
#define DIDGI_PINS  { 0,9,10,14 }

//#define SERVO_PINS {0}
//#define SERVO_NAME {"D0"}



#define GPIO_EXP {{0x20,TYPE_PCF8574,"PCF8574*"}}


//Датчик освещенности
//#define BH1750_ADDR {0}
//#define BH1750_NAME {"BH1750*"}/**/


/** управление роликовыми ролетами
 * параметры: pin_moto_dir, pin_moto_on, pin_move_counter, Interrupt_method_counter, end_min_stop, Interrupt_method_end,name 
 * 
 * метод прерывания
 * false – чтение в ускоренном цикле контроллера(без прерывания с вклююченым анитидребезгом)
 * CHANGE – прерывание будет срабатывать всякий раз, когда меняется состояние вывода
 * RISING – прерывание сработает, когда состояние вывода изменится с низкого уровня на высокий
 * FALLING – прерывание сработает, когда состояние вывода изменится с высокого уровня на низкий.
*/
//#define ROLLER_BLINDS_COUNT 1
//#define ROLLER_BLINDS {{7,9,0,false,10,false,"roller blinds 1"}}
//#define ROLLER_BLINDS {{6,8,14,false,11,false,"roller blinds 2"}}
//#define ROLLER_BLINDS {{6,8,14,false,11,false,"roller blinds 2"}}

