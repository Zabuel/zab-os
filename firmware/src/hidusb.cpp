#include "hidlink.h"
#include "gamepadmap.h"

#include <USB.h>
#include <USBHIDConsumerControl.h>
#include <USBHIDKeyboard.h>
#include <USBHIDMouse.h>
#include <Arduino.h>
#include <string.h>
#include <tusb.h>

namespace {

// Cree a la premiere utilisation : l'interface doit exister avant USB.begin()
USBHIDKeyboard& keyboard() {
    static USBHIDKeyboard device;
    return device;
}

USBHIDMouse& pointer() {
    static USBHIDMouse device;
    return device;
}

USBHIDConsumerControl& consumer() {
    static USBHIDConsumerControl device;
    return device;
}

const uint8_t PAD_MAP[] = {GAMEPAD_MAP};

// La manette d'Arduino s'arrete a 32 boutons : la notre en declare 52
class Pad : public USBHIDDevice {
public:
    Pad() { hid.addDevice(this, sizeof(PAD_MAP)); }
    void begin() { hid.begin(); }
    void send(const uint8_t* report) { hid.SendReport(GAMEPAD_REPORT_ID, report, GAMEPAD_REPORT_SIZE); }
    uint16_t _onGetDescriptor(uint8_t* buffer) override {
        memcpy(buffer, PAD_MAP, sizeof(PAD_MAP));
        return sizeof(PAD_MAP);
    }

private:
    USBHID hid;
};

Pad& pad() {
    static Pad device;
    return device;
}

}  // namespace

namespace UsbLink {

void beginGamepad() {
    pad().begin();
    USB.begin();
}

void gamepad(const uint8_t* report) {
    if (connected()) pad().send(report);
}

void beginShortcuts() {
    keyboard().begin();
    consumer().begin();
    USB.begin();
}

void media(uint16_t usage) {
    if (!connected()) return;
    consumer().press(usage);
    delay(20);
    consumer().release();
}

void beginMouse() {
    pointer().begin();
    USB.begin();
}

void mouse(uint8_t buttons, int8_t x, int8_t y, int8_t wheel, int8_t pan) {
    static uint8_t held = 0;
    if (!connected()) return;
    if (buttons & ~held) pointer().press(buttons & ~held);
    if (held & ~buttons) pointer().release(held & ~buttons);
    held = buttons;
    if (x || y || wheel || pan) pointer().move(x, y, wheel, pan);
}

void begin() {
    keyboard().begin();
    USB.begin();
}

bool connected() { return tud_mounted() && !tud_suspended(); }

void send(uint8_t modifiers, const uint8_t keys[6]) {
    if (!connected()) return;
    KeyReport report = {};
    report.modifiers = modifiers;
    memcpy(report.keys, keys, 6);
    keyboard().sendReport(&report);
}

}  // namespace UsbLink
