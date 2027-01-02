#include "hidlink.h"
#include "gamepadmap.h"

#ifndef ZAB_CAPTURE
#define ZAB_CAPTURE 0
#endif

#include <USB.h>
#include <USBHIDConsumerControl.h>
#include <USBHIDKeyboard.h>
#include <USBMSC.h>
#include <USBHIDMouse.h>
#include <Arduino.h>
#include <soc/rtc_cntl_reg.h>
#include <soc/usb_serial_jtag_reg.h>
#include <string.h>
#include <tusb.h>

#include "usbport.h"

namespace {

// Cree a la premiere utilisation : l'interface doit exister avant USB.begin()
USBHIDKeyboard& keyboard() {
    static USBHIDKeyboard device;
    return device;
}

int leds = -1;

// La prise USB passe du port serie au clavier par ces deux registres : leur etat de chaque cote est garde
// pour aller de l'un a l'autre sans redemarrer
struct Port {
    uint32_t rtc, pads;
    static Port read() { return {REG_READ(RTC_CNTL_USB_CONF_REG), REG_READ(USB_SERIAL_JTAG_CONF0_REG)}; }
    void apply() const {
        REG_WRITE(RTC_CNTL_USB_CONF_REG, rtc);
        REG_WRITE(USB_SERIAL_JTAG_CONF0_REG, pads);
    }
} serialPort, keyboardPort;
bool started = false, parked = false;

void onLights(void*, esp_event_base_t, int32_t, void* data) {
    const auto* event = static_cast<arduino_usb_hid_keyboard_event_data_t*>(data);
    leds = (event->numlock ? 1 : 0) | (event->capslock ? 2 : 0);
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

USBMSC& disk() {
    static USBMSC device;
    return device;
}

#if ZAB_CAPTURE
// Capture d'ecran : l'USB natif porte aussi la liaison serie du pilotage (tools/capture_apps.py) ; y
// toucher (begin() bascule des registres entre port serie et clavier) la couperait. On simule juste un
// appareil deja branche, pour que l'appli affiche son etat "connecte" sans jamais reconfigurer l'USB
void gamepad(const uint8_t*) {}
void media(uint16_t) {}
void mouse(uint8_t, int8_t, int8_t, int8_t, int8_t) {}
void begin() {}
void park() {}
void leave(bool) {}
int lights() { return -1; }
bool connected() { return true; }
void send(uint8_t, const uint8_t[6]) {}

#else

void gamepad(const uint8_t* report) {
    if (connected()) pad().send(report);
}

void media(uint16_t usage) {
    if (!connected()) return;
    consumer().press(usage);
    delay(20);
    consumer().release();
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
    if (parked) {  // deja demarre : on le rebranche
        keyboardPort.apply();
        delay(100);
        tud_connect();
        parked = false;
        delay(1500);  // le temps que le PC le reconnaisse
        return;
    }
    if (started) return;
    serialPort = Port::read();
    // Toutes les interfaces d'un coup : aucune ne s'ajoute apres le demarrage
    keyboard().onEvent(ARDUINO_USB_HID_KEYBOARD_LED_EVENT, onLights);
    keyboard().begin();
    pointer().begin();
    consumer().begin();
    pad().begin();
    disk();
    USB.begin();
    started = true;
}

void park() {
    if (!started || parked) return;
    // Rien ne reste enfonce cote PC
    const uint8_t none[6] = {}, rest[GAMEPAD_REPORT_SIZE] = {0, 0, 0, 0, 0, 0, 0, 8, 0, 0};
    send(0, none);
    mouse(0, 0, 0, 0, 0);
    gamepad(rest);
    if (connected()) consumer().release();
    delay(50);
    disk().mediaPresent(false);
    tud_disconnect();
    delay(100);
    keyboardPort = Port::read();
    serialPort.apply();
    parked = true;
    leds = -1;
}

void leave(bool ble) {
    if (ble) restartFromUsb();
    park();
}

int lights() { return leds; }

bool connected() { return !parked && tud_mounted() && !tud_suspended(); }

void send(uint8_t modifiers, const uint8_t keys[6]) {
    if (!connected()) return;
    KeyReport report = {};
    report.modifiers = modifiers;
    memcpy(report.keys, keys, 6);
    keyboard().sendReport(&report);
}

#endif

}  // namespace UsbLink
