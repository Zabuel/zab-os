#include "wav.h"

// Seul le PCM 16 bits est lu
bool readWave(File& file, Wave& wave) {
    uint8_t h[16];
    if (file.read(h, 12) != 12 || memcmp(h, "RIFF", 4) || memcmp(h + 8, "WAVE", 4)) return false;
    auto le = [](const uint8_t* p) {
        return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
    };
    for (uint32_t at = 12; at + 8 <= file.size();) {
        file.seek(at);
        if (file.read(h, 8) != 8) return false;
        const uint32_t length = le(h + 4);
        if (!memcmp(h, "fmt ", 4)) {
            if (file.read(h, 16) != 16 || h[0] != 1 || h[14] != 16 || h[2] < 1 || h[2] > 2) {
                return false;
            }
            wave.stereo = h[2] == 2;
            wave.rate = le(h + 4);
        } else if (!memcmp(h, "data", 4)) {
            wave.start = at + 8;
            wave.size = min(length, uint32_t(file.size()) - wave.start);
            wave.missing = length - wave.size;
            return wave.rate >= 4000 && wave.rate <= 48000;
        }
        at += 8 + length + (length & 1);
    }
    return false;
}
