// Liaison avec le serveur du PC (assistant-server/server.py), commune a l'assistant et aux applis qui
// font parler Pixel. Le code secret de /zab/assistant/token.txt ne circule jamais : il signe les demandes,
// et le PC doit prouver qu'il le connait.
#pragma once

#include <Arduino.h>
#include <SD.h>
#include <WiFi.h>

namespace PcLink {

constexpr uint16_t PORT = 8737;

extern String token;
extern IPAddress server;  // trouve par findServer()

bool loadToken();  // faux si la carte n'a pas de code secret
// HMAC-SHA256 d'un texte, ou d'un fichier si "file" est donne
String sign(const String& text, File* file = nullptr);
bool findServer();  // diffusion sur le reseau : environ 2 s quand le PC ne repond pas
// La carte peut perdre la fin d'un fichier sans le dire : on compare avec la taille annoncee
bool saved(const char* path, int expected);

}  // namespace PcLink
