#pragma once

#include "ui/UIManager.h"
#include <functional>
#include <string>
#include <vector>

class AnnounceManager;

class LvContactsScreen : public LvScreen {
public:
    using NodeSelectedCallback = std::function<void(const std::string& peerHex)>;
    using AddContactCallback = std::function<void()>;

    void createUI(lv_obj_t* parent) override;
    void refreshUI() override;
    void onEnter() override;
    bool handleKey(const KeyEvent& event) override;

    void setAnnounceManager(AnnounceManager* am) { _am = am; }
    void setNodeSelectedCallback(NodeSelectedCallback cb) { _onSelect = cb; }
    void setAddContactCallback(AddContactCallback cb) { _onAddContact = cb; }
    void setUIManager(class UIManager* ui) { _ui = ui; }
    bool handleLongPress() override;

    const char* title() const override { return "Contacts"; }

private:
    void rebuildList();
    void syncVisibleRows();
    void updateSelection(int oldIdx, int newIdx);

    enum LPState { LP_NONE, LP_MENU, LP_CONFIRM_DELETE, LP_RENAME };

    AnnounceManager* _am = nullptr;
    class UIManager* _ui = nullptr;
    NodeSelectedCallback _onSelect;
    AddContactCallback _onAddContact;
    LPState _lpState = LP_NONE;
    int _menuIdx = 0;
    int _lastContactCount = -1;
    int _selectedIdx = 0;
    int _viewportStart = 0;
    std::vector<int> _contactIndices; // Maps row -> node index in _am->nodes()

    lv_obj_t* _list = nullptr;
    lv_obj_t* _lblEmpty = nullptr;
    std::vector<lv_obj_t*> _rows;

    // Object pool
    static constexpr int ROW_POOL_SIZE = 10;
    lv_obj_t* _poolRows[ROW_POOL_SIZE] = {};
    lv_obj_t* _poolNameLabels[ROW_POOL_SIZE] = {};
};
