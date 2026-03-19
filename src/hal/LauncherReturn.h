#pragma once

// =============================================================================
// LauncherReturn — Reboot back to bmorcelli/Launcher
// The Launcher lives in the "test" (factory) partition at 0x10000.
// =============================================================================

#include <Arduino.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>

namespace LauncherReturn {

// Check if we were booted from an OTA partition (i.e. Launcher is present)
inline bool isLauncherPresent() {
    const esp_partition_t* factory = esp_partition_find_first(
        ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_TEST, nullptr);
    if (!factory) {
        factory = esp_partition_find_first(
            ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_FACTORY, nullptr);
    }
    return factory != nullptr;
}

// Reboot back to the Launcher (factory/test partition)
inline void returnToLauncher() {
    Serial.println("[LAUNCHER] Returning to Launcher...");

    // Find the factory/test partition where the Launcher lives
    const esp_partition_t* factory = esp_partition_find_first(
        ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_TEST, nullptr);
    if (!factory) {
        factory = esp_partition_find_first(
            ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_FACTORY, nullptr);
    }

    if (factory) {
        esp_ota_set_boot_partition(factory);
        Serial.printf("[LAUNCHER] Boot partition set to: %s @ 0x%X\n",
                      factory->label, (unsigned)factory->address);
    } else {
        Serial.println("[LAUNCHER] No factory/test partition found, rebooting anyway");
    }

    delay(100);
    ESP.restart();
}

}  // namespace LauncherReturn
