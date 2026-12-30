// Clavier vu par le PC, en USB ou en Bluetooth. Les rapports sont ceux d'un
// clavier standard : modificateurs et jusqu'a six codes de touches.
// Sans M5Cardputer.h : ses KEY_... entrent en conflit avec ceux de l'USB.
#pragma once

#include <stdint.h>

namespace UsbLink {
void begin();
bool connected();
void send(uint8_t modifiers, const uint8_t keys[6]);
// Souris, a la place du clavier. "buttons" : 1 gauche, 2 droit ; "wheel" et "pan" : crans verticaux et horizontaux
void beginMouse();
void mouse(uint8_t buttons, int8_t x, int8_t y, int8_t wheel = 0, int8_t pan = 0);
// Manette, a la place du clavier (rapport decrit dans gamepadmap.h)
void beginGamepad();
void gamepad(const uint8_t* report);
// Raccourcis : clavier et touches multimedia ensemble
void beginShortcuts();
void media(uint16_t usage);  // appui puis relachement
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
