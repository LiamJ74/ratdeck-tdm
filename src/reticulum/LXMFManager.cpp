// Direct port from Ratputer — LXMF messaging protocol
// Extended with propagation node support and Link/Resource delivery
#include "LXMFManager.h"
#include "config/Config.h"
#include <Transport.h>
#include <time.h>

LXMFManager* LXMFManager::_instance = nullptr;

bool LXMFManager::begin(ReticulumManager* rns, MessageStore* store) {
    _rns = rns; _store = store; _instance = this;
    RNS::Destination& dest = _rns->destination();
    dest.set_packet_callback(onPacketReceived);
    dest.set_link_established_callback(onLinkEstablished);
    Serial.println("[LXMF] Manager started");
    return true;
}

void LXMFManager::loop() {
    // --- Outgoing queue drain ---
    if (!_outQueue.empty()) {
        unsigned long now = millis();
        int processed = 0;

        for (auto it = _outQueue.begin(); it != _outQueue.end(); ) {
            if (processed >= 3 || (processed > 0 && millis() - now >= 10)) break;

            LXMFMessage& msg = *it;

            // Per-message retry cooldown: 2 seconds between attempts
            if (msg.retries > 0 && (millis() - msg.lastRetryMs) < 2000) { ++it; continue; }

            msg.lastRetryMs = millis();

            // Try direct first; after LXMF_DIRECT_MAX_RETRIES, try propagation
            bool sent = false;
            if (msg.retries < LXMF_DIRECT_MAX_RETRIES) {
                sent = sendDirect(msg);
            } else if (hasPropagationNode()) {
                sent = sendViaPropagation(msg);
            } else {
                sent = sendDirect(msg);  // No prop node, keep trying direct
            }

            if (sent) {
                processed++;
                Serial.printf("[LXMF] Queue drain: status=%s dest=%s\n",
                              msg.statusStr(), msg.destHash.toHex().substr(0, 8).c_str());

                // Persist updated status
                std::string peerHex = msg.destHash.toHex();
                if (_store && msg.savedCounter > 0) {
                    _store->updateMessageStatusByCounter(peerHex, msg.savedCounter, false, msg.status);
                } else if (_store) {
                    _store->updateMessageStatus(peerHex, msg.timestamp, false, msg.status);
                }

                if (_statusCb) {
                    _statusCb(peerHex, msg.timestamp, msg.status);
                }
                it = _outQueue.erase(it);
            } else {
                ++it;
            }
        }
    }

    // --- Propagation sync ---
    propSyncLoop();
}

bool LXMFManager::sendMessage(const RNS::Bytes& destHash, const std::string& content, const std::string& title) {
    LXMFMessage msg;
    msg.sourceHash = _rns->destination().hash();
    msg.destHash = destHash;
    // Use real epoch time when NTP is synced, uptime fallback otherwise
    time_t now = time(nullptr);
    if (now > 1700000000) {
        msg.timestamp = (double)now;
    } else {
        msg.timestamp = millis() / 1000.0;
    }
    msg.content = content;
    msg.title = title;
    msg.incoming = false;
    msg.status = LXMFStatus::QUEUED;
    if ((int)_outQueue.size() >= RATDECK_MAX_OUTQUEUE) { _outQueue.pop_front(); }
    _outQueue.push_back(msg);
    // Immediately save with QUEUED status
    if (_store) { _store->saveMessage(_outQueue.back()); }

    // Proactively request path
    if (!RNS::Transport::has_path(destHash)) {
        RNS::Transport::request_path(destHash);
        Serial.printf("[LXMF] Message queued for %s — requesting path\n",
                      destHash.toHex().substr(0, 8).c_str());
    }
    return true;
}

void LXMFManager::onOutLinkEstablished(RNS::Link& link) {
    if (!_instance) return;
    Serial.printf("[LXMF] Outbound link established to %s\n",
                  _instance->_outLinkDestHash.toHex().substr(0, 12).c_str());
    // _outLink already holds the link (stored at creation time)
    _instance->_outLinkPending = false;
}

void LXMFManager::onOutLinkClosed(RNS::Link& link) {
    if (!_instance) return;
    Serial.printf("[LXMF] Outbound link closed (reason=%d)\n", link.teardown_reason());
    _instance->_outLink = {RNS::Type::NONE};
    _instance->_outLinkPending = false;
    _instance->_outLinkDestHash = RNS::Bytes();
}

bool LXMFManager::sendDirect(LXMFMessage& msg) {
    Serial.printf("[LXMF] sendDirect: dest=%s (retry %d)\n",
                  msg.destHash.toHex().substr(0, 12).c_str(), msg.retries);

    RNS::Identity recipientId = RNS::Identity::recall(msg.destHash);
    if (!recipientId) {
        msg.retries++;
        if (msg.retries == 1 || msg.retries % 10 == 0) {
            Serial.printf("[LXMF] Requesting path for %s\n",
                          msg.destHash.toHex().substr(0, 8).c_str());
            RNS::Transport::request_path(msg.destHash);
        }
        if (msg.retries >= 30) {
            msg.status = LXMFStatus::FAILED;
            return true;
        }
        return false;
    }

    // Ensure path exists
    if (!RNS::Transport::has_path(msg.destHash)) {
        msg.retries++;
        if (msg.retries == 1 || msg.retries % 5 == 0) {
            RNS::Transport::request_path(msg.destHash);
        }
        if (msg.retries >= 30) {
            msg.status = LXMFStatus::FAILED;
            return true;
        }
        return false;
    }

    // Check if we have an active link to this destination
    if (_outLink && _outLinkDestHash == msg.destHash
        && _outLink.status() == RNS::Type::Link::ACTIVE && !_outLinkPending) {
        // Link is active — send via link packet
        std::vector<uint8_t> payload = msg.packFull(_rns->identity());
        if (payload.empty()) { msg.status = LXMFStatus::FAILED; return true; }
        RNS::Bytes payloadBytes(payload.data(), payload.size());

        msg.status = LXMFStatus::SENDING;
        Serial.printf("[LXMF] Sending %d bytes via link to %s\n",
                      (int)payloadBytes.size(), msg.destHash.toHex().substr(0, 12).c_str());
        RNS::Packet packet(_outLink, payloadBytes);
        RNS::PacketReceipt receipt = packet.send();
        if (receipt) {
            msg.status = LXMFStatus::SENT;
            msg.messageId = RNS::Identity::full_hash(payloadBytes);
            Serial.printf("[LXMF] SENT OK via link: %d bytes\n", (int)payloadBytes.size());
        } else {
            Serial.println("[LXMF] Link send failed, tearing down link");
            _outLink.teardown();
            _outLink = {RNS::Type::NONE};
            _outLinkDestHash = RNS::Bytes();
            msg.status = LXMFStatus::FAILED;
        }
        return true;
    }

    // No active link — establish one
    if (_outLinkPending && _outLinkDestHash == msg.destHash) {
        // Link is being established, wait
        if (millis() - _outLinkStarted > 30000) {
            Serial.println("[LXMF] Link establishment timeout, retrying");
            _outLinkPending = false;
            _outLinkDestHash = RNS::Bytes();
            msg.retries++;
            if (msg.retries >= 30) { msg.status = LXMFStatus::FAILED; return true; }
        }
        return false;  // Keep waiting
    }

    // Start establishing a new link
    RNS::Destination outDest(recipientId, RNS::Type::Destination::OUT,
        RNS::Type::Destination::SINGLE, msg.destHash);

    Serial.printf("[LXMF] Establishing link to %s\n",
                  msg.destHash.toHex().substr(0, 12).c_str());
    _outLinkDestHash = msg.destHash;
    _outLinkPending = true;
    _outLinkStarted = millis();
    _outLink = RNS::Link(outDest, onOutLinkEstablished, onOutLinkClosed);
    return false;  // Wait for link to establish
}

// --- Propagation support ---

bool LXMFManager::sendViaPropagation(LXMFMessage& msg) {
    if (!hasPropagationNode()) {
        Serial.println("[LXMF-PROP] No propagation node configured");
        return false;
    }

    // Check if we know the propagation node's identity
    RNS::Identity propId = RNS::Identity::recall(_propNodeHash);
    if (!propId) {
        msg.retries++;
        if (msg.retries == 1 || msg.retries % 5 == 0) {
            Serial.printf("[LXMF-PROP] Requesting path for prop node %s\n",
                          _propNodeHash.toHex().substr(0, 8).c_str());
            RNS::Transport::request_path(_propNodeHash);
        }
        if (msg.retries >= 30) {
            msg.status = LXMFStatus::FAILED;
            return true;
        }
        return false;
    }

    // Build destination to propagation node's lxmf.propagation
    RNS::Destination propDest(propId, RNS::Type::Destination::OUT,
        RNS::Type::Destination::SINGLE, "lxmf", "propagation");

    // Check path to propagation node
    RNS::Bytes propDestHash = propDest.hash();
    if (!RNS::Transport::has_path(propDestHash) && !RNS::Transport::has_path(_propNodeHash)) {
        msg.retries++;
        if (msg.retries % 5 == 0) {
            RNS::Transport::request_path(propDestHash);
            RNS::Transport::request_path(_propNodeHash);
        }
        if (msg.retries >= 30) {
            msg.status = LXMFStatus::FAILED;
            return true;
        }
        return false;
    }

    // Pack the LXMF message
    std::vector<uint8_t> payload = msg.packFull(_rns->identity());
    if (payload.empty()) { msg.status = LXMFStatus::FAILED; return true; }
    RNS::Bytes payloadBytes(payload.data(), payload.size());

    // For small messages, send as packet to propagation node
    if (payloadBytes.size() <= RNS::Type::Reticulum::MDU) {
        msg.status = LXMFStatus::SENDING;
        Serial.printf("[LXMF-PROP] Sending %d bytes via propagation node %s\n",
                      (int)payloadBytes.size(), _propNodeHash.toHex().substr(0, 8).c_str());
        RNS::Packet packet(propDest, payloadBytes);
        RNS::PacketReceipt receipt = packet.send();
        if (receipt) {
            msg.status = LXMFStatus::SENT;
            msg.messageId = RNS::Identity::full_hash(payloadBytes);
            Serial.printf("[LXMF-PROP] SENT OK via propagation: %d bytes\n", (int)payloadBytes.size());
        } else {
            Serial.println("[LXMF-PROP] send via propagation FAILED");
            msg.status = LXMFStatus::FAILED;
        }
        return true;
    }

    // For large messages, we'd need Link+Resource (not yet implemented for send)
    Serial.printf("[LXMF-PROP] Message too large for packet propagation: %d bytes\n", (int)payloadBytes.size());
    msg.status = LXMFStatus::FAILED;
    return true;
}

// --- Propagation sync (receive from propagation node) ---

void LXMFManager::requestPropSync() {
    _propSyncRequested = true;
    Serial.println("[LXMF-PROP] Manual sync requested");
}

void LXMFManager::propSyncLoop() {
    if (!hasPropagationNode()) return;

    unsigned long now = millis();

    // Periodic sync or manual request
    bool shouldSync = _propSyncRequested ||
                      (now - _lastPropSync >= LXMF_PROP_SYNC_INTERVAL_MS);
    if (!shouldSync) return;

    // Don't sync if we already have a pending link
    if (_propLinkPending) {
        // Check for timeout
        if (_propLink && _propLink.status() == RNS::Type::Link::ACTIVE) {
            _propLinkPending = false;
            // Link is active — send any pending propagation messages
            propSendPending();
        } else if (now - _lastPropSync > LXMF_PROP_LINK_TIMEOUT_MS) {
            Serial.println("[LXMF-PROP] Link establishment timed out");
            _propLinkPending = false;
            if (_propLink) _propLink.teardown();
            _propLink = RNS::Link(RNS::Type::NONE);
        }
        return;
    }

    // Check if we know the prop node identity
    RNS::Identity propId = RNS::Identity::recall(_propNodeHash);
    if (!propId) {
        if (_propSyncRequested || (now - _lastPropSync >= LXMF_PROP_SYNC_INTERVAL_MS)) {
            RNS::Transport::request_path(_propNodeHash);
            Serial.printf("[LXMF-PROP] Requesting path for prop node %s\n",
                          _propNodeHash.toHex().substr(0, 8).c_str());
            _lastPropSync = now;
            _propSyncRequested = false;
        }
        return;
    }

    // Build destination and check path
    RNS::Destination propDest(propId, RNS::Type::Destination::OUT,
        RNS::Type::Destination::SINGLE, "lxmf", "propagation");

    if (!RNS::Transport::has_path(propDest.hash()) && !RNS::Transport::has_path(_propNodeHash)) {
        RNS::Transport::request_path(propDest.hash());
        RNS::Transport::request_path(_propNodeHash);
        _lastPropSync = now;
        _propSyncRequested = false;
        return;
    }

    // Establish link to propagation node
    Serial.printf("[LXMF-PROP] Establishing link to propagation node %s\n",
                  _propNodeHash.toHex().substr(0, 8).c_str());

    _propLink = RNS::Link(propDest, onPropLinkEstablished, onPropLinkClosed);
    _propLinkPending = true;
    _lastPropSync = now;
    _propSyncRequested = false;
}

void LXMFManager::propSendPending() {
    // Once prop link is established, we could send pending messages
    // and request sync. For now, log that link is ready.
    if (!_propLink || _propLink.status() != RNS::Type::Link::ACTIVE) return;

    Serial.printf("[LXMF-PROP] Propagation link active, rtt=%.1fms\n",
                  _propLink.rtt() * 1000.0);

    // Send any messages that were waiting for propagation
    // (The main queue handles this via sendViaPropagation using packet delivery)
}

void LXMFManager::onPropLinkEstablished(RNS::Link& link) {
    if (!_instance) return;
    Serial.println("[LXMF-PROP] Propagation link established!");
    _instance->_propLinkPending = false;

    // Set up packet callback on the prop link to receive sync responses
    link.set_packet_callback([](const RNS::Bytes& data, const RNS::Packet& packet) {
        if (!_instance) return;
        Serial.printf("[LXMF-PROP] Received %d bytes from propagation node\n", (int)data.size());
        _instance->processIncoming(data.data(), data.size(), packet.destination_hash());
    });

    // Accept resources on the prop link
    link.set_resource_strategy(RNS::Type::Link::ACCEPT_ALL);
    link.set_resource_concluded_callback([](const RNS::Resource& resource) {
        if (!_instance) return;
        if (resource.status() == RNS::Type::Resource::COMPLETE) {
            const RNS::Bytes& data = resource.data();
            Serial.printf("[LXMF-PROP] Resource received from prop node: %d bytes\n", (int)data.size());
            if (data.size() >= 97) {
                _instance->processIncoming(data.data(), data.size(), _instance->_rns->destination().hash());
            }
        }
    });

    // Identify ourselves to the propagation node
    link.identify(_instance->_rns->identity());
}

void LXMFManager::onPropLinkClosed(RNS::Link& link) {
    if (!_instance) return;
    Serial.printf("[LXMF-PROP] Propagation link closed (reason=%d)\n",
                  (int)link.teardown_reason());
    _instance->_propLinkPending = false;
    _instance->_propLink = RNS::Link(RNS::Type::NONE);
}

// --- Incoming message handlers ---

void LXMFManager::onPacketReceived(const RNS::Bytes& data, const RNS::Packet& packet) {
    if (!_instance) return;
    Serial.printf("[LXMF] Packet received: %d bytes\n", (int)data.size());
    _instance->processIncoming(data.data(), data.size(), packet.destination_hash());
}

void LXMFManager::onLinkEstablished(RNS::Link& link) {
    if (!_instance) return;
    Serial.printf("[LXMF] Link established from peer (status=%d)\n", (int)link.status());

    // Handle packets over link
    link.set_packet_callback([](const RNS::Bytes& data, const RNS::Packet& packet) {
        if (!_instance) return;
        Serial.printf("[LXMF] Link packet received: %d bytes\n", (int)data.size());
        _instance->processIncoming(data.data(), data.size(), packet.destination_hash());
    });

    // Accept Resources over the link (Sideband sends LXMF via Resource for link delivery)
    link.set_resource_strategy(RNS::Type::Link::ACCEPT_ALL);
    link.set_resource_concluded_callback(onResourceConcluded);

    Serial.println("[LXMF] Link ready: accepting packets and resources");
}

void LXMFManager::onResourceConcluded(const RNS::Resource& resource) {
    if (!_instance) return;
    if (resource.status() == RNS::Type::Resource::COMPLETE) {
        const RNS::Bytes& data = resource.data();
        Serial.printf("[LXMF] Resource received: %d bytes (status=COMPLETE)\n", (int)data.size());
        if (data.size() >= 97) {  // Minimum LXMF message: 16+16+64+1
            _instance->processIncoming(data.data(), data.size(),
                                       _instance->_rns->destination().hash());
        } else {
            Serial.printf("[LXMF] Resource too small to be LXMF message: %d bytes\n", (int)data.size());
        }
    } else {
        Serial.printf("[LXMF] Resource concluded with status=%d\n", (int)resource.status());
    }
}

void LXMFManager::processIncoming(const uint8_t* data, size_t len, const RNS::Bytes& destHash) {
    LXMFMessage msg;
    if (!LXMFMessage::unpackFull(data, len, msg)) {
        Serial.printf("[LXMF] Failed to unpack incoming message (%d bytes)\n", (int)len);
        // Hex dump first 32 bytes for debugging
        Serial.printf("[LXMF] Hex: ");
        for (size_t i = 0; i < len && i < 32; i++) Serial.printf("%02X ", data[i]);
        Serial.println();
        return;
    }
    if (_rns && msg.sourceHash == _rns->destination().hash()) return;

    // Deduplication
    std::string msgIdHex = msg.messageId.toHex();
    if (_seenMessageIds.count(msgIdHex)) {
        Serial.printf("[LXMF] Duplicate message from %s (already seen)\n",
                      msg.sourceHash.toHex().substr(0, 8).c_str());
        return;
    }
    _seenMessageIds.insert(msgIdHex);
    if ((int)_seenMessageIds.size() > MAX_SEEN_IDS) {
        _seenMessageIds.erase(_seenMessageIds.begin());
    }

    msg.destHash = destHash;
    Serial.printf("[LXMF] Message from %s (%d bytes) content=\"%s\"\n",
                  msg.sourceHash.toHex().substr(0, 8).c_str(), (int)len,
                  msg.content.substr(0, 50).c_str());
    if (_store) { _store->saveMessage(msg); }
    if (_onMessage) { _onMessage(msg); }
}

const std::vector<std::string>& LXMFManager::conversations() const {
    if (_store) return _store->conversations();
    static std::vector<std::string> empty;
    return empty;
}

std::vector<LXMFMessage> LXMFManager::getMessages(const std::string& peerHex) const {
    if (_store) return _store->loadConversation(peerHex);
    return {};
}

int LXMFManager::unreadCount(const std::string& peerHex) const {
    if (!_store) return 0;
    if (peerHex.empty()) return _store->totalUnreadCount();
    const ConversationSummary* s = _store->getSummary(peerHex);
    return s ? s->unreadCount : 0;
}

const ConversationSummary* LXMFManager::getConversationSummary(const std::string& peerHex) const {
    if (!_store) return nullptr;
    return _store->getSummary(peerHex);
}

void LXMFManager::markRead(const std::string& peerHex) {
    if (_store) { _store->markConversationRead(peerHex); }
}
