#ifndef MY_485_CUSTOM_LIMITS_H
#define MY_485_CUSTOM_LIMITS_H

// Opt-in feature. Disable takes priority over enable.
#if defined(MY_485_CUSTOM_MODBUS) && !defined(DISABLE_MY_485_CUSTOM_MODBUS)
#define MY_485_CUSTOM_MODBUS_ENABLED 1

#ifndef MY_485_CUSTOM_MAX_TEMPLATES
#define MY_485_CUSTOM_MAX_TEMPLATES 6
#endif
#ifndef MY_485_CUSTOM_MAX_PARAMS
#define MY_485_CUSTOM_MAX_PARAMS 48
#endif
#ifndef MY_485_CUSTOM_MAX_DEVICES
#define MY_485_CUSTOM_MAX_DEVICES 16
#endif
#ifndef MY_485_CUSTOM_QUEUE_DEPTH
#define MY_485_CUSTOM_QUEUE_DEPTH 4
#endif
#ifndef MY_485_CUSTOM_MAX_MAP_BYTES
#define MY_485_CUSTOM_MAX_MAP_BYTES 16384
#endif

#if MY_485_CUSTOM_MAX_TEMPLATES < 1 || MY_485_CUSTOM_MAX_TEMPLATES > 255
#error "Custom Modbus template limit must be 1..255"
#endif
#if MY_485_CUSTOM_MAX_PARAMS < 1 || MY_485_CUSTOM_MAX_PARAMS > 63
#error "Custom Modbus parameter limit must be 1..63 (packed channel)"
#endif
#if MY_485_CUSTOM_MAX_DEVICES < 1 || MY_485_CUSTOM_MAX_DEVICES > 16
#error "Custom Modbus device limit must be 1..16 (shared MY_485 slots)"
#endif
#if MY_485_CUSTOM_QUEUE_DEPTH < 1 || MY_485_CUSTOM_QUEUE_DEPTH > 255
#error "Custom Modbus queue depth must be 1..255"
#endif
#if MY_485_CUSTOM_MAX_MAP_BYTES < 1 || MY_485_CUSTOM_MAX_MAP_BYTES > 65535
#error "Custom Modbus map byte limit must be 1..65535"
#endif
#else
#define MY_485_CUSTOM_MODBUS_ENABLED 0
#endif

#endif
