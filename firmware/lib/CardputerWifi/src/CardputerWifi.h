// Reseaux Wi-Fi enregistres sur la carte SD, partages entre les firmwares.
//
//   if (CardputerWifi::autoConnect()) { ... WiFi.localIP() ... }   // CardputerWifiUI.h
#pragma once

#include <Arduino.h>
#include <WiFi.h>
#include <functional>
#include <vector>

namespace CardputerWifi {

struct Network {
    String ssid;
    String password;       // en clair en memoire, chiffre sur la carte SD
    uint8_t bssid[6] = {0};
    uint8_t channel = 0;   // 0 = inconnu
    // Derniere configuration obtenue (information : la connexion reste en DHCP)
    String ip, gateway, mask, dns;
};

enum class Attempt { Testing, Ok, Fail };

// Appele par connectSaved() avant et apres chaque essai
using ProgressCallback = std::function<void(const String& ssid, Attempt)>;
// Renvoie true pour abandonner la connexion en cours
using CancelCallback = std::function<bool()>;

// Monte la carte SD. Peut etre rappele apres insertion d'une carte.
bool beginSD();

// Code PIN. Il n'est jamais enregistre : la cle de chiffrement en est derivee
// (PBKDF2) et reste uniquement en memoire vive.
constexpr size_t MIN_PIN = 6;

bool hasPin();                        // un fichier protege existe sur la carte
bool createPin(const String& pin);    // nouveau fichier, sans aucun reseau
bool unlock(const String& pin);
// Rechiffre les reseaux avec un nouveau code. Il faut avoir ouvert avec
// l'ancien (unlock). En cas d'echec, l'ancien code reste valable.
bool changePin(const String& pin);
bool isUnlocked();
// Pour passer un redemarrage logiciel sans redemander le code : la cle (32 octets) se copie puis se remet.
// A garder en memoire vive seulement, et a effacer aussitot reprise
bool copyKey(uint8_t* out);
void restoreKey(const uint8_t* key);
bool erase();                         // code oublie : supprime les reseaux

// load() et save() ne font rien tant que le code n'a pas ete saisi.

// Reseaux enregistres, le plus recemment utilise en premier.
std::vector<Network> load();

// Ajoute ou remplace le reseau (cle : SSID) et le place en tete.
bool save(const Network& network);

// Supprime un reseau enregistre.
bool remove(const String& ssid);

// Tente une connexion. Bloquant.
bool connect(const String& ssid, const String& password,
             uint32_t timeoutMs = 15000,
             const uint8_t* bssid = nullptr, uint8_t channel = 0,
             CancelCallback cancelled = nullptr);

// Connexion a un reseau enregistre, qui est actualise en cas de succes.
bool connectStored(const Network& network, CancelCallback cancelled = nullptr);

// Reseau a essayer en premier par connectSaved() ("" : aucun).
void setPreferred(const String& ssid);

// Essaie les reseaux enregistres l'un apres l'autre (ceux qui sont visibles en
// premier, et parmi eux le prefere) jusqu'au premier qui repond.
bool connectSaved(ProgressCallback progress = nullptr,
                  CancelCallback cancelled = nullptr);

// Reseau correspondant a la connexion en cours, avec le mot de passe donne.
Network current(const String& password);

}  // namespace CardputerWifi
