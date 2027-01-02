// Clavier vu par le PC, en USB ou en Bluetooth. Les rapports sont ceux d'un
// clavier standard : modificateurs et jusqu'a six codes de touches.
// Sans M5Cardputer.h : ses KEY_... entrent en conflit avec ceux de l'USB.
#pragma once

#include <stdint.h>

#include "appflags.h"

// "USB seulement" (tools/zab_builder.py --usb-only) : le clavier, la souris, la manette et les raccourcis ne
// proposent plus le Bluetooth, et sa pile n'entre pas dans le firmware a cause d'eux
#ifndef ZAB_USB_ONLY
#define ZAB_USB_ONLY 0
#endif
constexpr bool BLE_HID = !ZAB_USB_ONLY;

class USBMSC;

// Toutes les applis USB partagent un seul peripherique compose (clavier, souris, manette, multimedia et
// lecteur de carte vide) : une fois demarre, on le debranche et rebranche sans redemarrer
namespace UsbLink {
void begin();  // demarre ou rebranche
// Debranche et rend le port au port serie
void park();
// En quittant une appli : park(), ou redemarrage apres le Bluetooth qui ne s'arrete pas proprement
void leave(bool ble);
// La carte vue comme une cle : a regler avant begin(), vide le reste du temps
USBMSC& disk();
bool connected();
void send(uint8_t modifiers, const uint8_t keys[6]);
// Voyants que le PC demande au clavier : bit 0 verrouillage numerique, bit 1 majuscules ; -1 si pas encore dit
int lights();
// Souris. "buttons" : 1 gauche, 2 droit ; "wheel" et "pan" : crans verticaux et horizontaux
void mouse(uint8_t buttons, int8_t x, int8_t y, int8_t wheel = 0, int8_t pan = 0);
// Manette (rapport decrit dans gamepadmap.h)
void gamepad(const uint8_t* report);
void media(uint16_t usage);  // touche multimedia : appui puis relachement
}

namespace BleLink {
// Le Bluetooth reserve de la memoire : elle est rendue aux autres applis, et il
// faut alors redemarrer pour s'en resservir
void release();
bool available();
void begin(const char* name);
bool connected();
void send(uint8_t modifiers, const uint8_t keys[6]);
// Le meme appareil Bluetooth sert aussi de souris et de manette
void gamepad(const uint8_t* report);
void mouse(uint8_t buttons, int8_t x, int8_t y, int8_t wheel = 0, int8_t pan = 0);
void media(uint16_t usage);
// Vrai si le diagnostic de report() dit qu'aucun appareil n'est appaire
bool unpaired(const char* text);
// Diagnostic d'une connexion qui ne tient pas : appareils appaires, dernier
// echec d'authentification et derniere cause de coupure
void report(char* text, int size);
uint32_t changes();  // augmente quand le diagnostic change
void forget();       // oublie les appairages du Cardputer
}
