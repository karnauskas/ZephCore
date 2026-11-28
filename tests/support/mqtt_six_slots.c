/* Compile the production parser with the PSRAM connection budget. */
#define CONFIG_ZEPHCORE_MQTT_CONNECTIONS 6
#define mqtt_slot_init mqtt_six_slot_init
#define mqtt_slot_endpoint mqtt_six_slot_endpoint
#define mqtt_topic mqtt_six_topic
#define mqtt_migrate_legacy mqtt_six_migrate_legacy
#define mqtt_has_configured_slot mqtt_six_has_configured_slot
#define mqtt_config_command mqtt_six_config_command
#include "../../zephcore/helpers/MqttConfig.c"
