#define CONFIG_FILE "wemos_d1_mini_opentherm"

// Keep the complete OpenTherm card with all 30 fresh readings.
#define WEB_VALUES_PAGE_CAPACITY 5120

#define MQTT_CLIENT
#define MQTT_BUFFER_SIZE 1024
#define HA_DISCOVERY
#define OPENTHERM_HA

// Keep the I2C scanner off D2 and D1.
#define I2C_SDA_PIN 12
#define I2C_SCL_PIN 14

#define OPENTHERM
#define OPENTHERM_IN_PIN 4
#define OPENTHERM_OUT_PIN 5
#define OPENTHERM_POLL_IDS 3, 5, 6, 15, 17, 25, 26, 33, 35, 48, 49, 56, 57, 115, 125
