/* SPDX-License-Identifier: MIT */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif
const char *zephcore_build_revision(void);
const char *zephcore_firmware_version(void);
/* MQTT status client_version: "zephcoretomqtt/1.1/<firmware>-<revision>". */
const char *zephcore_client_version(void);
#ifdef __cplusplus
}
#endif
