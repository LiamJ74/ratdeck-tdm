// =============================================================================
// RadioArbitrator — Time-Division Multiplexing for SX1262
// =============================================================================

#include "RadioArbitrator.h"
#include "config/BoardConfig.h"

void RadioArbitrator::begin(SX1262* radio) {
    _radio = radio;
    _slotStartMs = millis();
    _currentSlotReticulum = true;

    // Default Reticulum profile from current BoardConfig defaults
    _retProfile.frequency      = LORA_DEFAULT_FREQ;
    _retProfile.spreadingFactor = LORA_DEFAULT_SF;
    _retProfile.bandwidth      = LORA_DEFAULT_BW;
    _retProfile.codingRate     = LORA_DEFAULT_CR;
    _retProfile.txPower        = LORA_DEFAULT_TX_POWER;
    _retProfile.preambleLength = LORA_DEFAULT_PREAMBLE;
    _retProfile.syncWord       = SYNC_WORD_6X;  // 0x1424

    // Default Meshtastic LongFast profile
    _meshProfile = defaultMeshtasticProfile();

    Serial.println("[TDM] RadioArbitrator initialized");
    Serial.printf("[TDM] Reticulum: %.3f MHz SF%d BW%lu sync=0x%04X\n",
                  _retProfile.frequency / 1e6, _retProfile.spreadingFactor,
                  (unsigned long)_retProfile.bandwidth, _retProfile.syncWord);
    Serial.printf("[TDM] Meshtastic: %.3f MHz SF%d BW%lu sync=0x%04X\n",
                  _meshProfile.frequency / 1e6, _meshProfile.spreadingFactor,
                  (unsigned long)_meshProfile.bandwidth, _meshProfile.syncWord);
}

RadioProfile RadioArbitrator::defaultMeshtasticProfile() {
    RadioProfile p;
    // Meshtastic LongFast, EU868 channel 0
    p.frequency      = MESH_DEFAULT_FREQ;   // region default (see BoardConfig.h)
    p.spreadingFactor = 11;
    p.bandwidth      = 250000;      // 250 kHz
    p.codingRate     = 5;           // 4/5 (CR=1 in Meshtastic)
    p.txPower        = 17;
    p.preambleLength = 16;
    p.syncWord       = 0x2B;        // Meshtastic sync word
    return p;
}

void RadioArbitrator::setMode(RadioMode mode) {
    if (mode == _mode) return;
    _mode = mode;

    switch (mode) {
        case RADIO_MODE_RETICULUM:
            switchToReticulum();
            Serial.println("[TDM] Mode: Reticulum only");
            break;
        case RADIO_MODE_MESHTASTIC:
            switchToMeshtastic();
            Serial.println("[TDM] Mode: Meshtastic only");
            break;
        case RADIO_MODE_TDM:
            _currentSlotReticulum = true;
            _slotStartMs = millis();
            switchToReticulum();
            Serial.printf("[TDM] Mode: TDM (slot=%dms, duty=%.0f%% Ret)\n",
                          _slotDurationMs, _retDuty * 100);
            break;
    }
}

void RadioArbitrator::setReticulumDuty(float duty) {
    if (duty < 0.0f) duty = 0.0f;
    if (duty > 1.0f) duty = 1.0f;
    _retDuty = duty;
}

void RadioArbitrator::loop() {
    if (!_radio || _mode != RADIO_MODE_TDM) return;

    unsigned long now = millis();
    unsigned long elapsed = now - _slotStartMs;

    // Calculate current slot duration based on duty cycle
    uint32_t currentSlotMs;
    if (_currentSlotReticulum) {
        currentSlotMs = (uint32_t)(_slotDurationMs * 2 * _retDuty);
    } else {
        currentSlotMs = (uint32_t)(_slotDurationMs * 2 * (1.0f - _retDuty));
    }
    // Minimum slot duration: 500ms
    if (currentSlotMs < 500) currentSlotMs = 500;

    if (elapsed >= currentSlotMs) {
        // Time to switch
        if (_currentSlotReticulum) {
            switchToMeshtastic();
        } else {
            switchToReticulum();
        }
        _slotStartMs = now;
    }
}

bool RadioArbitrator::isReticulumSlot() const {
    switch (_mode) {
        case RADIO_MODE_RETICULUM:  return true;
        case RADIO_MODE_MESHTASTIC: return false;
        case RADIO_MODE_TDM:        return _currentSlotReticulum;
    }
    return true;
}

bool RadioArbitrator::isMeshtasticSlot() const {
    return !isReticulumSlot();
}

void RadioArbitrator::applyProfile(const RadioProfile& profile) {
    if (!_radio) return;

    unsigned long startUs = micros();

    // Full reconfiguration — no incremental writes (avoids corruption)
    _radio->standby();
    _radio->setFrequency(profile.frequency);
    _radio->setSpreadingFactor(profile.spreadingFactor);
    _radio->setSignalBandwidth(profile.bandwidth);
    _radio->setCodingRate4(profile.codingRate);
    _radio->setTxPower(profile.txPower);
    _radio->setPreambleLength(profile.preambleLength);

    // Set sync word
    // Meshtastic uses a conceptual single-byte sync word (0x2B) that maps to
    // SX1262 register format: MSB = ((sw >> 4) & 0x0F) << 4 | 0x04,
    //                          LSB = (sw & 0x0F) << 4 | 0x04
    // For Meshtastic 0x2B -> 0x24B4
    // For Reticulum/LoRa the sync word is already in SX1262 16-bit format (0x1424)
    if (profile.syncWord <= 0xFF) {
        uint16_t sw16 = (((profile.syncWord >> 4) & 0x0F) << 12) | 0x0400 |
                         ((profile.syncWord & 0x0F) << 4) | 0x0004;
        _radio->setSyncWord(sw16);
    } else {
        _radio->setSyncWord(profile.syncWord);
    }

    // Re-enter RX mode
    _radio->receive();

    _lastSwitchUs = (uint32_t)(micros() - startUs);
    _switchCount++;
}

void RadioArbitrator::switchToReticulum() {
    _currentSlotReticulum = true;
    applyProfile(_retProfile);

    Serial.printf("[TDM] -> Reticulum (switch #%u, %uus)\n",
                  _switchCount, _lastSwitchUs);

    if (_slotCb) _slotCb(true);
}

void RadioArbitrator::switchToMeshtastic() {
    _currentSlotReticulum = false;
    applyProfile(_meshProfile);

    Serial.printf("[TDM] -> Meshtastic (switch #%u, %uus)\n",
                  _switchCount, _lastSwitchUs);

    if (_slotCb) _slotCb(false);
}
