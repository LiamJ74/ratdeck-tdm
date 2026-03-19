// =============================================================================
// LvMeshScreen — Meshtastic packet monitor
// =============================================================================

#include "LvMeshScreen.h"
#include "ui/Theme.h"
#include <cstdio>

void LvMeshScreen::createUI(lv_obj_t* parent) {
    _screen = parent;

    // Status line at top
    _lblStatus = lv_label_create(parent);
    lv_obj_set_width(_lblStatus, Theme::SCREEN_W - 8);
    lv_obj_align(_lblStatus, LV_ALIGN_TOP_LEFT, 4, 2);
    lv_obj_set_style_text_font(_lblStatus, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(_lblStatus, lv_color_hex(Theme::MUTED), 0);
    lv_label_set_text(_lblStatus, "Meshtastic Monitor");

    // Scrollable list of received packets
    _list = lv_obj_create(parent);
    lv_obj_set_size(_list, Theme::SCREEN_W, Theme::CONTENT_H - 20);
    lv_obj_align(_list, LV_ALIGN_TOP_LEFT, 0, 18);
    lv_obj_set_style_bg_opa(_list, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(_list, 0, 0);
    lv_obj_set_style_pad_all(_list, 2, 0);
    lv_obj_set_style_pad_row(_list, 2, 0);
    lv_obj_set_layout(_list, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(_list, LV_FLEX_FLOW_COLUMN);

    _lastCount = 0;
}

void LvMeshScreen::onEnter() {
    rebuildList();
}

void LvMeshScreen::refreshUI() {
    if (!_handler) return;

    // Update status line
    char status[80];
    if (_arb) {
        const char* modeStr = "???";
        switch (_arb->getMode()) {
            case RADIO_MODE_RETICULUM:  modeStr = "Ret Only"; break;
            case RADIO_MODE_MESHTASTIC: modeStr = "Mesh Only"; break;
            case RADIO_MODE_TDM:        modeStr = "TDM"; break;
        }
        snprintf(status, sizeof(status), "Mode: %s | Pkts: %u | Switches: %u",
                 modeStr, _handler->totalPacketsRx(), _arb->switchCount());
    } else {
        snprintf(status, sizeof(status), "Packets: %u", _handler->totalPacketsRx());
    }
    lv_label_set_text(_lblStatus, status);

    // Rebuild list if new messages arrived
    if (_handler->messageCount() != _lastCount) {
        rebuildList();
    }
}

void LvMeshScreen::rebuildList() {
    if (!_handler || !_list) return;

    // Clear existing children
    lv_obj_clean(_list);
    _lastCount = _handler->messageCount();

    if (_lastCount == 0) {
        lv_obj_t* lbl = lv_label_create(_list);
        lv_obj_set_style_text_font(lbl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(lbl, lv_color_hex(Theme::MUTED), 0);
        lv_label_set_text(lbl, "No Meshtastic packets received yet.\nEnable TDM mode in Settings.");
        return;
    }

    // Show most recent messages first (reverse order)
    const auto& msgs = _handler->messages();
    size_t start = (msgs.size() > 20) ? msgs.size() - 20 : 0;

    for (size_t i = msgs.size(); i > start; i--) {
        const MeshMessage& msg = msgs[i - 1];

        lv_obj_t* row = lv_obj_create(_list);
        lv_obj_set_size(row, Theme::SCREEN_W - 8, LV_SIZE_CONTENT);
        lv_obj_set_style_bg_color(row, lv_color_hex(Theme::SELECTION_BG), 0);
        lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(row, 4, 0);
        lv_obj_set_style_pad_all(row, 4, 0);
        lv_obj_set_style_border_width(row, 0, 0);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_layout(row, LV_LAYOUT_FLEX);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_pad_row(row, 1, 0);

        // Line 1: sender + signal info
        char line1[64];
        unsigned long ageSec = (millis() - msg.receivedAt) / 1000;
        snprintf(line1, sizeof(line1), "!%08X  RSSI:%d SNR:%.1f  %lus ago",
                 msg.sender, msg.rssi, msg.snr, ageSec);

        lv_obj_t* lbl1 = lv_label_create(row);
        lv_obj_set_style_text_font(lbl1, &lv_font_montserrat_10, 0);
        lv_obj_set_style_text_color(lbl1, lv_color_hex(Theme::ACCENT), 0);
        lv_label_set_text(lbl1, line1);
        lv_label_set_long_mode(lbl1, LV_LABEL_LONG_CLIP);
        lv_obj_set_width(lbl1, Theme::SCREEN_W - 16);

        // Line 2: payload info
        char line2[48];
        snprintf(line2, sizeof(line2), "Port:%d  Payload:%d bytes  ID:0x%04X",
                 msg.portNum, msg.rawLen, (uint16_t)(msg.packetId & 0xFFFF));

        lv_obj_t* lbl2 = lv_label_create(row);
        lv_obj_set_style_text_font(lbl2, &lv_font_montserrat_10, 0);
        lv_obj_set_style_text_color(lbl2, lv_color_hex(Theme::MUTED), 0);
        lv_label_set_text(lbl2, line2);
        lv_label_set_long_mode(lbl2, LV_LABEL_LONG_CLIP);
        lv_obj_set_width(lbl2, Theme::SCREEN_W - 16);
    }
}

bool LvMeshScreen::handleKey(const KeyEvent& event) {
    if (event.character == 'c' && event.ctrl) {
        // Ctrl+C: clear messages
        if (_handler) {
            _handler->clearMessages();
            rebuildList();
        }
        return true;
    }
    return false;
}
