#pragma once

#include "ui/UIManager.h"
#include <functional>

class LvAddContactScreen : public LvScreen {
public:
    // Callback: (hexHash, displayName)
    using DoneCallback = std::function<void(const std::string& hash, const std::string& name)>;
    using CancelCallback = std::function<void()>;

    void createUI(lv_obj_t* parent) override;
    void onEnter() override;
    bool handleKey(const KeyEvent& event) override;
    const char* title() const override { return "Add Contact"; }

    void setDoneCallback(DoneCallback cb) { _doneCb = cb; }
    void setCancelCallback(CancelCallback cb) { _cancelCb = cb; }

    // Pre-fill hash (for "new message to hash" flow)
    void setPrefilledHash(const std::string& hash) { _prefill = hash; }

    // Mode: true = hash-only (new message), false = hash+name (add contact)
    void setHashOnly(bool hashOnly) { _hashOnly = hashOnly; }

    static constexpr int HASH_LEN = 32;  // 32 hex chars = 16 bytes dest hash
    static constexpr int MAX_NAME_LEN = 16;

private:
    lv_obj_t* _hashArea = nullptr;
    lv_obj_t* _nameArea = nullptr;
    lv_obj_t* _lblTitle = nullptr;
    lv_obj_t* _lblHint = nullptr;
    lv_obj_t* _lblNamePrompt = nullptr;
    bool _editingName = false;
    bool _hashOnly = false;
    std::string _prefill;
    DoneCallback _doneCb;
    CancelCallback _cancelCb;
};
