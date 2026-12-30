// Enregistreur de memos vocaux : WAV mono 16 bits a 16 kHz dans
// /zab/notes. Micro et haut-parleur partagent le bus audio : on passe de
// l'un a l'autre au debut et a la fin de chaque enregistrement.
#include <M5Cardputer.h>
#include "fonts_latin.h"
#include "i18n.h"
#include <CardputerWifi.h>
#include <CardputerWifiUI.h>
#include <SD.h>
#include <memory>

#include "apps.h"
#include "browser.h"
#include "player.h"
#include "storage.h"
#include "wav.h"

namespace {

using namespace Player;

const char* FOLDER = ZAB_NOTES;
const char* TEMP_PATH = ZAB_NOTES "/_recording.tmp";
constexpr uint32_t RATE = 16000;
constexpr int CHUNK = 2048;  // echantillons : 128 ms
constexpr int CHUNKS = 4;    // deux chez le micro, deux pendant qu'on ecrit
constexpr int HEADER = 44;
constexpr size_t MAX_NAME = 24;
constexpr int VISIBLE = 5, ROW = 18;

int16_t* audio = nullptr;  // CHUNKS blocs, le temps de l'application

enum class Next { Back, Menu };

String memoPath(const String& name) { return String(FOLDER) + "/" + name + ".wav"; }

String duration(uint32_t seconds) {
    char text[12];
    snprintf(text, sizeof(text), "%u:%02u", unsigned(seconds / 60), unsigned(seconds % 60));
    return text;
}

void drawScreen(const String& title, const String& footer) {
    auto& lcd = CardputerWifi::gfx();
    lcd.fillScreen(BLACK);
    lcd.setTextColor(color());
    lcd.drawString(tr(title.c_str()), 8, 2);
    drawWifiIcon();
    lcd.drawFastHLine(0, 20, 240, color());
    lcd.setTextColor(DARKGREY);
    lcd.drawString(tr(footer.c_str()), 8, 119);
}

void message(const String& text, const String& detail = "") {
    auto& lcd = M5Cardputer.Display;
    drawScreen("MEMO", N_("Enter : OK"));
    lcd.setTextColor(WHITE);
    lcd.drawCentreString(tr(text.c_str()), 120, 50);
    lcd.setTextColor(DARKGREY);
    lcd.drawCentreString(tr(detail.c_str()), 120, 74);
    while (true) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.enter || keys.del) return;
        for (char c : keys.word) {
            if (isEscape(c)) return;
        }
        delay(10);
    }
}

bool confirm(const String& question, const String& detail) {
    auto& lcd = M5Cardputer.Display;
    drawScreen("MEMO", N_("Enter : yes   Del : no"));
    lcd.setTextColor(WHITE);
    lcd.drawCentreString(tr(question.c_str()), 120, 50);
    lcd.setTextColor(color());
    lcd.drawCentreString(detail, 120, 74);
    while (true) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.enter) return true;
        if (keys.del) return false;
        for (char c : keys.word) {
            if (isEscape(c)) return false;
        }
        delay(10);
    }
}

// ---------------------------------------------------------------- fichier WAV

void put32(uint8_t* at, uint32_t value) {
    for (int i = 0; i < 4; i++) at[i] = value >> (8 * i);
}

void makeHeader(uint8_t* h, uint32_t dataSize) {
    memcpy(h, "RIFF\0\0\0\0WAVEfmt \x10\0\0\0\x01\0\x01\0", 24);
    put32(h + 4, 36 + dataSize);
    put32(h + 24, RATE);
    put32(h + 28, RATE * 2);
    memcpy(h + 32, "\x02\0\x10\0data", 8);
    put32(h + 40, dataSize);
}

// ------------------------------------------------------------- enregistrement

void paintRecording(uint32_t seconds, int peak) {
    auto& lcd = CardputerWifi::gfx();
    const int o = CardputerWifi::dy();
    lcd.setFont(&Fonts::bold24);
    lcd.setTextColor(WHITE, BLACK);
    lcd.drawCentreString(duration(seconds), 120, 40 + o);
    lcd.setFont(&Fonts::small);
    const int width = min(200, peak / 100);
    lcd.fillRect(20, 92 + o, width, 8, color());
    lcd.fillRect(20 + width, 92 + o, 200 - width, 8, DIM);
    if (seconds % 2) {
        lcd.fillCircle(120, 108 + o, 5, BLACK);
    } else {
        lcd.fillCircle(120, 108 + o, 5, color());
    }
}

void drawRecording(uint32_t seconds, int peak) {
    CardputerWifi::buffered(0, 40, 240, 75, [&]() { paintRecording(seconds, peak); });
}

// Enregistre dans le fichier temporaire. Renvoie la taille du son, 0 en cas
// d'echec (deja signale).
uint32_t capture() {
    SD.mkdir(ZAB_ROOT);
    SD.mkdir(FOLDER);
    File file = SD.open(TEMP_PATH, FILE_WRITE);
    uint8_t header[HEADER];
    makeHeader(header, 0);
    if (!file || file.write(header, HEADER) != HEADER) {
        if (file) file.close();
        message(N_("Cannot write on the card"));
        return 0;
    }

    drawScreen(N_("RECORD"), N_("R / Enter : stop"));
    M5Cardputer.Display.setTextColor(DARKGREY);
    M5Cardputer.Display.drawCentreString(tr("Starting..."), 120, 50);

    M5Cardputer.Speaker.end();
    if (!M5Cardputer.Mic.begin()) {
        M5Cardputer.Speaker.begin();
        file.close();
        SD.remove(TEMP_PATH);
        message(N_("Microphone unavailable"));
        return 0;
    }
    applyMicGain();
    // Le codec met pres d'une seconde a s'eveiller : ce debut est jete
    for (int i = 0; i < 6; i++) {
        M5Cardputer.Mic.record(audio, CHUNK, RATE);
        while (M5Cardputer.Mic.isRecording()) delay(1);
    }
    M5Cardputer.Display.fillRect(0, 40, 240, 40, BLACK);

    uint32_t queued = 0, written = 0, size = 0;
    bool stopping = false, full = false;
    int peak = 0;
    while (!stopping || written < queued) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.enter) stopping = true;
        for (char c : keys.word) {
            if (c == 'r' || c == 'R' || isEscape(c)) stopping = true;
        }
        // Le micro a toujours un bloc d'avance : aucun trou entre deux blocs
        if (!stopping && queued - written < CHUNKS && M5Cardputer.Mic.isRecording() < 2) {
            M5Cardputer.Mic.record(audio + (queued % CHUNKS) * CHUNK, CHUNK, RATE);
            queued++;
        }
        if (written < queued - M5Cardputer.Mic.isRecording()) {
            const int16_t* block = audio + (written % CHUNKS) * CHUNK;
            peak = 0;
            for (int i = 0; i < CHUNK; i++) peak = max(peak, abs(int(block[i])));
            const size_t bytes = CHUNK * sizeof(int16_t);
            if (!full && file.write(reinterpret_cast<const uint8_t*>(block), bytes) != bytes) {
                full = stopping = true;
            } else if (!full) {
                size += bytes;
            }
            written++;
            drawRecording(size / (RATE * 2), peak);
        }
        delay(2);
    }
    M5Cardputer.Mic.end();
    M5Cardputer.Speaker.begin();
    applySettings();

    makeHeader(header, size);
    const bool finished = file.seek(0) && file.write(header, HEADER) == HEADER;
    file.close();
    if (full) message(N_("Card full"), N_("The memo was cut short"));
    if (!finished || !size) {
        SD.remove(TEMP_PATH);
        message(N_("Nothing was recorded"));
        return 0;
    }
    return size;
}

String suggestName() {
    for (int i = 1; i < 1000; i++) {
        char name[16];
        snprintf(name, sizeof(name), "memo-%03d", i);
        if (!SD.exists(memoPath(name))) return name;
    }
    return "memo";
}

// Demande le nom ; chaine vide si l'enregistrement est abandonne
String askName(uint32_t size) {
    String name = suggestName();
    String warning;
    bool redraw = true;
    while (true) {
        auto& lcd = M5Cardputer.Display;
        if (redraw) {
            redraw = false;
            CardputerWifi::buffered(0, 0, 240, 135, [&]() {
                auto& lcd = CardputerWifi::gfx();
                drawScreen(String(tr("SAVE")) + "  " + duration(size / (RATE * 2)), N_("Enter : save   Esc : discard"));
                lcd.setTextColor(DARKGREY);
                lcd.drawString(tr("File name"), 12, 34);
                lcd.drawRoundRect(8, 54, 224, 24, 4, color());
                lcd.setTextColor(WHITE);
                lcd.drawString(name + "_", 14, 58);
                lcd.setTextColor(color());
                lcd.drawString(tr(warning.c_str()), 12, 88);
            });
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del && name.length()) {
            name.remove(name.length() - 1);
            warning = "";
            redraw = true;
        }
        for (char c : keys.word) {
            if (isEscape(c)) {
                if (confirm(N_("Discard this memo?"), "")) return "";
            } else if (!strchr("\\/:*?\"<>|", c) && name.length() < MAX_NAME &&
                       (name.length() || (c != '.' && c != '_' && c != ' '))) {
                name += c;
                warning = "";
            }
            redraw = true;
        }
        if (keys.enter) {
            String wanted = name;
            wanted.trim();
            if (wanted.isEmpty()) {
                warning = N_("Type a name");
            } else if (SD.exists(memoPath(wanted))) {
                warning = N_("This name already exists");
            } else {
                return wanted;
            }
            redraw = true;
        }
        delay(10);
    }
}

void record() {
    const uint32_t size = capture();
    if (!size) return;
    const String name = askName(size);
    if (name.isEmpty()) {
        SD.remove(TEMP_PATH);
    } else if (!SD.rename(TEMP_PATH, memoPath(name))) {
        message(N_("Cannot save the file"));
    }
}

// --------------------------------------------------------------------- lecture

// Joue le memo jusqu'au bout, P, Del ou Esc
Next play(const String& name) {
    File file = SD.open(memoPath(name), FILE_READ);
    Wave wave;
    if (!file || !readWave(file, wave)) {
        if (file) file.close();
        message(N_("Cannot read this file"));
        return Next::Back;
    }
    const uint32_t bytesPerSecond = wave.rate * (wave.stereo ? 4 : 2);

    auto& lcd = M5Cardputer.Display;
    drawScreen(N_("PLAY"), "");
    lcd.setTextColor(WHITE);
    lcd.drawCentreString(plainText(name), 120, 36);
    drawVolume();
    file.seek(wave.start);

    constexpr int CHANNEL = 2;
    uint32_t sent = 0, shown = ~0u;
    int slot = 0;
    Next next = Next::Back;
    bool stop = false;
    while (!stop && (sent < wave.size || M5Cardputer.Speaker.isPlaying(CHANNEL))) {
        // Trois blocs en rotation : deux en file, un qu'on remplit
        if (sent < wave.size && M5Cardputer.Speaker.isPlaying(CHANNEL) < 2) {
            int16_t* block = audio + slot * CHUNK;
            const int bytes = file.read(reinterpret_cast<uint8_t*>(block),
                                        min(uint32_t(CHUNK * 2), wave.size - sent));
            if (bytes < 2) {
                sent = wave.size;
            } else {
                M5Cardputer.Speaker.playRaw(block, bytes / 2, wave.rate, wave.stereo, 1, CHANNEL);
                sent += bytes;
                slot = (slot + 1) % 3;
            }
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del) stop = true;
        for (char c : keys.word) {
            if (c == 'p' || c == 'P') stop = true;
            if (isEscape(c)) {
                stop = true;
                next = Next::Menu;
            }
            if (c == ';' || c == '.') handleCommonKey(c);
        }
        const uint32_t seconds = sent / bytesPerSecond;
        if (seconds != shown) {
            shown = seconds;
            const int width = wave.size ? uint64_t(sent) * 200 / wave.size : 0;
            lcd.fillRect(20, 68, width, 6, color());
            lcd.fillRect(20 + width, 68, 200 - width, 6, DIM);
            lcd.setTextColor(DARKGREY, BLACK);
            lcd.drawCentreString("  " + duration(seconds) + " / " +
                                     duration(wave.size / bytesPerSecond) + "  ", 120, 84);
        }
        delay(3);
    }
    M5Cardputer.Speaker.stop(CHANNEL);
    while (M5Cardputer.Speaker.isPlaying(CHANNEL)) delay(1);
    file.close();
    return next;
}

// ----------------------------------------------------------------------- liste

int drawHelpScreen(int first) {
    static const char* const LINES[] = {
        "R : Record a memo",
        "R : Stop recording",
        "Enter : Stop recording",
        "L : List of memos",
        "P : Play / Stop (list)",
        "D : Delete (list)",
        "Up / Down : Select (list)",
        "Up / Down : Volume (play)",
        "Up / Down : Mic gain (home)",
        "Del : Back",
        "Esc : Return to menu",
    };
    return drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), first);
}

// Aide jusqu'a H ou Del (Back), ou Esc (Menu)
Next help() {
    int line = drawHelpScreen(0);
    while (true) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del) return Next::Back;
        for (char c : keys.word) {
            if (isEscape(c)) return Next::Menu;
            if (c == 'h' || c == 'H') return Next::Back;
            if (c == ';') line = drawHelpScreen(line - 1);
            if (c == '.') line = drawHelpScreen(line + 1);
        }
        delay(10);
    }
}

Next browse() {
    auto& lcd = M5Cardputer.Display;
    int selected = 0, first = 0;
    while (true) {
        const std::vector<String> files = listFiles(FOLDER, ".wav");
        const int count = files.size();
        selected = max(0, min(selected, count - 1));
        first = max(0, max(min(first, selected), selected - VISIBLE + 1));

        CardputerWifi::buffered(0, 0, 240, 135, [&]() {
            auto& lcd = CardputerWifi::gfx();
            drawScreen(String(tr("MEMOS")) + "  " + String(count ? selected + 1 : 0) + "/" + String(count),
                       N_("P : play  D : delete  H : help"));
            if (!count) {
                lcd.setTextColor(DARKGREY);
                lcd.drawCentreString(tr("No memo yet"), 120, 60);
            }
            for (int row = 0; row < VISIBLE && first + row < count; row++) {
                const int index = first + row;
                const int y = 24 + row * ROW;
                String name = files[index];
                name.remove(name.length() - 4);
                File file = SD.open(memoPath(name), FILE_READ);
                const uint32_t size = file ? file.size() : 0;
                if (file) file.close();
                if (index == selected) lcd.fillRect(4, y, 232, 17, color());
                lcd.setTextColor(index == selected ? BLACK : WHITE);
                lcd.drawString(plainText(name).substring(0, MAX_NAME), 10, y + 1);
                lcd.drawRightString(duration(size > HEADER ? (size - HEADER) / (RATE * 2) : 0), 230,
                                    y + 1);
            }
        });

        bool redraw = false;
        while (!redraw) {
            const CardputerWifi::Keys keys = CardputerWifi::readKeys();
            if (keys.del) return Next::Back;
            for (char c : keys.word) {
                if (isEscape(c)) return Next::Menu;
                String name;
                if (count) {
                    name = files[selected];
                    name.remove(name.length() - 4);
                }
                if (c == 'h' || c == 'H') {
                    if (help() == Next::Menu) return Next::Menu;
                } else if (!count) {
                    continue;
                } else if (c == ';') {
                    selected = (selected + count - 1) % count;
                } else if (c == '.') {
                    selected = (selected + 1) % count;
                } else if (c == 'p' || c == 'P') {
                    if (play(name) == Next::Menu) return Next::Menu;
                } else if (c == 'd' || c == 'D') {
                    if (confirm(N_("Delete this memo?"), plainText(name)) &&
                        !SD.remove(memoPath(name))) {
                        message(N_("Cannot delete the file"));
                    }
                } else {
                    continue;
                }
                redraw = true;
                break;
            }
            delay(10);
        }
    }
}

void drawHome() {
    auto& lcd = M5Cardputer.Display;
    drawScreen(N_("VOICE MEMO"), "");
    lcd.drawRightString(tr("H : Help"), 232, 119);  // a droite : le gain est a gauche
    lcd.fillCircle(60, 52, 9, color());
    lcd.setTextColor(WHITE);
    lcd.drawString(tr("R : Record"), 84, 44);
    for (int i = 0; i < 3; i++) lcd.fillRect(52, 78 + i * 7, 17, 3, color());
    lcd.drawString(String(tr("L : List")) + " (" + String(listFiles(FOLDER, ".wav").size()) + ")", 84, 80);
    lcd.setTextColor(DARKGREY);
    lcd.drawString(String(tr("Mic")) + " : +" + String(micGainDb()) + " dB", 8, 119);
}

}  // namespace

void runVoiceMemo() {
    if (!CardputerWifi::beginSD()) {
        CardputerWifi::showAndWait("No SD card", "Insert a card");
        return;
    }
    setupAudio();  // lit aussi la couleur enregistree
    applySettings();
    std::unique_ptr<int16_t[]> memory(new (std::nothrow) int16_t[CHUNKS * CHUNK]);
    if (!memory) {
        CardputerWifi::showAndWait("Voice Memo", "Not enough memory");
        return;
    }
    audio = memory.get();

    bool redraw = true;
    while (true) {
        if (redraw) drawHome();
        redraw = false;
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        for (char c : keys.word) {
            if (isEscape(c)) return;
            if (c == 'r' || c == 'R') {
                record();
            } else if (c == 'l' || c == 'L') {
                if (browse() == Next::Menu) return;
            } else if (c == 'h' || c == 'H') {
                if (help() == Next::Menu) return;
            } else if (c == ';' || c == '.') {
                stepMicGain(c == ';');
            } else {
                continue;
            }
            redraw = true;
            break;
        }
        delay(10);
    }
}
