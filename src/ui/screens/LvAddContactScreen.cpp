#include "LvAddContactScreen.h"
#include "ui/Theme.h"
#include "ui/LvTheme.h"

void LvAddContactScreen::createUI(lv_obj_t* parent) {
    _screen = parent;
    lv_obj_clear_flag(parent, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(parent, lv_color_hex(Theme::BG), 0);

    // Title
    _lblTitle = lv_label_create(parent);
    lv_obj_set_style_text_font(_lblTitle, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(_lblTitle, lv_color_hex(Theme::PRIMARY), 0);
    lv_label_set_text(_lblTitle, "ADD CONTACT");
    lv_obj_align(_lblTitle, LV_ALIGN_TOP_MID, 0, 15);

    // Hash prompt
    lv_obj_t* hashPrompt = lv_label_create(parent);
    lv_obj_set_style_text_font(hashPrompt, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(hashPrompt, lv_color_hex(Theme::SECONDARY), 0);
    lv_label_set_text(hashPrompt, "Destination hash (32 hex chars):");
    lv_obj_align(hashPrompt, LV_ALIGN_TOP_LEFT, 10, 42);

    // Hash textarea
    _hashArea = lv_textarea_create(parent);
    lv_obj_set_size(_hashArea, 300, 36);
    lv_obj_align(_hashArea, LV_ALIGN_TOP_MID, 0, 60);
    lv_textarea_set_max_length(_hashArea, HASH_LEN);
    lv_textarea_set_one_line(_hashArea, true);
    lv_textarea_set_placeholder_text(_hashArea, "d7d18b6f3bfe5cff863c9f73a9eef8d3");
    lv_obj_add_style(_hashArea, LvTheme::styleTextarea(), 0);
    lv_obj_set_style_text_font(_hashArea, &lv_font_montserrat_12, 0);

    // Name prompt
    _lblNamePrompt = lv_label_create(parent);
    lv_obj_set_style_text_font(_lblNamePrompt, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(_lblNamePrompt, lv_color_hex(Theme::SECONDARY), 0);
    lv_label_set_text(_lblNamePrompt, "Display name (optional):");
    lv_obj_align(_lblNamePrompt, LV_ALIGN_TOP_LEFT, 10, 105);

    // Name textarea
    _nameArea = lv_textarea_create(parent);
    lv_obj_set_size(_nameArea, 220, 36);
    lv_obj_align(_nameArea, LV_ALIGN_TOP_MID, 0, 123);
    lv_textarea_set_max_length(_nameArea, MAX_NAME_LEN);
    lv_textarea_set_one_line(_nameArea, true);
    lv_textarea_set_placeholder_text(_nameArea, "Optional");
    lv_obj_add_style(_nameArea, LvTheme::styleTextarea(), 0);
    lv_obj_set_style_text_font(_nameArea, &lv_font_montserrat_14, 0);

    // Hint
    _lblHint = lv_label_create(parent);
    lv_obj_set_style_text_font(_lblHint, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(_lblHint, lv_color_hex(Theme::ACCENT), 0);
    lv_label_set_text(_lblHint, "[Tab] Switch  [Enter] OK  [Bksp empty] Back");
    lv_obj_align(_lblHint, LV_ALIGN_TOP_MID, 0, 170);
}

void LvAddContactScreen::onEnter() {
    _editingName = false;
    if (_hashArea) {
        lv_textarea_set_text(_hashArea, _prefill.c_str());
        lv_obj_set_style_border_color(_hashArea, lv_color_hex(Theme::PRIMARY), LV_PART_MAIN);
    }
    if (_nameArea) {
        lv_textarea_set_text(_nameArea, "");
        lv_obj_set_style_border_color(_nameArea, lv_color_hex(Theme::BORDER), LV_PART_MAIN);
    }

    if (_hashOnly) {
        lv_label_set_text(_lblTitle, "NEW MESSAGE");
        if (_lblNamePrompt) lv_obj_add_flag(_lblNamePrompt, LV_OBJ_FLAG_HIDDEN);
        if (_nameArea) lv_obj_add_flag(_nameArea, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(_lblHint, "[Enter] OK  [Bksp empty] Back");
    } else {
        lv_label_set_text(_lblTitle, "ADD CONTACT");
        if (_lblNamePrompt) lv_obj_clear_flag(_lblNamePrompt, LV_OBJ_FLAG_HIDDEN);
        if (_nameArea) lv_obj_clear_flag(_nameArea, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(_lblHint, "[Tab] Switch  [Enter] OK  [Bksp empty] Back");
    }

    _prefill.clear();
}

bool LvAddContactScreen::handleKey(const KeyEvent& event) {
    lv_obj_t* active = _editingName ? _nameArea : _hashArea;
    if (!active) return false;

    // Tab: switch between hash and name fields
    if (event.tab && !_hashOnly) {
        _editingName = !_editingName;
        lv_obj_set_style_border_color(_hashArea,
            lv_color_hex(_editingName ? Theme::BORDER : Theme::PRIMARY), LV_PART_MAIN);
        lv_obj_set_style_border_color(_nameArea,
            lv_color_hex(_editingName ? Theme::PRIMARY : Theme::BORDER), LV_PART_MAIN);
        return true;
    }

    // Enter: validate and submit
    if (event.enter || event.character == '\n' || event.character == '\r') {
        const char* hashText = lv_textarea_get_text(_hashArea);
        std::string hash = hashText ? hashText : "";

        // Strip whitespace
        hash.erase(std::remove_if(hash.begin(), hash.end(), ::isspace), hash.end());

        // Validate: must be 32 hex chars
        if (hash.length() != HASH_LEN) {
            lv_obj_set_style_text_color(_lblHint, lv_color_hex(Theme::ERROR_CLR), 0);
            lv_label_set_text(_lblHint, "Need 32 hex chars!");
            return true;
        }
        for (char c : hash) {
            if (!isxdigit(c)) {
                lv_obj_set_style_text_color(_lblHint, lv_color_hex(Theme::ERROR_CLR), 0);
                lv_label_set_text(_lblHint, "Invalid hex chars!");
                return true;
            }
        }

        // Normalize to lowercase
        for (char& c : hash) c = tolower(c);

        std::string name;
        if (!_hashOnly && _nameArea) {
            const char* nameText = lv_textarea_get_text(_nameArea);
            name = nameText ? nameText : "";
        }

        if (_doneCb) _doneCb(hash, name);
        return true;
    }

    // Backspace: delete char, or cancel if field is empty
    if (event.del || event.character == 8) {
        const char* text = lv_textarea_get_text(active);
        if (!text || strlen(text) == 0) {
            // Empty field + backspace = go back
            // If editing name, go back to hash field first
            if (_editingName) {
                _editingName = false;
                lv_obj_set_style_border_color(_hashArea, lv_color_hex(Theme::PRIMARY), LV_PART_MAIN);
                lv_obj_set_style_border_color(_nameArea, lv_color_hex(Theme::BORDER), LV_PART_MAIN);
            } else {
                // Hash field empty + backspace = cancel
                if (_cancelCb) _cancelCb();
            }
        } else {
            lv_textarea_del_char(active);
        }
        // Reset hint color
        lv_obj_set_style_text_color(_lblHint, lv_color_hex(Theme::ACCENT), 0);
        return true;
    }

    // Character input — hash field only accepts hex chars
    if (event.character >= 0x20 && event.character <= 0x7E) {
        if (!_editingName) {
            char c = event.character;
            if (isxdigit(c)) {
                char buf[2] = {(char)tolower(c), 0};
                lv_textarea_add_text(active, buf);
            }
        } else {
            char buf[2] = {event.character, 0};
            lv_textarea_add_text(active, buf);
        }
        lv_obj_set_style_text_color(_lblHint, lv_color_hex(Theme::ACCENT), 0);
        return true;
    }

    return true;
}
