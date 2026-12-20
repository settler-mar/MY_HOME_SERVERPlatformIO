#ifndef HKL_EA8_IO_H
#define HKL_EA8_IO_H

// HKL-EA8 hardware profile. Logical channel assignments remain runtime-configurable.
#define I2C_SDA_PIN 4
#define I2C_SCL_PIN 5

#define MY_485_RX_PIN 14
#define MY_485_TX_PIN 13

// PCF8574 outputs are active-low; inputs are reported active-low by the board.
#define GPIO_EXP                                      \
  {{0x24, TYPE_PCF8574, "HKL-EA8 outputs", 0x00, 0xFF, 0}, \
   {0x26, TYPE_PCF8574, "HKL-EA8 inputs", 0xFF, 0xFF, 0}}

// The active buzzer is controlled by a dedicated direct GPIO channel.
#define DIDGI_PINS {12}
#define DIDGI_NAME "HKL-EA8 buzzer"
#define DIDGI_URL "buzzer"
#define DIDGI_CONFIG_ADDR 0xEA
#define DIDGI_DEFAULT_ROLE 0x00
#define DIDGI_DEFAULT_INVERT 0x00
#define DIDGI_DEFAULT_MODE 0x00

#endif
