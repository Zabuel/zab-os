// Web radio. Le decodage tourne dans sa propre tache ; l'interface ne lui parle
// que par les variables atomiques ci-dessous.
#include <M5Cardputer.h>
#include <CardputerWifiUI.h>

#include <AudioFileSourceBuffer.h>
#include <AudioFileSourceICYStream.h>
#include <AudioGeneratorAAC.h>
#include <AudioGeneratorMP3.h>
#include <atomic>

#include "apps.h"
#include "i18n.h"
#include "config.h"
#include "player.h"
#include "stations.h"

namespace {

using namespace Player;

// Le tampon prend ce que la memoire permet, en gardant une reserve pour le
// reseau et la tache audio
constexpr int BUFFER_SIZES[] = {128, 112, 96, 80, 64, 48, 32};  // Ko
constexpr uint32_t HEAP_RESERVE = 70 * 1024;
// Un flux en direct arrive a la vitesse de lecture : la reserve contre les
// trous du wifi est ce qu'on charge avant de jouer (64 Ko = 4 s a 128 kb/s)
constexpr int MAX_PREFILL = 64 * 1024;
constexpr int AAC_PREFILL = 32 * 1024;  // 4 s a 64 kb/s
constexpr int LOW_LEVEL = 2 * 1024;
constexpr uint32_t FILL_TIMEOUT_MS = 10000;
constexpr int AAC_BUFFER = 28 * 1024;  // sans SBR : 26 Ko necessaires
constexpr int CODEC_BUFFER = AudioGeneratorMP3::preAllocSize() > AAC_BUFFER
                                 ? AudioGeneratorMP3::preAllocSize()
                                 : AAC_BUFFER;

enum class State { Connecting, Buffering, Playing, Error };

// Modifiees seulement quand la tache audio est arretee
std::vector<Station> stations;
String listName;
void* streamMemory = nullptr;
void* codecMemory = nullptr;
int streamSize = 0;
int prefill = 0;
std::atomic<int> bufferPercent{0};  // par rapport a la reserve visee
std::atomic<int> kbps{0};           // debit reellement lu par le decodeur
std::atomic<uint32_t> cuts{0};      // nombre de fois ou le tampon s'est vide

std::atomic<int> current{0};          // station demandee
std::atomic<uint32_t> generation{0};  // change a chaque demande
std::atomic<bool> stopRequested{false};
std::atomic<bool> paused{false};
std::atomic<bool> taskDone{true};
std::atomic<State> state{State::Connecting};

// ---------------------------------------------------------------- tache audio

struct Stream {
    AudioFileSourceICYStream* source = nullptr;
    AudioFileSourceBuffer* buffer = nullptr;
    AudioGenerator* decoder = nullptr;

    void close() {
        if (decoder) {
            decoder->stop();
            delete decoder;
            decoder = nullptr;
        }
        if (buffer) {
            buffer->close();
            delete buffer;
            buffer = nullptr;
        }
        if (source) {
            source->close();
            delete source;
            source = nullptr;
        }
        out.stop();
    }
};

bool interrupted(uint32_t mine) {
    return stopRequested || generation != mine;
}

bool wait(uint32_t mine, uint32_t ms) {
    const uint32_t start = millis();
    while (millis() - start < ms) {
        if (interrupted(mine)) return false;
        delay(10);
    }
    return true;
}

void measure(Stream& s) {
    bufferPercent = min(100, int(s.buffer->getFillLevel() * 100 / prefill));
}

// Charge la reserve. Renvoie false si une autre demande est arrivee ou si le
// flux ne donne plus rien.
bool fill(Stream& s, uint32_t mine) {
    state = State::Buffering;
    const uint32_t start = millis();
    while (s.buffer->getFillLevel() < (uint32_t)prefill &&
           millis() - start < FILL_TIMEOUT_MS) {
        if (interrupted(mine)) return false;
        s.buffer->loop();
        measure(s);
        delay(1);
    }
    return s.buffer->getFillLevel() >= (uint32_t)LOW_LEVEL;
}

// AAC (ADTS) ou MP3 ? L'adresse ne le dit pas toujours (NRJ) : on le lit dans
// les donnees, en cherchant trois trames AAC qui se suivent
bool isAac(const uint8_t* data, size_t size) {
    for (size_t start = 0; start + 6 < size; start++) {
        size_t at = start;
        int frames = 0;
        while (frames < 3 && at + 6 < size && data[at] == 0xFF && (data[at + 1] & 0xF6) == 0xF0) {
            const size_t length = (data[at + 3] & 3) << 11 | data[at + 4] << 3 | data[at + 5] >> 5;
            if (length < 7) break;
            at += length;
            frames++;
        }
        if (frames == 3) return true;
    }
    return false;
}

// Joue la station jusqu'a une erreur ou une nouvelle demande
void play(Stream& s, const Station& station, uint32_t mine) {
    const String& url = station.url;
    bufferPercent = 0;
    kbps = 0;
    prefill = min(streamSize * 3 / 4, station.format == "mp3" || url.indexOf(".mp3") >= 0 ? MAX_PREFILL : AAC_PREFILL);
    s.source = new AudioFileSourceICYStream(url.c_str());
    if (!s.source->isOpen() || interrupted(mine)) return;
    s.buffer = new AudioFileSourceBuffer(s.source, streamMemory, streamSize);
    // La premiere lecture remplit le tampon d'un bloc : la declencher d'abord
    uint8_t dummy;
    s.buffer->read(&dummy, 0);
    if (!fill(s, mine)) return;
    // Rien n'a encore ete lu : la reserve commence au debut du tampon
    const bool aac =
        station.format == "aac" ||
        (station.format != "mp3" &&
         isAac(static_cast<const uint8_t*>(streamMemory), s.buffer->getFillLevel()));
    Serial.printf("radio: %s %s\n", aac ? "AAC" : "MP3", url.c_str());
    if (aac) s.decoder = new AudioGeneratorAAC(codecMemory, CODEC_BUFFER);
    else s.decoder = new AudioGeneratorMP3(codecMemory, CODEC_BUFFER);
    if (!s.decoder->begin(s.buffer, &out)) {
        // stop() sur un decodeur jamais demarre planterait
        delete s.decoder;
        s.decoder = nullptr;
        return;
    }
    state = State::Playing;

    // Debit : octets sortis du tampon sur une fenetre de 5 s
    auto consumed = [&s]() { return s.source->getPos() - s.buffer->getFillLevel(); };
    uint32_t windowStart = millis(), windowBytes = consumed();
    while (!interrupted(mine) && s.decoder->isRunning()) {
        if (s.buffer->getFillLevel() < (uint32_t)LOW_LEVEL) {
            cuts++;
            out.expectGap();  // deja compte comme coupure reseau
            if (!fill(s, mine)) return;
            state = State::Playing;
        }
        if (!s.decoder->loop()) return;
        measure(s);
        const uint32_t elapsed = millis() - windowStart;
        if (elapsed >= 5000) {
            const uint32_t bytes = consumed();
            kbps = (bytes - windowBytes) * 8 / elapsed;
            windowStart = millis();
            windowBytes = bytes;
        }
        delay(1);
    }
}

bool allocateStreamBuffer() {
    for (int kilobytes : BUFFER_SIZES) {
        streamMemory = malloc(kilobytes * 1024);
        if (streamMemory &&
            (kilobytes == 32 || ESP.getFreeHeap() >= HEAP_RESERVE)) {
            streamSize = kilobytes * 1024;
            return true;
        }
        free(streamMemory);
        streamMemory = nullptr;
    }
    return false;
}

void audioTask(void*) {
    Stream stream;
    while (!stopRequested) {
        if (paused) {
            delay(20);
            continue;
        }
        const uint32_t mine = generation;
        state = State::Connecting;
        // Petite attente : des appuis rapides n'ouvrent pas chaque flux
        if (!wait(mine, 300)) continue;
        play(stream, stations[current], mine);
        stream.close();
        if (!interrupted(mine)) {
            state = State::Error;  // on reste sur la station et on reessaie
            wait(mine, 4000);
        }
        Serial.printf("radio: heap %u, max block %u, stack margin %u\n", ESP.getFreeHeap(),
                      ESP.getMaxAllocHeap(), (unsigned)uxTaskGetStackHighWaterMark(nullptr));
    }
    taskDone = true;
    vTaskDelete(nullptr);
}

// ---------------------------------------------------------------- interface

// Jauge du tampon, a la place du trait sous l'en-tete
void drawGauge() {
    auto& lcd = CardputerWifi::gfx();
    const int width = bufferPercent * 240 / 100;
    lcd.fillRect(0, 20, width, 2, bufferPercent < 25 ? RED : CYAN_UI);
    lcd.fillRect(width, 20, 240 - width, 2, DIM);
}

void paintHeader() {
    auto& lcd = CardputerWifi::gfx();
    lcd.fillRect(0, 0, 240, 19, BLACK);
    lcd.setTextColor(DARKGREY);
    String title = cut(listName, 10);
    title.toUpperCase();
    lcd.drawString(title, 8, 2);
    if (kbps) lcd.drawCentreString(String((int)kbps) + " kb/s", 118, 2);
    lcd.drawRightString(String(current + 1) + "/" + String(stations.size()), 184, 2);
    drawWifiIcon();
    drawGauge();
}

void drawHeader() {
    CardputerWifi::buffered(0, 0, 240, 22, paintHeader);
}

void drawStation() {
    drawHeader();
    drawTitle(stations[current].name);
}

void paintInfo() {
    auto& lcd = CardputerWifi::gfx();
    const int x = CardputerWifi::dx(), y = CardputerWifi::dy();
    lcd.fillRect(30 + x, 62 + y, 180, 50, BLACK);
    lcd.drawRect(30 + x, 62 + y, 180, 50, DARKGREY);
    lcd.setTextColor(WHITE);
    lcd.drawString(String((int)kbps) + "k " + String(out.getRate() / 1000) + "kHz buf " + String((int)bufferPercent) + "% " +
                       String(streamSize / 1024) + "K",
                   36 + x, 64 + y);
    lcd.drawString(String(tr("Net cuts")) + " " + String((unsigned)cuts) + "  " + tr("gaps") + " " +
                       String((unsigned)out.getGaps()),
                   36 + x, 79 + y);
    lcd.drawString(String(tr("Signal")) + " : " + String(WiFi.RSSI()) + " dBm", 36 + x, 94 + y);
}

void drawInfo() {
    CardputerWifi::buffered(30, 62, 180, 50, paintInfo);
}

void select(int step) {
    const int count = stations.size();
    current = (current + step + count) % count;
    paused = false;
    generation++;
    drawStation();
    clearMiddle();
}

// Un direct ne se met pas en attente : on ferme le flux, puis on le rouvre
void togglePause() {
    paused = !paused;
    kbps = 0;
    bufferPercent = 0;
    generation++;
}

int drawHelpScreen(int first) {
    static const char* const LINES[] = {
        "L : Select a list",
        "P / Space : Play / Pause",
        "Left : Previous radio",
        "Right : Next radio",
        "Up / Down : Volume",
        "C : Visualizer color",
        "V : Visualizer style",
        "W : Select a Wi-Fi",
        "Del : Return to player",
        "Esc : Return to menu",
    };
    return drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), first);
}

// Ce que demande l'ecran de lecture
enum class Next { Menu, List, Wifi };

Next loopUi() {
    uint32_t lastFrame = 0, lastHeader = millis(), lastGauge = 0, overlayUntil = 0;
    State shown = State::Connecting;
    uint32_t seen = 0;  // derniere demande affichee
    bool redraw = true;
    bool help = false;  // la radio continue sous l'aide
    int helpLine = 0;
    while (true) {
        CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (help) {
            bool close = keys.del;
            for (char c : keys.word) {
                if (isEscape(c)) return Next::Menu;
                if (c == 'l' || c == 'L') return Next::List;
                if (c == 'w' || c == 'W') return Next::Wifi;
                if (c == CardputerWifi::HELP_KEY) close = true;
                if (c == ';') helpLine = drawHelpScreen(helpLine - 1);
                if (c == '.') helpLine = drawHelpScreen(helpLine + 1);
            }
            if (close) {
                help = false;
                redraw = true;
                overlayUntil = 0;
                M5Cardputer.Display.fillScreen(BLACK);
                drawStation();
                drawVolume();
            }
            delay(10);
            continue;
        }
        for (char c : keys.word) {
            if (isEscape(c)) return Next::Menu;
            if (c == CardputerWifi::HELP_KEY) {
                help = true;
                helpLine = drawHelpScreen(0);
                break;
            }
            if (c == ',') {
                select(-1);
            } else if (c == '/') {
                select(1);
            } else if (c == 'l' || c == 'L') {
                return Next::List;
            } else if (c == 'w' || c == 'W') {
                return Next::Wifi;
            } else if (isPause(c)) {
                togglePause();
            } else if (c == 'i' || c == 'I') {
                overlayUntil = millis() + 3000;
                drawInfo();
            } else if (const uint32_t overlay = handleCommonKey(c)) {
                if (overlay > 1) overlayUntil = millis() + overlay;
            }
        }

        if (help) continue;  // rien ne doit redessiner par-dessus
        const uint32_t now = millis();
        if (overlayUntil && now >= overlayUntil) {
            overlayUntil = 0;
            redraw = true;
        }
        const State actual = state;
        if (!overlayUntil && now - lastFrame >= 20) {
            lastFrame = now;
            if (redraw || actual != shown || seen != generation) {
                redraw = false;
                shown = actual;
                seen = generation;
                clearMiddle();
                if (paused) {
                    drawMessage(tr("Paused"), AMBER);
                } else if (actual == State::Connecting) {
                    drawMessage(tr("Connecting..."), DARKGREY);
                } else if (actual == State::Error) {
                    drawMessage(tr("Stream unavailable"), RED);
                }
            }
            if (!paused && actual == State::Playing) updateVisualizer();
            if (!paused && actual == State::Buffering) {
                drawMessage(String(tr("Buffering")) + " " + String((int)bufferPercent) + "%", DARKGREY);
            }
        }
        if (now - lastGauge > 500) {
            lastGauge = now;
            drawGauge();
        }
        if (now - lastHeader > 5000) {
            lastHeader = now;
            Serial.printf("radio: buffer %d%% of %d KB, dropouts %u, audio gaps %u, %d kb/s, signal %d dBm, heap %u\n",
                          (int)bufferPercent, streamSize / 1024, (unsigned)cuts,
                          (unsigned)out.getGaps(), (int)kbps,
                          WiFi.RSSI(), ESP.getFreeHeap());
            drawHeader();
        }
        delay(5);
    }
}

// La tache libere elle-meme son flux avant de s'arreter
void stopAudio() {
    auto& lcd = M5Cardputer.Display;
    stopRequested = true;
    lcd.setTextColor(DARKGREY);
    lcd.fillRect(0, 116, 240, 19, BLACK);
    lcd.drawString(tr("Stopping..."), 8, 119);
    while (!taskDone) delay(10);
}

bool startAudio() {
    stopRequested = false;
    taskDone = false;
    generation++;
    if (xTaskCreatePinnedToCore(audioTask, "radio", 8192, nullptr, 2, nullptr,
                                PRO_CPU_NUM) == pdPASS) {
        return true;
    }
    taskDone = true;
    CardputerWifi::showAndWait("Web Radio", "Not enough memory");
    return false;
}

// La liste choisie est gardee d'un demarrage a l'autre
void useList(const String& name) {
    listName = name;
    stations = loadStations(name);
    current = 0;
    paused = false;
    Config::set("radioList", name);
}

int indexOf(const std::vector<String>& lists, const String& name) {
    for (size_t i = 0; i < lists.size(); i++) {
        if (lists[i] == name) return i;
    }
    return -1;
}

void chooseList() {
    const std::vector<String> lists = stationLists();
    const int choice = CardputerWifi::selectFromList(
        "Station lists", lists, std::max(0, indexOf(lists, listName)));
    if (choice >= 0 && lists[choice] != listName) useList(lists[choice]);
}

// Liste deja en cours, sinon la derniere choisie, sinon "france"
void loadCurrentList() {
    const std::vector<String> lists = stationLists();
    String wanted = listName;
    if (wanted.isEmpty()) {
        wanted = Config::getString("radioList", "france");
    }
    if (indexOf(lists, wanted) < 0) wanted = lists[0];
    if (wanted != listName) {
        useList(wanted);
    } else {
        stations = loadStations(wanted);  // le fichier a pu changer
        if (current >= (int)stations.size()) current = 0;
    }
}

}  // namespace

void runWebRadio() {
    auto& lcd = M5Cardputer.Display;

    paused = false;
    loadCurrentList();

    codecMemory = malloc(CODEC_BUFFER);
    if (!codecMemory || !allocateStreamBuffer()) {
        free(codecMemory);
        CardputerWifi::showAndWait("Web Radio", "Not enough memory");
        return;
    }
    setupAudio();

    bool again = true;
    while (again) {
        lcd.fillScreen(BLACK);
        drawStation();
        drawVolume();
        clearMiddle();
        applySettings();
        if (!startAudio()) break;
        const Next next = loopUi();
        stopAudio();
        again = next != Next::Menu;
        if (again) {
            CardputerWifi::clearEscape();
            if (next == Next::List) chooseList();
            else chooseWifi();
            again = !CardputerWifi::escaped();  // Esc : menu principal
        }
    }
    free(streamMemory);
    free(codecMemory);
}
