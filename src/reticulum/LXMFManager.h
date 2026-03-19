#pragma once

#include "LXMFMessage.h"
#include "ReticulumManager.h"
#include "storage/MessageStore.h"
#include <Destination.h>
#include <Packet.h>
#include <Link.h>
#include <Resource.h>
#include <Identity.h>
#include <functional>
#include <deque>
#include <set>

// Propagation sync interval (how often to poll the propagation node)
#define LXMF_PROP_SYNC_INTERVAL_MS  60000   // 1 minute
#define LXMF_PROP_LINK_TIMEOUT_MS   30000   // 30s to establish link
#define LXMF_DIRECT_MAX_RETRIES     15      // Try direct this many times before falling back to propagation

class LXMFManager {
public:
    using MessageCallback = std::function<void(const LXMFMessage&)>;
    using StatusCallback = std::function<void(const std::string& peerHex, double timestamp, LXMFStatus status)>;
    void setStatusCallback(StatusCallback cb) { _statusCb = cb; }

    bool begin(ReticulumManager* rns, MessageStore* store);
    void loop();

    bool sendMessage(const RNS::Bytes& destHash, const std::string& content, const std::string& title = "");
    void setMessageCallback(MessageCallback cb) { _onMessage = cb; }
    int queuedCount() const { return _outQueue.size(); }
    const std::vector<std::string>& conversations() const;
    std::vector<LXMFMessage> getMessages(const std::string& peerHex) const;
    int unreadCount(const std::string& peerHex = "") const;
    void markRead(const std::string& peerHex);
    const ConversationSummary* getConversationSummary(const std::string& peerHex) const;

    // Propagation node support
    void setPropagationNode(const RNS::Bytes& hash) { _propNodeHash = hash; }
    const RNS::Bytes& propagationNode() const { return _propNodeHash; }
    bool hasPropagationNode() const { return _propNodeHash.size() >= 16; }
    void requestPropSync();  // Manually trigger a propagation sync

private:
    bool sendDirect(LXMFMessage& msg);
    bool sendViaPropagation(LXMFMessage& msg);
    void processIncoming(const uint8_t* data, size_t len, const RNS::Bytes& destHash);
    static void onPacketReceived(const RNS::Bytes& data, const RNS::Packet& packet);
    static void onLinkEstablished(RNS::Link& link);
    static void onResourceConcluded(const RNS::Resource& resource);
    static void onPropLinkEstablished(RNS::Link& link);
    static void onPropLinkClosed(RNS::Link& link);

    // Propagation sync
    void propSyncLoop();
    void propSendPending();

    ReticulumManager* _rns = nullptr;
    MessageStore* _store = nullptr;
    MessageCallback _onMessage;
    StatusCallback _statusCb;
    std::deque<LXMFMessage> _outQueue;

    // Outbound direct link for sending LXMF messages
    RNS::Link _outLink{RNS::Type::NONE};
    RNS::Bytes _outLinkDestHash;
    bool _outLinkPending = false;
    unsigned long _outLinkStarted = 0;
    static void onOutLinkEstablished(RNS::Link& link);
    static void onOutLinkClosed(RNS::Link& link);

    // Propagation node
    RNS::Bytes _propNodeHash;
    RNS::Link _propLink{RNS::Type::NONE};
    unsigned long _lastPropSync = 0;
    bool _propSyncRequested = false;
    bool _propLinkPending = false;
    std::deque<LXMFMessage> _propOutQueue;  // Messages waiting for prop link

    // Deduplication: recently seen message IDs
    std::set<std::string> _seenMessageIds;
    static constexpr int MAX_SEEN_IDS = 100;

    static LXMFManager* _instance;
};
