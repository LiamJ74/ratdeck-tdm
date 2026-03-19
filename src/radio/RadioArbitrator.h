#pragma once

// =============================================================================
// RadioArbitrator — Time-Division Multiplexing for SX1262
// Alternates radio configuration between Reticulum and Meshtastic slots.
// =============================================================================

#include <Arduino.h>
#include "SX1262.h"

enum RadioMode : uint8_t {
    RADIO_MODE_RETICULUM  = 0,   // Reticulum only (default, legacy behavior)
    RADIO_MODE_MESHTASTIC = 1,   // Meshtastic only
    RADIO_MODE_TDM        = 2,   // Time-Division Multiplexing
};

// Radio configuration profile for one protocol
struct RadioProfile {
    uint32_t frequency;
    uint8_t  spreadingFactor;
    uint32_t bandwidth;
    uint8_t  codingRate;     // denominator: 5=4/5, 6=4/6, etc.
    int8_t   txPower;
    long     preambleLength;
    uint16_t syncWord;       // SX1262 sync word register value
};

class RadioArbitrator {
public:
    void begin(SX1262* radio);

    // Mode control
    void setMode(RadioMode mode);
    RadioMode getMode() const { return _mode; }

    // TDM parameters
    void setSlotDuration(uint32_t ms) { _slotDurationMs = ms; }
    uint32_t getSlotDuration() const { return _slotDurationMs; }

    // Duty cycle: 0.0 = all Meshtastic, 1.0 = all Reticulum
    void setReticulumDuty(float duty);
    float getReticulumDuty() const { return _retDuty; }

    // Radio profiles
    void setReticulumProfile(const RadioProfile& profile) { _retProfile = profile; }
    void setMeshtasticProfile(const RadioProfile& profile) { _meshProfile = profile; }
    const RadioProfile& reticulumProfile() const { return _retProfile; }
    const RadioProfile& meshtasticProfile() const { return _meshProfile; }

    // Call every loop() iteration — handles slot transitions
    void loop();

    // Query current slot
    bool isReticulumSlot() const;
    bool isMeshtasticSlot() const;

    // Slot transition callback
    using SlotCallback = void(*)(bool isReticulum);
    void setSlotCallback(SlotCallback cb) { _slotCb = cb; }

    // Stats
    uint32_t switchCount() const { return _switchCount; }
    uint32_t lastSwitchTimeUs() const { return _lastSwitchUs; }

    // Default Meshtastic LongFast EU868 profile
    static RadioProfile defaultMeshtasticProfile();

private:
    void applyProfile(const RadioProfile& profile);
    void switchToReticulum();
    void switchToMeshtastic();

    SX1262* _radio = nullptr;
    RadioMode _mode = RADIO_MODE_RETICULUM;

    // TDM state
    bool _currentSlotReticulum = true;
    unsigned long _slotStartMs = 0;
    uint32_t _slotDurationMs = 3000;  // 3 seconds per slot
    float _retDuty = 0.5f;            // 50/50 by default

    // Radio profiles
    RadioProfile _retProfile = {};
    RadioProfile _meshProfile = {};

    // Stats
    uint32_t _switchCount = 0;
    uint32_t _lastSwitchUs = 0;

    SlotCallback _slotCb = nullptr;
};
