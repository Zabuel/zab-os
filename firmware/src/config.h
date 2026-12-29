// Reglages de zab-os, dans /zab/config/zab-os.json sur la carte SD : ils restent
// quand le firmware est reinstalle. La carte doit deja etre montee.
#pragma once

#include <Arduino.h>

namespace Config {

String getString(const char* key, const String& fallback);
int getInt(const char* key, int fallback);
void set(const char* key, const String& value);
void set(const char* key, int value);

}  // namespace Config
