#pragma once

// =============================================================================
// MeshtasticHandler — Receives and decodes Meshtastic packets
// Phase 3: RX-only monitoring of the Meshtastic mesh network.
// =============================================================================

#include <Arduino.h>
#include "radio/SX1262.h"
#include <vector>

// Meshtastic packet header (4 bytes, from mesh.proto)
struct MeshPacketHeader {
    uint32_t destination;   // Node number (0xFFFFFFFF = broadcast)
    uint32_t sender;        // Sender node number
    uint32_t packetId;      // Unique packet ID
    uint8_t  flags;         // hop_limit:3, want_ack:1, via_mqtt:1, hop_start:3
    uint8_t  channelHash;   // Hash of channel name
};

// Decoded Meshtastic message (stored in ring buffer)
struct MeshMessage {
    uint32_t sender;
    uint32_t packetId;
    int16_t  rssi;
    float    snr;
    unsigned long receivedAt;
    uint8_t  portNum;       // Meshtastic port number (1=TEXT, 3=POSITION, 4=NODEINFO, etc.)
    String   text;          // Decoded text (for TEXT_MESSAGE_APP)
    uint8_t  raw[256];      // Raw payload for future decoding
    uint16_t rawLen;
};

class MeshtasticHandler {
public:
    void begin();

    // Call during Meshtastic slots to check for incoming packets
    void poll(SX1262* radio);

    // Access received messages
    size_t messageCount() const { return _messages.size(); }
    const MeshMessage& getMessage(size_t index) const { return _messages[index]; }
    const std::vector<MeshMessage>& messages() const { return _messages; }

    // Stats
    uint32_t totalPacketsRx() const { return _totalRx; }
    uint32_t crcErrors() const { return _crcErrors; }

    // Clear message buffer
    void clearMessages() { _messages.clear(); }

private:
    bool decodePacket(const uint8_t* data, int len, int rssi, float snr);

    std::vector<MeshMessage> _messages;  // Ring buffer in PSRAM
    uint32_t _totalRx = 0;
    uint32_t _crcErrors = 0;

    static constexpr size_t MAX_MESSAGES = 100;
};
