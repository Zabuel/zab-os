#include "hidlink.h"
#include "i18n.h"
#include "gamepadmap.h"

#ifndef ZAB_CAPTURE
#define ZAB_CAPTURE 0
#endif

#if !ZAB_USB_ONLY && !ZAB_CAPTURE
#include <BLE2902.h>
#include <BLEDevice.h>
#include <BLEHIDDevice.h>
#include <BLESecurity.h>
#include <nvs.h>
#endif
#include <esp_bt.h>
#include <Arduino.h>
#include <string.h>

namespace {

bool released = false;

#if !ZAB_USB_ONLY && !ZAB_CAPTURE
// Un seul appareil pour les deux applis : la pile ne garde qu'une cle par PC,
// deux appareils differents s'ecraseraient leur appairage.
// Clavier standard (rapport 1) et souris trois boutons a deux molettes (rapport 2)
const uint8_t REPORT_MAP[] = {
    0x05, 0x01, 0x09, 0x06, 0xA1, 0x01, 0x85, 0x01,                    // clavier
    0x05, 0x07, 0x19, 0xE0, 0x29, 0xE7, 0x15, 0x00, 0x25, 0x01,        // modificateurs
    0x75, 0x01, 0x95, 0x08, 0x81, 0x02,
    0x95, 0x01, 0x75, 0x08, 0x81, 0x01,                                // reserve
    0x95, 0x05, 0x75, 0x01, 0x05, 0x08, 0x19, 0x01, 0x29, 0x05, 0x91, 0x02,  // voyants
    0x95, 0x01, 0x75, 0x03, 0x91, 0x01,
    0x95, 0x06, 0x75, 0x08, 0x15, 0x00, 0x25, 0x65, 0x05, 0x07,        // touches
    0x19, 0x00, 0x29, 0x65, 0x81, 0x00,
    0xC0,
    0x05, 0x01, 0x09, 0x02, 0xA1, 0x01, 0x85, 0x02, 0x09, 0x01, 0xA1, 0x00,
    0x05, 0x09, 0x19, 0x01, 0x29, 0x03, 0x15, 0x00, 0x25, 0x01,        // boutons
    0x95, 0x03, 0x75, 0x01, 0x81, 0x02, 0x95, 0x01, 0x75, 0x05, 0x81, 0x01,
    0x05, 0x01, 0x09, 0x30, 0x09, 0x31, 0x09, 0x38, 0x15, 0x81, 0x25, 0x7F,  // x, y, molette
    0x75, 0x08, 0x95, 0x03, 0x81, 0x06,
    0x05, 0x0C, 0x0A, 0x38, 0x02, 0x95, 0x01, 0x81, 0x06,              // molette horizontale
    0xC0, 0xC0,
    GAMEPAD_MAP,  // manette (rapport 3)
    0x05, 0x0C, 0x09, 0x01, 0xA1, 0x01, 0x85, 0x04, 0x15, 0x00, 0x26, 0xFF, 0x03,  // multimedia (rapport 4)
    0x19, 0x00, 0x2A, 0xFF, 0x03, 0x75, 0x10, 0x95, 0x01, 0x81, 0x00, 0xC0,
};

BLECharacteristic* input = nullptr;
BLECharacteristic* pointer = nullptr;
BLECharacteristic* pad = nullptr;
BLECharacteristic* consumer = nullptr;
volatile bool linked = false;
volatile uint8_t authError = 0, linkError = 0;
volatile uint32_t changed = 0;

class Security : public BLESecurityCallbacks {
    uint32_t onPassKeyRequest() override { return 0; }
    void onPassKeyNotify(uint32_t) override {}
    bool onSecurityRequest() override { return true; }
    bool onConfirmPIN(uint32_t) override { return true; }
    void onAuthenticationComplete(esp_ble_auth_cmpl_t result) override {
        authError = result.success ? 0 : result.fail_reason;
        // Une cle perimee ne doit pas resservir a la tentative suivante
        if (!result.success) esp_ble_remove_bond_device(result.bd_addr);
        changed++;
    }
};

class Events : public BLEServerCallbacks {
    void onConnect(BLEServer*) override {
        linked = true;
        // Un PC deja appaire ne redemande pas les notifications a la reconnexion
        for (BLECharacteristic* report : {input, pointer, pad, consumer}) {
            BLE2902* notify = static_cast<BLE2902*>(report->getDescriptorByUUID(BLEUUID((uint16_t)0x2902)));
            if (notify) notify->setNotifications(true);
        }
    }
    void onDisconnect(BLEServer*) override {
        linked = false;
        BLEDevice::startAdvertising();
    }
    void onDisconnect(BLEServer*, esp_ble_gatts_cb_param_t* param) override {
        linkError = param->disconnect.reason;
        changed++;
    }
};
#endif

}  // namespace

namespace BleLink {

void release() {
    if (!released) released = esp_bt_mem_release(ESP_BT_MODE_BTDM) == ESP_OK;
}

bool available() { return !released; }

#if !ZAB_USB_ONLY && !ZAB_CAPTURE

void mouse(uint8_t buttons, int8_t x, int8_t y, int8_t wheel, int8_t pan) {
    if (!linked) return;
    uint8_t report[5] = {buttons, uint8_t(x), uint8_t(y), uint8_t(wheel), uint8_t(pan)};
    pointer->setValue(report, sizeof(report));
    pointer->notify();
}

bool connected() { return linked; }

void gamepad(const uint8_t* report) {
    if (!linked) return;
    pad->setValue(const_cast<uint8_t*>(report), GAMEPAD_REPORT_SIZE);
    pad->notify();
}

uint32_t changes() { return changed; }

void media(uint16_t usage) {
    if (!linked) return;
    uint8_t report[2] = {uint8_t(usage), uint8_t(usage >> 8)};
    consumer->setValue(report, sizeof(report));
    consumer->notify();
    delay(20);
    report[0] = report[1] = 0;
    consumer->setValue(report, sizeof(report));
    consumer->notify();
}

bool unpaired(const char* text) {
    char none[64];
    snprintf(none, sizeof(none), tr("Paired : %d"), 0);
    return !strcmp(text, none);
}

void report(char* text, int size) {
    // Memoire interne pleine : l'appairage serait oublie au redemarrage.
    // La pile garde toujours une page de 126 places en reserve.
    nvs_stats_t stats = {};
    if (nvs_get_stats(nullptr, &stats) == ESP_OK && stats.free_entries < 126 + 60) {
        snprintf(text, size, tr("Memory full : can't pair"));
        return;
    }
    int length = snprintf(text, size, tr("Paired : %d"), esp_ble_get_bond_device_num());
    if (authError) length += snprintf(text + length, size - length, "  Auth : 0x%02X", authError);
    if (linkError) snprintf(text + length, size - length, "  Link : 0x%02X", linkError);
}

void forget() {
    int count = esp_ble_get_bond_device_num();
    esp_ble_bond_dev_t devices[15];
    if (count > 15) count = 15;
    if (count > 0 && esp_ble_get_bond_device_list(&count, devices) == ESP_OK) {
        for (int i = 0; i < count; i++) esp_ble_remove_bond_device(devices[i].bd_addr);
    }
    authError = linkError = 0;
    delay(200);  // la pile efface en tache de fond
    changed++;
}

void send(uint8_t modifiers, const uint8_t keys[6]) {
    if (!linked) return;
    uint8_t report[8] = {modifiers, 0};
    memcpy(report + 2, keys, 6);
    input->setValue(report, sizeof(report));
    input->notify();
    delay(8);  // laisse partir un appui avant son relachement
}

void begin(const char* name) {
    BLEDevice::init(name);
    BLEServer* server = BLEDevice::createServer();
    server->setCallbacks(new Events());
    BLEDevice::setSecurityCallbacks(new Security());

    BLEHIDDevice* hid = new BLEHIDDevice(server);
    input = hid->inputReport(1);
    pointer = hid->inputReport(2);
    pad = hid->inputReport(GAMEPAD_REPORT_ID);
    consumer = hid->inputReport(4);
    hid->manufacturer()->setValue("ZAB");
    hid->pnp(0x02, 0x303A, 0x4005, 0x0100);
    hid->hidInfo(0x00, 0x01);
    hid->reportMap(const_cast<uint8_t*>(REPORT_MAP), sizeof(REPORT_MAP));
    hid->startServices();
    hid->setBatteryLevel(100);

    BLESecurity* security = new BLESecurity();
    security->setAuthenticationMode(ESP_LE_AUTH_BOND);
    security->setCapability(ESP_IO_CAP_NONE);
    security->setInitEncryptionKey(ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK);
    security->setRespEncryptionKey(ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK);

    BLEAdvertising* advertising = BLEDevice::getAdvertising();
    advertising->setAppearance(GENERIC_HID);
    advertising->addServiceUUID(hid->hidService()->getUUID());
    advertising->start();
}

#else  // USB seulement (rien ne part en Bluetooth) ou capture (simule "appaire" sans l'etre, voir hidusb.cpp)

void mouse(uint8_t, int8_t, int8_t, int8_t, int8_t) {}
bool connected() { return ZAB_CAPTURE; }
void gamepad(const uint8_t*) {}
uint32_t changes() { return 0; }
void media(uint16_t) {}
bool unpaired(const char*) { return false; }
void report(char* text, int size) {
    if (size) text[0] = 0;
}
void forget() {}
void send(uint8_t, const uint8_t[6]) {}
void begin(const char*) {}

#endif

}  // namespace BleLink
