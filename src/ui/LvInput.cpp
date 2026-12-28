#include "LvInput.h"
#include "hal/Keyboard.h"
#include "hal/Trackball.h"
#include "hal/TouchInput.h"
#include "Theme.h"
#include <Arduino.h>

namespace LvInput {

static Keyboard* s_kb = nullptr;
static Trackball* s_tb = nullptr;
static TouchInput* s_touch = nullptr;
static lv_group_t* s_group = nullptr;

// Keypad indev state
static uint32_t s_lastKey = 0;
static lv_indev_state_t s_keyState = LV_INDEV_STATE_RELEASED;
static bool s_keyReady = false;

// Touch state, latched in touch_read_cb from the GT911.
static lv_coord_t s_touchX = 0;
static lv_coord_t s_touchY = 0;
static lv_indev_state_t s_touchState = LV_INDEV_STATE_RELEASED;
static bool s_touchDebug = false;

// The GT911 reports in the panel's native portrait frame (240x320) while the
// display runs at rotation 1 (landscape 320x240). Map one to the other.
static void mapTouch(int16_t rawX, int16_t rawY, lv_coord_t* outX, lv_coord_t* outY) {
    long x = (long)rawY;
    long y = (long)(TOUCH_RAW_MAX_Y - rawX);

    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x > Theme::SCREEN_W - 1) x = Theme::SCREEN_W - 1;
    if (y > Theme::SCREEN_H - 1) y = Theme::SCREEN_H - 1;

    *outX = (lv_coord_t)x;
    *outY = (lv_coord_t)y;
}

static void touch_read_cb(lv_indev_drv_t* drv, lv_indev_data_t* data) {
    if (s_touch && s_touch->isTouched()) {
        mapTouch(s_touch->x(), s_touch->y(), &s_touchX, &s_touchY);
        s_touchState = LV_INDEV_STATE_PRESSED;
        if (s_touchDebug) {
            Serial.printf("[TOUCH] raw=(%d,%d) -> lv=(%d,%d)\n",
                          s_touch->x(), s_touch->y(), s_touchX, s_touchY);
        }
    } else {
        s_touchState = LV_INDEV_STATE_RELEASED;
    }
    data->point.x = s_touchX;
    data->point.y = s_touchY;
    data->state = s_touchState;
}

static void keypad_read_cb(lv_indev_drv_t* drv, lv_indev_data_t* data) {
    if (s_keyReady) {
        data->key = s_lastKey;
        data->state = s_keyState;
        s_keyReady = false;
    } else {
        data->state = LV_INDEV_STATE_RELEASED;
    }
}

void init(Keyboard* kb, Trackball* tb, TouchInput* touch) {
    s_kb = kb;
    s_tb = tb;
    s_touch = touch;

    // Create input group
    s_group = lv_group_create();
    lv_group_set_default(s_group);

    // Register keypad indev
    static lv_indev_drv_t keyDrv;
    lv_indev_drv_init(&keyDrv);
    keyDrv.type = LV_INDEV_TYPE_KEYPAD;
    keyDrv.read_cb = keypad_read_cb;
    lv_indev_t* keyIndev = lv_indev_drv_register(&keyDrv);
    lv_indev_set_group(keyIndev, s_group);

    // Register touch indev
    static lv_indev_drv_t touchDrv;
    lv_indev_drv_init(&touchDrv);
    touchDrv.type = LV_INDEV_TYPE_POINTER;
    touchDrv.read_cb = touch_read_cb;
    lv_indev_drv_register(&touchDrv);

    Serial.println("[LVGL] Input drivers registered (keypad + touch)");
}

void feedKey(const KeyEvent& evt) {
    uint32_t key = 0;

    if (evt.enter) key = LV_KEY_ENTER;
    else if (evt.up) key = LV_KEY_UP;
    else if (evt.down) key = LV_KEY_DOWN;
    else if (evt.left) key = LV_KEY_LEFT;
    else if (evt.right) key = LV_KEY_RIGHT;
    else if (evt.del) key = LV_KEY_BACKSPACE;
    else if (evt.tab) key = LV_KEY_NEXT;
    else if (evt.character == 0x1B) key = LV_KEY_ESC;
    else return;  // Don't feed printable chars — screens handle them via handleKey()

    s_lastKey = key;
    s_keyState = LV_INDEV_STATE_PRESSED;
    s_keyReady = true;
}

void setTouchDebug(bool on) { s_touchDebug = on; }

lv_group_t* group() {
    return s_group;
}

}  // namespace LvInput
