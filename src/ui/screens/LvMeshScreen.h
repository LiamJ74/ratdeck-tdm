#pragma once

// =============================================================================
// LvMeshScreen — LVGL screen showing received Meshtastic packets
// =============================================================================

#include "ui/UIManager.h"
#include "mesh/MeshtasticHandler.h"
#include "radio/RadioArbitrator.h"

class LvMeshScreen : public LvScreen {
public:
    void createUI(lv_obj_t* parent) override;
    void refreshUI() override;
    void onEnter() override;
    bool handleKey(const KeyEvent& event) override;

    void setMeshtasticHandler(MeshtasticHandler* handler) { _handler = handler; }
    void setArbitrator(RadioArbitrator* arb) { _arb = arb; }

    const char* title() const override { return "Mesh"; }

private:
    void rebuildList();

    MeshtasticHandler* _handler = nullptr;
    RadioArbitrator* _arb = nullptr;

    lv_obj_t* _lblStatus = nullptr;
    lv_obj_t* _list = nullptr;

    size_t _lastCount = 0;
};
