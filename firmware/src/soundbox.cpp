// Boite a sons : une touche, un son. Les sons sont les WAV de /zab/soundbox,
// le debut du nom donne la touche ("a - Police siren.wav", "tab - ...wav").
// Toutes les touches sont lues ici, Opt et les modificateurs compris.
#include <M5Cardputer.h>
#include "fonts_latin.h"
#include "i18n.h"
#include <CardputerWifi.h>
#include <CardputerWifiUI.h>
#include <SD.h>
#include <algorithm>
#include <esp_system.h>
#include <memory>
#include <vector>

#include "apps.h"
#include "browser.h"
#include "player.h"
#include "storage.h"
#include "wav.h"
#include "widgets.h"
#include "screenshot.h"

namespace {

using namespace Player;
using namespace Widgets;

constexpr int CHUNK = 2048;  // echantillons
constexpr int CHUNKS = 3;    // deux en file, un qu'on remplit
constexpr int CHANNEL = 2;

struct Clip {
    uint8_t key;  // code de la touche, sans Shift
    String file, name;
};

// Touches designees par un nom dans les fichiers : la plupart ne peuvent pas
// s'ecrire, les autres seraient peu lisibles
struct Named {
    const char* file;
    uint8_t key;
    const char* label;
};
const Named NAMED[] = {
    {"space", ' ', "Space"},      {"left", ',', "Left"},        {"right", '/', "Right"},  {"del", KEY_BACKSPACE, "Del"},
    {"tab", KEY_TAB, "Tab"},      {"minus", '-', "-"},      {"plus", '=', "+"},
    {"lbracket", '[', "["},       {"rbracket", ']', "]"},   {"backslash", '\\', "\\"},
    {"quote", '\'', "'"},         {"ctrl", KEY_LEFT_CTRL, "Ctrl"},
    {"alt", KEY_LEFT_ALT, "Alt"}, {"opt", KEY_OPT, "Opt"},  {"fn", KEY_FN, "Fn"},
    {"aa", KEY_LEFT_SHIFT, "Aa"},
};

String labelOf(uint8_t key) {
    for (const Named& named : NAMED) {
        if (named.key == key) return named.label;
    }
    return String(char(toupper(key)));
}

// Code de la touche d'un nom de fichier ; -1 s'il n'en designe aucune
int keyOf(const String& file) {
    const int dash = file.indexOf(" - ");
    String prefix = dash > 0 ? file.substring(0, dash) : file.substring(0, 1);
    prefix.toLowerCase();
    for (const Named& named : NAMED) {
        if (prefix == named.file) return named.key;
    }
    const uint8_t c = prefix.length() == 1 ? prefix[0] : 0;
    // Entree garde le hasard, haut et bas le volume, ` le retour
    if (c <= ' ' || c >= 0x7F || strchr(";.`", c)) return -1;
    return c;
}

std::vector<Clip> loadClips() {
    std::vector<Clip> clips;
    for (const String& file : listFiles(ZAB_SOUNDBOX, ".wav")) {
        const int key = keyOf(file);
        if (key < 0) continue;
        const int dash = file.indexOf(" - ");
        String name = file.substring(dash > 0 ? dash + 3 : 1, file.length() - 4);
        while (name.length() && strchr(" -_", name[0])) name.remove(0, 1);
        clips.push_back({uint8_t(key), file, plainText(name.length() ? name : labelOf(key))});
    }
    return clips;
}

int indexOf(const std::vector<Clip>& clips, uint8_t key) {
    for (size_t i = 0; i < clips.size(); i++) {
        if (clips[i].key == key) return i;
    }
    return -1;
}

// Lecture par blocs, pendant que le clavier reste ecoute
struct Voice {
    int16_t* memory;  // CHUNKS blocs
    File file;
    Wave wave;
    uint32_t sent = 0;
    int slot = 0;

    explicit Voice(int16_t* buffer) : memory(buffer) {}

    void stop() {
        M5Cardputer.Speaker.stop(CHANNEL);
        while (M5Cardputer.Speaker.isPlaying(CHANNEL)) delay(1);
        if (file) file.close();
    }
    bool start(const String& path) {
        stop();
        file = SD.open(path, FILE_READ);
        sent = 0;
        if (file && readWave(file, wave) && file.seek(wave.start)) return true;
        if (file) file.close();
        return false;
    }
    bool playing() { return file || M5Cardputer.Speaker.isPlaying(CHANNEL); }
    void loop() {
        if (!file || M5Cardputer.Speaker.isPlaying(CHANNEL) >= 2) return;
        int16_t* block = memory + slot * CHUNK;
        const int bytes = sent < wave.size
                              ? file.read(reinterpret_cast<uint8_t*>(block),
                                          min(uint32_t(CHUNK * 2), wave.size - sent))
                              : 0;
        if (bytes < 2) {
            file.close();  // le haut-parleur finit ses blocs
            return;
        }
        M5Cardputer.Speaker.playRaw(block, bytes / 2, wave.rate, wave.stereo, 1, CHANNEL);
        if (!wave.stereo) feedScope(block, bytes / 2, wave.rate);
        sent += bytes;
        slot = (slot + 1) % CHUNKS;
    }
};

void drawTitleBox(const String& key, const String& name) {
    CardputerWifi::buffered(0, 24, 240, 36, [&]() {
        auto& lcd = CardputerWifi::gfx();
        const int y = CardputerWifi::dy();
        lcd.fillRect(0, 24 + y, 240, 36, BLACK);
        int left = 8;
        if (key.length()) {
            lcd.setFont(&Fonts::bold12);
            const int width = max(30, int(lcd.textWidth(key)) + 12);
            lcd.fillRoundRect(8, 27 + y, width, 30, 5, color());
            lcd.setTextColor(BLACK);
            lcd.drawCentreString(key, 8 + width / 2, 32 + y);
            left = 18 + width;
        }
        lcd.setTextColor(WHITE);
        lcd.setFont(&Fonts::bold12);
        if (lcd.textWidth(name) > 236 - left) lcd.setFont(&Fonts::small);
        lcd.drawString(name, left, 32 + y);
        lcd.setFont(&Fonts::small);
    });
}

void drawScreen(size_t count, const String& key, const String& name) {
    M5Cardputer.Display.fillScreen(BLACK);
    drawHeader("SOUND BOX", String(count) + " " + tr("sounds"));
    drawTitleBox(key, name);
    clearMiddle();
    drawVolume();
}

// Codes des touches qui viennent d'etre enfoncees
std::vector<uint8_t> newKeys(std::vector<Point2D_t>& previous) {
    M5Cardputer.update();
    Screenshot::poll();
    auto& keyboard = M5Cardputer.Keyboard;
    std::vector<uint8_t> codes;
    for (const Point2D_t& position : keyboard.keyList()) {
        if (std::find(previous.begin(), previous.end(), position) == previous.end()) {
            codes.push_back(keyboard.getKeyValue(position).value_first);
        }
    }
    previous = keyboard.keyList();
    return codes;
}

void loopUi(const std::vector<Clip>& clips, Voice& voice) {
    // L'aide donne la touche de chaque son
    std::vector<String> texts = {tr("Enter : Stop or random"), tr("Up / Down : Volume")};
    for (const Clip& clip : clips) texts.push_back(labelOf(clip.key) + " : " + clip.name);
    std::vector<const char*> lines;
    for (const String& text : texts) lines.push_back(text.c_str());

    std::vector<Point2D_t> previous;
    newKeys(previous);  // la touche qui a lance l'appli ne compte pas
    String shownKey, shown = tr("Press a key");
    bool help = false;
    int helpLine = 0, current = -1;
    uint32_t lastFrame = 0;
    auto showHelp = [&](int first) {
        helpLine = drawHelp(lines.data(), lines.size(), first, false);
    };
    auto play = [&](int index) {
        const bool ok = voice.start(String(ZAB_SOUNDBOX) + "/" + clips[index].file);
        current = index;
        shownKey = labelOf(clips[index].key);
        shown = ok ? clips[index].name : String(tr("Cannot read this file"));
        drawTitleBox(shownKey, shown);
    };

    drawScreen(clips.size(), shownKey, shown);
    while (true) {
        bool closeHelp = false;
        for (uint8_t code : newKeys(previous)) {
            if (code == '`') return;
            const auto& state = M5Cardputer.Keyboard.keysState();
            if ((code == KEY_LEFT_SHIFT && state.fn) || (code == KEY_FN && state.shift)) {
                voice.stop();  // Fn et Aa ont aussi leur son : l'aide le coupe
                if (help) {
                    closeHelp = true;
                } else {
                    help = true;
                    showHelp(0);
                }
            } else if (help) {
                if (code == ';') showHelp(helpLine - 1);
                if (code == '.') showHelp(helpLine + 1);
                if (code == KEY_BACKSPACE) closeHelp = true;
            } else if (state.fn && volumeKey(code)) {
                // Fn + - / + : le volume, pas le son de ces touches
            } else if (code == ';' || code == '.') {
                handleCommonKey(code);
            } else if (code == KEY_ENTER) {  // toutes les autres touches ont un son
                if (voice.playing()) voice.stop();
                else play(esp_random() % clips.size());
            } else {
                const int index = indexOf(clips, code);
                if (index >= 0) play(index);  // coupe le son en cours, le meme repart du debut
            }
        }
        if (closeHelp) {
            help = false;
            drawScreen(clips.size(), shownKey, shown);
        }
        voice.loop();
        if (!help && millis() - lastFrame >= 20) {
            lastFrame = millis();
            updateVisualizer();
        }
        delay(3);
    }
}

}  // namespace

void runSoundBox() {
    openApp();
    const std::vector<Clip> clips = loadClips();
    if (clips.empty()) {
        CardputerWifi::showAndWait("Sound Box", N_("Copy sounds to /zab/soundbox"));
        return;
    }
    std::unique_ptr<int16_t[]> memory(new (std::nothrow) int16_t[CHUNKS * CHUNK]);
    if (!memory) {
        CardputerWifi::showAndWait("Sound Box", "Not enough memory");
        return;
    }
    Voice voice(memory.get());
    loopUi(clips, voice);
    voice.stop();  // avant de liberer la memoire
    CardputerWifi::readKeys();  // l'Esc encore enfonce n'agit pas sur le menu
    CardputerWifi::clearEscape();
}
