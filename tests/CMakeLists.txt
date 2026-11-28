cmake_minimum_required(VERSION 3.20)
project(zephcore_host_tests LANGUAGES C CXX)

find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(CONFIGURATOR_CLI_SOURCE "${CMAKE_CURRENT_LIST_DIR}/../zephcore/helpers/CommonCLI.cpp")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CONFIGURATOR_CLI_SOURCE}")
execute_process(COMMAND ${Python3_EXECUTABLE}
  "${CMAKE_CURRENT_LIST_DIR}/support/configurator_boundary.py" "${CONFIGURATOR_CLI_SOURCE}"
  "${CMAKE_CURRENT_BINARY_DIR}/configurator_cli.inc" COMMAND_ERROR_IS_FATAL ANY)
set(RXPS_SOURCE "${CMAKE_CURRENT_LIST_DIR}/../zephcore/adapters/radio/LoRaRadio.cpp")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${RXPS_SOURCE}")
execute_process(COMMAND ${Python3_EXECUTABLE}
  "${CMAKE_CURRENT_LIST_DIR}/support/rxps_boundary.py" "${RXPS_SOURCE}"
  "${CMAKE_CURRENT_BINARY_DIR}/rxps_adapter.inc" COMMAND_ERROR_IS_FATAL ANY)
set(MAC_SOURCE "${CMAKE_CURRENT_LIST_DIR}/../zephcore/src/Utils.cpp")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${MAC_SOURCE}")
execute_process(COMMAND ${Python3_EXECUTABLE}
  "${CMAKE_CURRENT_LIST_DIR}/support/mac_boundary.py" "${MAC_SOURCE}"
  "${CMAKE_CURRENT_BINARY_DIR}/mac_validation.inc" COMMAND_ERROR_IS_FATAL ANY)
set(WEBSOCKET_PATCH "${CMAKE_CURRENT_LIST_DIR}/../zephcore/patches/zephyr/0020-websocket-buffered-poll.patch")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${WEBSOCKET_PATCH}")
execute_process(COMMAND ${Python3_EXECUTABLE}
  "${CMAKE_CURRENT_LIST_DIR}/support/websocket_patch.py" "${WEBSOCKET_PATCH}"
  "${CMAKE_CURRENT_BINARY_DIR}/websocket_poll.inc" COMMAND_ERROR_IS_FATAL ANY)

set(RADIO_CONFIG_SOURCE "${CMAKE_CURRENT_LIST_DIR}/../zephcore/adapters/radio/LoRaRadio.cpp")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${RADIO_CONFIG_SOURCE}")
execute_process(COMMAND ${Python3_EXECUTABLE}
  "${CMAKE_CURRENT_LIST_DIR}/support/radio_config_boundary.py" "${RADIO_CONFIG_SOURCE}"
  "${CMAKE_CURRENT_BINARY_DIR}/radio_config.inc" COMMAND_ERROR_IS_FATAL ANY)

set(COMPANION_CLI_SOURCE "${CMAKE_CURRENT_LIST_DIR}/../zephcore/app/CompanionMesh.cpp")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${COMPANION_CLI_SOURCE}")
execute_process(COMMAND ${Python3_EXECUTABLE}
  "${CMAKE_CURRENT_LIST_DIR}/support/companion_cli_boundary.py" "${COMPANION_CLI_SOURCE}"
  "${CMAKE_CURRENT_BINARY_DIR}/companion_cli.inc" COMMAND_ERROR_IS_FATAL ANY)

option(ZEPHCORE_TEST_SANITIZERS "Enable host address/undefined behavior sanitizers" OFF)
set(SX127X_PATCH "${CMAKE_CURRENT_LIST_DIR}/../zephcore/patches/zephyr/0021-sx127x-rssi-callback.patch")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${SX127X_PATCH}")
execute_process(COMMAND ${Python3_EXECUTABLE}
  "${CMAKE_CURRENT_LIST_DIR}/support/sx127x_table_patch.py" "${SX127X_PATCH}"
  "${CMAKE_CURRENT_BINARY_DIR}/sx127x_table.inc" COMMAND_ERROR_IS_FATAL ANY)
set(PRODUCTION "${CMAKE_CURRENT_LIST_DIR}/../zephcore")
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(SX126X_PATCH "${PRODUCTION}/patches/zephyr/0003-lora-sx126x-native.patch")
set(LORA_RADIO_ZC "${PRODUCTION}/patches/zephyr-new/drivers/lora/native/common/lora_radio_zc.c")
set(SX126X_ZC "${PRODUCTION}/patches/zephyr-new/drivers/lora/native/sx126x/sx126x_zc.c")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
  "${SX126X_PATCH}" "${LORA_RADIO_ZC}" "${SX126X_ZC}"
  "${CMAKE_CURRENT_LIST_DIR}/support/extract_sx126x_helpers.py")
execute_process(COMMAND "${Python3_EXECUTABLE}"
  "${CMAKE_CURRENT_LIST_DIR}/support/extract_sx126x_helpers.py"
  "${SX126X_PATCH}" "${CMAKE_CURRENT_BINARY_DIR}/sx126x_helpers.inc"
  "${LORA_RADIO_ZC}" "${CMAKE_CURRENT_BINARY_DIR}/lora_radio_zc.inc"
  "${SX126X_ZC}" "${CMAKE_CURRENT_BINARY_DIR}/sx126x_zc.inc"
  COMMAND_ERROR_IS_FATAL ANY)
add_compile_definitions(CONFIG_ZEPHCORE_PACKET_FILTER=1)
add_executable(zephcore_unit
  unit/configurator_tests.cpp
  unit/cli_help_tests.cpp
  ${PRODUCTION}/helpers/CliHelp.cpp
  unit/rxps_tests.cpp
  ${PRODUCTION}/helpers/RxPowerSaving.cpp
  unit/packet_filter_tests.cpp
  ${PRODUCTION}/helpers/PacketFilter.cpp
  unit/forward_filter_tests.cpp
  support/mac_boundary.cpp
  ${PRODUCTION}/helpers/ForwardFilter.cpp
  unit/sx127x_table_tests.cpp
  unit/sx127x_rssi_tests.cpp
  unit/radio_config_tests.cpp
  unit/antenna_stats_tests.cpp
  unit/pingbot_tests.cpp
  ${PRODUCTION}/helpers/PingBot.cpp
  unit/websocket_poll_tests.cpp
  support/websocket_poll_boundary.c
  unit/observer_display_tests.cpp
  ${PRODUCTION}/helpers/ui/observer_text.cpp
  unit/led_lifecycle_tests.cpp
  ${PRODUCTION}/helpers/MqttAuth.cpp
    ${PRODUCTION}/helpers/MqttConfig.c
    ${PRODUCTION}/helpers/MqttPresets.c
  unit/mqtt_config_tests.cpp
  support/mqtt_six_slots.c
  unit/mqtt_tests.cpp
  support/mqtt_publisher_boundary.c
  unit/main.cpp
  unit/dedup_tests.cpp
  unit/packet_tests.cpp
  unit/policy_tests.cpp
  unit/filter_tests.cpp
  ${PRODUCTION}/helpers/FwdFilter.cpp
  unit/forwarder_rules_tests.cpp
  ${PRODUCTION}/helpers/ForwarderRules.cpp
  unit/forwarder_policy_tests.cpp
  ${PRODUCTION}/helpers/ForwarderPolicy.cpp
  unit/twin_guard_tests.cpp
  ${PRODUCTION}/helpers/TwinGuard.cpp
  unit/power_budget_tests.cpp
  unit/privacy_tests.cpp
  unit/pool_tests.cpp
  unit/contention_tests.cpp
  unit/adaptive_advert_tests.cpp
  unit/advert_tests.cpp
  unit/dispatcher_tests.cpp
  unit/identity_tests.cpp
  unit/timesync_tests.cpp
  unit/clock_slew_tests.cpp
  unit/helper_tests.cpp
  unit/radio_tests.cpp
  unit/sx126x_heltec_tests.cpp
  unit/sx126x_rx_gate_tests.cpp
  unit/sx126x_zc_tests.cpp
  unit/recovery_tests.cpp
  unit/lora_timing_tests.cpp
  unit/prefs_codec_tests.cpp
  unit/prefs_json_tests.cpp
  unit/lpp_tests.cpp
  unit/telemetry_text_tests.cpp
  unit/gps_cli_text_tests.cpp
  unit/gps_guard_tests.cpp
  unit/kiss_modem_tests.cpp
  unit/chat_contacts_tests.cpp
  unit/env_sensor_tests.cpp
  support/hash_capture.cpp
  support/identity_utils_boundary.cpp
  ${PRODUCTION}/src/Dispatcher.cpp
  ${PRODUCTION}/src/Identity.cpp
  ${PRODUCTION}/lib/monocypher/monocypher.c
  ${PRODUCTION}/lib/monocypher/monocypher-ed25519.c
  ${PRODUCTION}/src/Packet.cpp
  ${PRODUCTION}/src/StaticPoolPacketManager.cpp
  ${PRODUCTION}/src/Mesh.cpp
  ${PRODUCTION}/helpers/BaseChatMesh.cpp
  ${PRODUCTION}/src/ContentionTracker.cpp
  ${PRODUCTION}/helpers/AdvertDataHelpers.cpp
  ${PRODUCTION}/helpers/MeshTimeSync.cpp
  ${PRODUCTION}/helpers/PowerBudget.cpp
  ${PRODUCTION}/helpers/PrivacyEngine.cpp
  ${PRODUCTION}/helpers/battery_curve.c
  ${PRODUCTION}/adapters/radio/CadController.cpp
  ${PRODUCTION}/helpers/PrefsCodec.cpp
  ${PRODUCTION}/helpers/PrefsJson.cpp
  ${PRODUCTION}/helpers/ConfigSerializer.cpp
  ${PRODUCTION}/helpers/ui/telemetry_text.cpp
  ${PRODUCTION}/helpers/gps_cli_text.cpp
  ${PRODUCTION}/helpers/gps_guard.cpp
  ${PRODUCTION}/app/KissModem.cpp
  ${PRODUCTION}/adapters/sensors/ZephyrEnvSensors.cpp
)
target_compile_features(zephcore_unit PRIVATE cxx_std_17)
target_compile_definitions(zephcore_unit PRIVATE CONFIG_MBEDTLS_HAVE_TIME_DATE=1 CONFIG_MAX_TOKEN_LEN=256 CONFIG_ZEPHCORE_PACKET_LOGGING=0
  CONFIG_ZEPHCORE_UI_DESIGN_JOYSTICK=1 CONFIG_ZEPHCORE_UI_DESIGN_BUTTON=0)
set_source_files_properties(${PRODUCTION}/adapters/sensors/ZephyrEnvSensors.cpp
  PROPERTIES COMPILE_DEFINITIONS "CONFIG_SENSOR=1;CONFIG_PM_DEVICE=1;CONFIG_ZEPHCORE_SENSORS_LOG_LEVEL=0")
set_source_files_properties(unit/sx127x_rssi_tests.cpp PROPERTIES
  INCLUDE_DIRECTORIES "${CMAKE_CURRENT_LIST_DIR}/support/radio_ops")
target_include_directories(zephcore_unit PRIVATE
  "${CMAKE_CURRENT_BINARY_DIR}" support unit ${PRODUCTION} ${PRODUCTION}/include ${PRODUCTION}/helpers ${PRODUCTION}/helpers/compat
  ${CMAKE_CURRENT_BINARY_DIR}
  support unit ${PRODUCTION} ${PRODUCTION}/include ${PRODUCTION}/helpers ${PRODUCTION}/helpers/compat
  ${PRODUCTION}/lib/monocypher
  ${PRODUCTION}/adapters/radio
  ${PRODUCTION}/adapters/sensors
  ${PRODUCTION}/patches/zephyr-new/include ${PRODUCTION}/patches/zephyr-new/drivers/lora/lr11xx)
if(MSVC)
  target_compile_options(zephcore_unit PRIVATE /W4)
else()
  target_compile_options(zephcore_unit PRIVATE -Wall -Wextra -Wpedantic)
endif()
if(ZEPHCORE_TEST_SANITIZERS)
  if(WIN32 OR MSVC)
    message(FATAL_ERROR "Use the Linux host target for address/undefined sanitizers")
  endif()
  target_compile_options(zephcore_unit PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer -fno-pie)
  target_link_options(zephcore_unit PRIVATE -fsanitize=address,undefined -no-pie)
endif()

set_source_files_properties(unit/led_lifecycle_tests.cpp PROPERTIES
  INCLUDE_DIRECTORIES "${CMAKE_CURRENT_LIST_DIR}/support/ui")

set_source_files_properties(support/mqtt_publisher_boundary.c PROPERTIES
  INCLUDE_DIRECTORIES "${CMAKE_CURRENT_LIST_DIR}/support/mqtt")
