#include "LvNodePickerScreen.h"
#include "ui/Theme.h"
#include "ui/UIManager.h"
#include "reticulum/AnnounceManager.h"
#include <Arduino.h>
#include <algorithm>

void LvNodePickerScreen::createUI(lv_obj_t* parent) {
    _screen = parent;
    lv_obj_set_style_bg_color(parent, lv_color_hex(Theme::BG), 0);
    lv_obj_set_style_pad_all(parent, 0, 0);

    // Title
    lv_obj_t* title = lv_label_create(parent);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(Theme::PRIMARY), 0);
    lv_label_set_text(title, "Select node or type hash");
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 4);

    _lblEmpty = lv_label_create(parent);
    lv_obj_set_style_text_font(_lblEmpty, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(_lblEmpty, lv_color_hex(Theme::MUTED), 0);
    lv_label_set_text(_lblEmpty, "No nodes discovered\n[Bksp] Back");
    lv_obj_center(_lblEmpty);

    _list = lv_obj_create(parent);
    lv_obj_set_size(_list, lv_pct(100), 180);
    lv_obj_align(_list, LV_ALIGN_TOP_LEFT, 0, 22);
    lv_obj_set_style_bg_color(_list, lv_color_hex(Theme::BG), 0);
    lv_obj_set_style_bg_opa(_list, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(_list, 0, 0);
    lv_obj_set_style_pad_all(_list, 0, 0);
    lv_obj_set_style_pad_row(_list, 0, 0);
    lv_obj_set_style_radius(_list, 0, 0);
    lv_obj_set_layout(_list, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(_list, LV_FLEX_FLOW_COLUMN);

    const lv_font_t* font = &lv_font_montserrat_14;
    const lv_font_t* smallFont = &lv_font_montserrat_10;

    for (int i = 0; i < ROW_POOL_SIZE; i++) {
        lv_obj_t* row = lv_obj_create(_list);
        lv_obj_set_size(row, Theme::CONTENT_W, 26);
        lv_obj_set_style_bg_color(row, lv_color_hex(Theme::BG), 0);
        lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
        lv_obj_set_style_border_color(row, lv_color_hex(Theme::BORDER), 0);
        lv_obj_set_style_border_width(row, 1, 0);
        lv_obj_set_style_border_side(row, LV_BORDER_SIDE_BOTTOM, 0);
        lv_obj_set_style_pad_all(row, 0, 0);
        lv_obj_set_style_radius(row, 0, 0);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(row, LV_OBJ_FLAG_HIDDEN);

        lv_obj_t* nameLbl = lv_label_create(row);
        lv_obj_set_style_text_font(nameLbl, font, 0);
        lv_obj_set_style_text_color(nameLbl, lv_color_hex(Theme::PRIMARY), 0);
        lv_label_set_text(nameLbl, "");
        lv_obj_align(nameLbl, LV_ALIGN_LEFT_MID, 8, 0);

        lv_obj_t* infoLbl = lv_label_create(row);
        lv_obj_set_style_text_font(infoLbl, smallFont, 0);
        lv_obj_set_style_text_color(infoLbl, lv_color_hex(Theme::SECONDARY), 0);
        lv_label_set_text(infoLbl, "");
        lv_obj_align(infoLbl, LV_ALIGN_RIGHT_MID, -4, 0);

        _poolRows[i] = row;
        _poolNameLabels[i] = nameLbl;
        _poolInfoLabels[i] = infoLbl;
    }

    rebuildList();
}

void LvNodePickerScreen::onEnter() {
    _selectedIdx = 0;
    _viewportStart = 0;
    rebuildList();
}

void LvNodePickerScreen::rebuildList() {
    if (!_am || !_list) return;
    _entries.clear();

    const auto& nodes = _am->nodes();
    for (int i = 0; i < (int)nodes.size(); i++) {
        // Only show nodes with a valid announced identity (real contacts)
        if (!nodes[i].identityHex.empty()) {
            _entries.push_back(i);
        }
    }

    // Sort: saved contacts first, then by last seen
    std::sort(_entries.begin(), _entries.end(), [&nodes](int a, int b) {
        if (nodes[a].saved != nodes[b].saved) return nodes[a].saved > nodes[b].saved;
        return nodes[a].lastSeen > nodes[b].lastSeen;
    });

    // Add "Type hash manually" sentinel at the end
    _entries.push_back(-1);

    int count = (int)_entries.size();
    if (_selectedIdx >= count) _selectedIdx = count - 1;
    if (_selectedIdx < 0) _selectedIdx = 0;

    bool hasNodes = count > 1; // more than just the manual entry
    if (!hasNodes) {
        // Only the "manual entry" option
        lv_obj_add_flag(_lblEmpty, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(_list, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(_lblEmpty, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(_list, LV_OBJ_FLAG_HIDDEN);
    }

    syncVisibleRows();
}

void LvNodePickerScreen::syncVisibleRows() {
    if (!_list) return;
    int count = (int)_entries.size();
    const auto& nodes = _am ? _am->nodes() : std::vector<DiscoveredNode>();

    // Compute viewport
    int halfPool = ROW_POOL_SIZE / 2;
    _viewportStart = _selectedIdx - halfPool;
    if (_viewportStart < 0) _viewportStart = 0;
    if (_viewportStart + ROW_POOL_SIZE > count) {
        _viewportStart = count - ROW_POOL_SIZE;
        if (_viewportStart < 0) _viewportStart = 0;
    }

    for (int i = 0; i < ROW_POOL_SIZE; i++) {
        int idx = _viewportStart + i;
        if (idx >= count) {
            lv_obj_add_flag(_poolRows[i], LV_OBJ_FLAG_HIDDEN);
            continue;
        }

        lv_obj_clear_flag(_poolRows[i], LV_OBJ_FLAG_HIDDEN);
        bool isSelected = (idx == _selectedIdx);
        lv_obj_set_style_bg_color(_poolRows[i], lv_color_hex(
            isSelected ? Theme::SELECTION_BG : Theme::BG), 0);

        int nodeIdx = _entries[idx];
        if (nodeIdx == -1) {
            // "Type hash manually" option
            lv_obj_set_style_text_color(_poolNameLabels[i], lv_color_hex(Theme::ACCENT), 0);
            lv_label_set_text(_poolNameLabels[i], "> Type hash manually...");
            lv_label_set_text(_poolInfoLabels[i], "");
        } else if (nodeIdx >= 0 && nodeIdx < (int)nodes.size()) {
            const auto& node = nodes[nodeIdx];
            // Display name or truncated hash
            std::string display;
            if (!node.name.empty()) {
                display = node.name.substr(0, 18);
            } else {
                display = node.hash.toHex().substr(0, 16) + "...";
            }
            lv_obj_set_style_text_color(_poolNameLabels[i],
                lv_color_hex(node.saved ? Theme::ACCENT : Theme::PRIMARY), 0);
            lv_label_set_text(_poolNameLabels[i], display.c_str());

            // Info: saved badge or age
            if (node.saved) {
                lv_label_set_text(_poolInfoLabels[i], "friend");
            } else {
                unsigned long ageSec = (millis() - node.lastSeen) / 1000;
                char buf[16];
                if (ageSec < 60) snprintf(buf, sizeof(buf), "%lus ago", ageSec);
                else snprintf(buf, sizeof(buf), "%lum ago", ageSec / 60);
                lv_label_set_text(_poolInfoLabels[i], buf);
            }
        }
    }
}

bool LvNodePickerScreen::handleKey(const KeyEvent& event) {
    int count = (int)_entries.size();
    if (count == 0) return false;

    if (event.up) {
        if (_selectedIdx > 0) {
            _selectedIdx--;
            syncVisibleRows();
        }
        return true;
    }
    if (event.down) {
        if (_selectedIdx < count - 1) {
            _selectedIdx++;
            syncVisibleRows();
        }
        return true;
    }
    if (event.enter || event.character == '\n' || event.character == '\r') {
        int nodeIdx = _entries[_selectedIdx];
        if (nodeIdx == -1) {
            // Manual entry
            if (_onManual) _onManual();
        } else if (_am && nodeIdx >= 0 && nodeIdx < (int)_am->nodes().size()) {
            const auto& node = _am->nodes()[nodeIdx];
            if (_onPick) _onPick(node.hash.toHex(), node.name);
        }
        return true;
    }
    // Backspace = go back
    if (event.del || event.character == 8) {
        if (_onCancel) _onCancel();
        return true;
    }
    return false;
}
