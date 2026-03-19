#pragma once

#include "ui/UIManager.h"
#include <functional>
#include <string>
#include <vector>

class AnnounceManager;

class LvNodePickerScreen : public LvScreen {
public:
    // Selected a discovered node: (hexHash, displayName)
    using PickCallback = std::function<void(const std::string& hash, const std::string& name)>;
    using ManualCallback = std::function<void()>;
    using CancelCallback = std::function<void()>;

    void createUI(lv_obj_t* parent) override;
    void onEnter() override;
    bool handleKey(const KeyEvent& event) override;
    const char* title() const override { return "Add Contact"; }

    void setAnnounceManager(AnnounceManager* am) { _am = am; }
    void setUIManager(class UIManager* ui) { _ui = ui; }
    void setPickCallback(PickCallback cb) { _onPick = cb; }
    void setManualCallback(ManualCallback cb) { _onManual = cb; }
    void setCancelCallback(CancelCallback cb) { _onCancel = cb; }

    // If true, only show hash (for "new message" flow)
    void setHashOnly(bool v) { _hashOnly = v; }
    bool isHashOnly() const { return _hashOnly; }

private:
    void rebuildList();
    void syncVisibleRows();

    AnnounceManager* _am = nullptr;
    class UIManager* _ui = nullptr;
    PickCallback _onPick;
    ManualCallback _onManual;
    CancelCallback _onCancel;
    bool _hashOnly = false;

    int _selectedIdx = 0;
    int _viewportStart = 0;

    // Entry list: indices into _am->nodes(), plus -1 sentinel for "Manual entry"
    std::vector<int> _entries;  // node indices; last entry is -1 = "Manual entry"

    lv_obj_t* _list = nullptr;
    lv_obj_t* _lblEmpty = nullptr;

    static constexpr int ROW_POOL_SIZE = 10;
    lv_obj_t* _poolRows[ROW_POOL_SIZE] = {};
    lv_obj_t* _poolNameLabels[ROW_POOL_SIZE] = {};
    lv_obj_t* _poolInfoLabels[ROW_POOL_SIZE] = {};
};
