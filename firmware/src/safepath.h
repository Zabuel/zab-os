// Chemins recus du reseau par le transfert Wi-Fi. Aucune dependance Arduino.
#pragma once

#include <ctype.h>
#include <string>

namespace SafePath {

inline int hexDigit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    c = char(tolower((unsigned char)c));
    return c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}

// Decode les %xx d'une adresse (encodeURIComponent)
inline std::string decode(const std::string& text) {
    std::string out;
    for (size_t i = 0; i < text.size(); i++) {
        if (text[i] == '%' && i + 2 < text.size() && hexDigit(text[i + 1]) >= 0 &&
            hexDigit(text[i + 2]) >= 0) {
            out += char(hexDigit(text[i + 1]) * 16 + hexDigit(text[i + 2]));
            i += 2;
        } else {
            out += text[i];
        }
    }
    return out;
}

// Nom d'un fichier ou dossier. La FAT ignore les points et espaces de fin,
// ils sont donc refuses (cela ecarte aussi "." et "..").
inline bool validName(const std::string& name) {
    if (name.empty() || name.size() > 120) return false;
    if (name.front() == ' ' || name.back() == ' ' || name.back() == '.') return false;
    for (unsigned char c : name) {
        if (c < 32 || c == 127) return false;
        for (const char* bad = "/\\:*?\"<>|"; *bad; bad++) {
            if (c == (unsigned char)*bad) return false;
        }
    }
    return true;
}

// Chemin absolu sur la carte : "/" ou une suite de noms valables
inline bool allowed(const std::string& path) {
    if (path.empty() || path[0] != '/' || path.size() > 250) return false;
    if (path.size() == 1) return true;
    size_t start = 1;
    while (true) {
        const size_t end = path.find('/', start);
        if (!validName(path.substr(start, end == std::string::npos ? end : end - start))) {
            return false;
        }
        if (end == std::string::npos) return true;
        start = end + 1;
    }
}

}  // namespace SafePath
