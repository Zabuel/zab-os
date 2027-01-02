#include "keystrokes.h"

#include <stddef.h>

namespace Keys {

Stroke usStroke(char c) {
    if (c >= 'a' && c <= 'z') return {uint8_t(0x04 + c - 'a'), 0, false};
    if (c >= 'A' && c <= 'Z') return {uint8_t(0x04 + c - 'A'), SHIFT_MOD, false};
    static const char PLAIN[] = "1234567890 -=[]\\;'`,./";
    static const char UPPER[] = "!@#$%^&*() _+{}|:\"~<>?";
    static const uint8_t USAGE[] = {0x1E, 0x1F, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x2C,
                                    0x2D, 0x2E, 0x2F, 0x30, 0x31, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38};
    for (size_t i = 0; i < sizeof(USAGE); i++) {
        if (PLAIN[i] == c) return {USAGE[i], 0, false};
        if (UPPER[i] == c) return {USAGE[i], uint8_t(c == ' ' ? 0 : SHIFT_MOD), false};
    }
    return {0, 0, false};
}

// PC en AZERTY francais
Stroke frStroke(char c) {
    const bool capital = c >= 'A' && c <= 'Z';
    const char low = capital ? c + 32 : c;
    if (low >= 'a' && low <= 'z') {
        const uint8_t usage = low == 'a' ? 0x14 : low == 'q' ? 0x04 : low == 'z' ? 0x1A
                              : low == 'w' ? 0x1D : low == 'm' ? 0x33 : 0x04 + low - 'a';
        return {usage, uint8_t(capital ? SHIFT_MOD : 0), false};
    }
    if (c >= '1' && c <= '9') return {uint8_t(0x1E + c - '1'), SHIFT_MOD, false};
    struct Key {
        char c;
        uint8_t usage, mods;
    };
    static const Key KEYS[] = {
        {'0', 0x27, SHIFT_MOD}, {' ', 0x2C, 0},      {'&', 0x1E, 0},         {'"', 0x20, 0},
        {'\'', 0x21, 0},        {'(', 0x22, 0},      {'-', 0x23, 0},         {'_', 0x25, 0},
        {')', 0x2D, 0},         {'=', 0x2E, 0},      {'+', 0x2E, SHIFT_MOD}, {'~', 0x1F, ALTGR},
        {'#', 0x20, ALTGR},     {'{', 0x21, ALTGR},  {'[', 0x22, ALTGR},     {'|', 0x23, ALTGR},
        {'`', 0x24, ALTGR},     {'\\', 0x25, ALTGR}, {'^', 0x26, ALTGR},     {'@', 0x27, ALTGR},
        {']', 0x2D, ALTGR},     {'}', 0x2E, ALTGR},  {'$', 0x30, 0},         {'*', 0x31, 0},
        {'%', 0x34, SHIFT_MOD}, {',', 0x10, 0},      {'?', 0x10, SHIFT_MOD}, {';', 0x36, 0},
        {'.', 0x36, SHIFT_MOD}, {':', 0x37, 0},      {'/', 0x37, SHIFT_MOD}, {'!', 0x38, 0},
        {'<', 0x64, 0},         {'>', 0x64, SHIFT_MOD},
    };
    for (const Key& key : KEYS) {
        if (key.c == c) return {key.usage, key.mods, c == '~' || c == '`'};
    }
    return {0, 0, false};
}

}  // namespace Keys
