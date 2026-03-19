// =============================================================================
// MeshtasticHandler — Meshtastic RX packet decoder
// Phase 3: Basic header parsing + text message extraction
// =============================================================================

#include "MeshtasticHandler.h"
#include <esp_heap_caps.h>

void MeshtasticHandler::begin() {
    _messages.reserve(MAX_MESSAGES);
    Serial.println("[MESH] MeshtasticHandler initialized");
}

void MeshtasticHandler::poll(SX1262* radio) {
    if (!radio) return;

    // Check if DIO1 interrupt fired (packet available)
    if (!radio->packetAvailable) return;
    radio->packetAvailable = false;

    int packetSize = radio->parsePacket();
    if (packetSize <= 0) return;

    int rssi = radio->packetRssi();
    float snr = radio->packetSnr();

    const uint8_t* raw = radio->packetBuffer();

    Serial.printf("[MESH] RX %d bytes, RSSI=%d, SNR=%.1f\n", packetSize, rssi, snr);
    Serial.printf("[MESH] Hex: ");
    for (int i = 0; i < packetSize && i < 32; i++) Serial.printf("%02X ", raw[i]);
    Serial.println();

    _totalRx++;

    if (decodePacket(raw, packetSize, rssi, snr)) {
        Serial.printf("[MESH] Decoded OK, total messages: %d\n", (int)_messages.size());
    }

    // Re-enter RX
    radio->receive();
}

bool MeshtasticHandler::decodePacket(const uint8_t* data, int len, int rssi, float snr) {
    // Meshtastic LoRa packet structure:
    // Bytes 0-3:  destination (little-endian uint32)
    // Bytes 4-7:  sender (little-endian uint32)
    // Bytes 8-11: packetId (little-endian uint32)
    // Byte 12:    flags (hop_limit:3, want_ack:1, via_mqtt:1, hop_start:3)
    // Byte 13:    channel hash
    // Bytes 14+:  encrypted payload (Data message protobuf, encrypted with channel key)

    if (len < 16) {
        Serial.printf("[MESH] Packet too short: %d bytes\n", len);
        return false;
    }

    MeshPacketHeader hdr;
    hdr.destination = data[0] | (data[1] << 8) | (data[2] << 16) | (data[3] << 24);
    hdr.sender      = data[4] | (data[5] << 8) | (data[6] << 16) | (data[7] << 24);
    hdr.packetId    = data[8] | (data[9] << 8) | (data[10] << 16) | (data[11] << 24);
    hdr.flags       = data[12];
    hdr.channelHash = data[13];

    uint8_t hopLimit = hdr.flags & 0x07;
    bool wantAck = (hdr.flags >> 3) & 0x01;
    uint8_t hopStart = (hdr.flags >> 5) & 0x07;

    Serial.printf("[MESH] dest=0x%08X sender=0x%08X id=0x%08X hops=%d/%d ack=%d ch=0x%02X\n",
                  hdr.destination, hdr.sender, hdr.packetId,
                  hopStart - hopLimit, hopStart, wantAck, hdr.channelHash);

    // Store the message
    MeshMessage msg;
    msg.sender = hdr.sender;
    msg.packetId = hdr.packetId;
    msg.rssi = rssi;
    msg.snr = snr;
    msg.receivedAt = millis();
    msg.portNum = 0;  // Unknown until decrypted
    msg.rawLen = min((uint16_t)(len - 14), (uint16_t)sizeof(msg.raw));
    memcpy(msg.raw, data + 14, msg.rawLen);

    // Note: Meshtastic encrypts the payload with AES-256-CTR using the channel key.
    // Without the key, we can only see the header. The default channel key is well-known:
    // "1PG7OiApB1nwvP+rz05pAQ==" (base64) for LongFast default channel.
    // Phase 3+: Add AES decryption with configurable channel keys.
    msg.text = String("[encrypted]");

    // Ring buffer: evict oldest if full
    if (_messages.size() >= MAX_MESSAGES) {
        _messages.erase(_messages.begin());
    }
    _messages.push_back(msg);

    return true;
}
