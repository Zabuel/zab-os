// Lecteur de musique (MP3, FLAC et MIDI) d'un dossier de la carte SD. Comme la radio, le decodage tourne
// dans sa propre tache ; l'interface lui parle par des variables atomiques.
#include <M5Cardputer.h>
#include <CardputerWifi.h>
#include <CardputerWifiUI.h>

#include <AudioFileSourceSD.h>
#include <AudioGeneratorFLAC.h>
#include <AudioGeneratorMP3.h>
#include <atomic>
#include <memory>

#include "apps.h"
#include "i18n.h"
#include "browser.h"
#include "config.h"
#include "player.h"
#include "storage.h"
#include "synth.h"

namespace {

using namespace Player;

constexpr const char* EXTENSIONS = ".mp3 .flac .mid .midi";
constexpr int CODEC_BUFFER = AudioGeneratorMP3::preAllocSize();
constexpr int SEEK_SECONDS = 10;

enum class Repeat { One, All, None };
enum class State { Loading, Playing, Stopped, Error };

// Modifies seulement quand la tache audio est arretee
String folder = "/";
std::vector<String> files;
String soundfont;  // pour les MIDI

Repeat repeat = Repeat::All;
std::atomic<int> current{0};
std::atomic<uint32_t> generation{0};  // change a chaque demande
std::atomic<bool> stopRequested{false};
std::atomic<bool> paused{false};
std::atomic<int> seekSteps{0};      // sauts demandes, en pas de SEEK_SECONDS
std::atomic<bool> taskDone{true};
std::atomic<bool> finished{false};  // le morceau est alle au bout
std::atomic<bool> halted{false};    // fin du dossier : on attend une touche
std::atomic<int> progress{0};       // pourcentage du fichier
std::atomic<uint32_t> resumeAt{0};  // ou reprendre apres l'explorateur
std::atomic<State> state{State::Stopped};
std::atomic<const char*> errorText{""};

// ---------------------------------------------------------------- tache audio

bool interrupted(uint32_t mine) {
    return stopRequested || generation != mine;
}

// Saute l'etiquette ID3v2 (titre, pochette...) placee avant le son
uint32_t skipTag(AudioFileSourceSD& file) {
    uint8_t h[10];
    uint32_t start = 0;
    if (file.read(h, 10) == 10 && h[0] == 'I' && h[1] == 'D' && h[2] == '3') {
        start = 10 + (uint32_t(h[6] & 0x7F) << 21 | uint32_t(h[7] & 0x7F) << 14 |
                      uint32_t(h[8] & 0x7F) << 7 | (h[9] & 0x7F));
        if (h[5] & 0x10) start += 10;
    }
    file.seek(start, SEEK_SET);
    return start;
}

bool isFlac(const String& name) {
    String lower = name;
    lower.toLowerCase();
    return lower.endsWith(".flac");
}

// Parcourt les blocs d'en-tete d'un FLAC : "start" passe au debut du son, et le
// resultat est le nombre d'octets par seconde, d'apres la duree annoncee
uint32_t flacByteRate(AudioFileSourceSD& file, uint32_t& start) {
    const uint32_t tagEnd = start;
    uint32_t at = tagEnd + 4, rate = 0;
    uint64_t samples = 0;
    uint8_t h[4], info[18];
    for (int block = 0; block < 64; block++) {
        file.seek(at, SEEK_SET);
        if (file.read(h, 4) != 4) break;
        const uint32_t length = uint32_t(h[1]) << 16 | uint32_t(h[2]) << 8 | h[3];
        if ((h[0] & 0x7F) == 0 && file.read(info, sizeof(info)) == sizeof(info)) {  // STREAMINFO
            rate = uint32_t(info[10]) << 12 | uint32_t(info[11]) << 4 | info[12] >> 4;
            samples = uint64_t(info[13] & 0x0F) << 32 | uint32_t(info[14]) << 24 |
                      uint32_t(info[15]) << 16 | uint32_t(info[16]) << 8 | info[17];
        }
        at += 4 + length;
        if (h[0] & 0x80) {  // dernier bloc : le son suit
            start = at;
            break;
        }
    }
    file.seek(tagEnd, SEEK_SET);
    if (!rate || !samples || start == tagEnd) return 100000;
    return uint64_t(file.getSize() - start) * rate / samples;
}

// Octets par seconde, pour avancer et reculer : debit de la premiere trame, ou
// moyenne donnee par l'en-tete Xing des fichiers a debit variable
uint32_t byteRate(AudioFileSourceSD& file, uint32_t start) {
    static const uint16_t KBPS1[] = {0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 0};
    static const uint16_t KBPS2[] = {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0};
    static const uint32_t RATES[] = {44100, 48000, 32000, 0};
    uint8_t data[512];
    file.seek(start, SEEK_SET);
    const int size = file.read(data, sizeof(data));
    file.seek(start, SEEK_SET);

    for (int i = 0; i + 4 <= size; i++) {
        const uint8_t* h = data + i;
        const int version = h[1] >> 3 & 3;  // 3 : MPEG1, 2 : MPEG2, 0 : MPEG2.5
        if (h[0] != 0xFF || (h[1] & 0xE6) != 0xE2 || version == 1) continue;
        const bool first = version == 3;
        const uint32_t kbps = (first ? KBPS1 : KBPS2)[h[2] >> 4];
        const uint32_t rate = RATES[h[2] >> 2 & 3] >> (first ? 0 : version == 2 ? 1 : 2);
        if (!kbps || !rate) continue;

        const bool mono = h[3] >> 6 == 3;
        const int xing = i + (first ? (mono ? 21 : 36) : (mono ? 13 : 21));
        if (xing + 12 <= size && (!memcmp(data + xing, "Xing", 4) || !memcmp(data + xing, "Info", 4)) &&
            (data[xing + 7] & 1)) {
            const uint32_t frames = uint32_t(data[xing + 8]) << 24 | uint32_t(data[xing + 9]) << 16 |
                                    uint32_t(data[xing + 10]) << 8 | data[xing + 11];
            const uint64_t samples = uint64_t(frames) * (first ? 1152 : 576);
            if (samples) return uint64_t(file.getSize() - start) * rate / samples;
        }
        return kbps * 125;
    }
    return 16000;  // 128 kb/s
}

bool isMidi(const String& name) {
    String lower = name;
    lower.toLowerCase();
    return lower.endsWith(".mid") || lower.endsWith(".midi");
}

void fail(const char* message) {
    errorText = message;
    state = State::Error;
}

// Un MIDI n'est qu'une partition : le son est calcule avec la soundfont. Les
// positions sont donc des durees (resumeAt en millisecondes).
void playMidi(uint32_t mine) {
    state = State::Loading;
    const uint32_t from = resumeAt.exchange(0);
    std::unique_ptr<MidiSynth> synth(new (std::nothrow) MidiSynth());
    const char* error = synth ? synth->open(joinPath(folder, files[current]), soundfont) : N_("Not enough memory");
    if (error) {
        fail(error);
        return;
    }
    if (interrupted(mine)) {
        if (stopRequested) resumeAt = from;
        return;
    }
    Serial.printf("midi: %d cache blocks, heap %u\n", synth->cacheBlocks(), ESP.getFreeHeap());
    if (from) synth->seek(from / 1000.0);
    state = State::Playing;
    out.SetRate(MidiSynth::RATE);

    int16_t block[256];
    bool more = true;
    while (!interrupted(mine) && more) {
        const int steps = seekSteps.exchange(0);
        if (steps) synth->seek(synth->position() + steps * SEEK_SECONDS);
        const double duration = synth->duration();
        progress = duration > 0 ? min(100, int(synth->position() * 100 / duration)) : 0;
        if (paused) {
            out.expectGap();
            delay(10);
            continue;
        }
        more = synth->render(block, 256);
        for (int i = 0; i < 256; i++) {
            int16_t sample[2] = {block[i], block[i]};
            while (!out.ConsumeSample(sample)) {
            }
        }
        delay(1);  // le chien de garde de ce coeur doit pouvoir passer
    }
    if (stopRequested) resumeAt = uint32_t(synth->position() * 1000);
    out.stop();
    Serial.printf("midi: %u gaps\n", (unsigned)out.getGaps());
}

void playTrack(uint32_t mine) {
    if (isMidi(files[current])) {
        playMidi(mine);
        return;
    }
    AudioFileSourceSD file(joinPath(folder, files[current]).c_str());
    if (!file.isOpen() || !file.getSize()) {
        fail(N_("Cannot read this file"));
        return;
    }
    const bool flac = isFlac(files[current]);
    uint32_t start = skipTag(file);
    const uint32_t bytesPerSecond = flac ? flacByteRate(file, start) : byteRate(file, start);
    uint32_t from = resumeAt.exchange(0);

    // Le tampon MP3 n'est reserve que pour un MP3 : le FLAC a besoin de la memoire
    std::unique_ptr<uint8_t[]> memory;
    std::unique_ptr<AudioGenerator> decoder;
    if (flac) {
        decoder.reset(new AudioGeneratorFLAC());
    } else {
        memory.reset(new (std::nothrow) uint8_t[CODEC_BUFFER]);
        if (memory) decoder.reset(new AudioGeneratorMP3(memory.get(), CODEC_BUFFER));
    }
    // stop() sur un decodeur jamais demarre planterait
    if (!decoder || !decoder->begin(&file, &out)) {
        fail(N_("Cannot read this file"));
        return;
    }
    state = State::Playing;

    const uint32_t before = out.getFrames();
    while (!interrupted(mine) && decoder->isRunning()) {
        // Les sauts attendent les premiers sons : un FLAC doit d'abord lire
        // son en-tete
        if (out.getFrames() != before) {
            if (from) {
                file.seek(from, SEEK_SET);
                from = 0;
            }
            const int steps = seekSteps.exchange(0);
            if (steps) {
                // Le decodeur se recale tout seul sur la trame suivante
                const int64_t target =
                    int64_t(file.getPos()) + int64_t(steps) * SEEK_SECONDS * bytesPerSecond;
                file.seek(constrain(target, int64_t(start), int64_t(file.getSize())), SEEK_SET);
            }
        }
        progress = uint64_t(from ? from : file.getPos()) * 100 / file.getSize();
        if (paused) {
            out.expectGap();  // silence voulu
            delay(10);
            continue;
        }
        if (!decoder->loop()) break;
        delay(1);
    }
    // Arret demande : on note la position pour pouvoir reprendre
    if (stopRequested) resumeAt = from ? from : file.getPos();
    decoder->stop();
    out.stop();
    // Rien n'est sorti : fichier illisible, ou pas assez de memoire
    if (!interrupted(mine) && out.getFrames() == before) fail(N_("Cannot read this file"));
    Serial.printf("music: heap %u, stack margin %u\n", ESP.getFreeHeap(),
                  (unsigned)uxTaskGetStackHighWaterMark(nullptr));
}

void audioTask(void*) {
    uint32_t done = generation - 1;  // derniere demande traitee
    while (!stopRequested) {
        const uint32_t mine = generation;
        if (mine == done || halted) {
            delay(10);
            continue;
        }
        done = mine;
        progress = 0;
        playTrack(mine);
        if (!interrupted(mine)) finished = true;
    }
    taskDone = true;
    vTaskDelete(nullptr);
}

// ---------------------------------------------------------------- interface

String trackName() {
    String name = files[current];
    name.remove(name.lastIndexOf('.'));
    return plainText(name);
}

// Mode de repetition : une boucle de deux fleches (tout), la meme avec un "1"
// (le morceau), ou grisee et barree (aucune). En bas, entre le volume et l'aide.
void drawRepeatIcon() {
    constexpr int x = 136, y = 119;
    auto& lcd = M5Cardputer.Display;
    lcd.fillRect(x - 2, y - 3, 26, 19, BLACK);
    const uint16_t tint = repeat == Repeat::None ? DIM : WHITE;
    lcd.drawRoundRect(x, y + 2, 22, 10, 4, tint);
    // Fleche du haut vers la droite, fleche du bas vers la gauche
    lcd.fillRect(x + 12, y + 2, 4, 1, BLACK);
    lcd.fillTriangle(x + 12, y - 1, x + 12, y + 5, x + 16, y + 2, tint);
    lcd.fillRect(x + 6, y + 11, 4, 1, BLACK);
    lcd.fillTriangle(x + 9, y + 8, x + 9, y + 14, x + 5, y + 11, tint);
    if (repeat == Repeat::One) {
        lcd.drawFastVLine(x + 11, y + 4, 6, tint);
        lcd.drawPixel(x + 10, y + 5, tint);
    } else if (repeat == Repeat::None) {
        lcd.drawLine(x + 4, y + 13, x + 18, y, DARKGREY);
    }
}

// Avancement dans le morceau, a la place du trait sous l'en-tete
void drawProgress() {
    auto& lcd = CardputerWifi::gfx();
    const int width = progress * 240 / 100;
    lcd.fillRect(0, 20, width, 2, CYAN_UI);
    lcd.fillRect(width, 20, 240 - width, 2, DIM);
}

void paintHeader() {
    auto& lcd = CardputerWifi::gfx();
    lcd.fillRect(0, 0, 240, 19, BLACK);
    lcd.setTextColor(DARKGREY);
    String name = folder == "/" ? String("SD") : folder.substring(folder.lastIndexOf('/') + 1);
    lcd.drawString(plainText(name).substring(0, 10), 8, 2);
    lcd.drawRightString(String(current + 1) + "/" + String(files.size()), 184, 2);
    drawWifiIcon();
    drawProgress();
}

void drawHeader() {
    CardputerWifi::buffered(0, 0, 240, 22, paintHeader);
}

void drawScreen() {
    M5Cardputer.Display.fillScreen(BLACK);
    drawHeader();
    drawTitle(trackName());
    drawVolume();
    drawRepeatIcon();
    clearMiddle();
}

void select(int step) {
    const int count = files.size();
    current = (current + step + count) % count;
    resumeAt = 0;
    progress = 0;
    halted = false;
    finished = false;
    paused = false;
    seekSteps = 0;
    generation++;
    drawHeader();
    drawTitle(trackName());
    clearMiddle();
}

// Morceau termine (ou illisible) : la suite selon le mode de repetition
void advance(int& failures) {
    failures = state == State::Error ? failures + 1 : 0;
    const bool lastOne = current + 1 >= (int)files.size();
    const bool stop = failures >= (int)files.size() ||
                      (repeat == Repeat::None && lastOne) ||
                      (repeat == Repeat::One && failures);
    if (stop) {
        halted = true;
        if (state != State::Error) state = State::Stopped;
        return;
    }
    select(repeat == Repeat::One ? 0 : 1);
}

int drawHelpScreen(int first) {
    static const char* const LINES[] = {
        "L : Select a folder",
        "R : Repeat one / all / off",
        "P / Space : Play / Pause",
        "[ : Back 10 s",
        "] : Forward 10 s",
        "Left : Previous track",
        "Right : Next track",
        "Up / Down : Volume",
        "C : Visualizer color",
        "V : Visualizer style",
        "S : Soundfont (MIDI)",
        "Del : Return to player",
        "Esc : Return to menu",
    };
    return drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), first);
}

enum class Leave { Menu, Folder, Soundfont };

// Ce que l'utilisateur demande en quittant le lecteur
Leave loopUi() {
    uint32_t lastFrame = 0, lastProgress = 0, overlayUntil = 0, failedAt = 0;
    State shown = State::Playing;
    int failures = 0;
    bool help = false;  // la lecture continue sous l'aide
    bool redraw = true;
    bool wasPaused = false;
    int helpLine = 0;
    while (true) {
        CardputerWifi::Keys keys = CardputerWifi::readKeys();
        bool closeHelp = help && keys.del;
        for (char c : keys.word) {
            if (isEscape(c)) return Leave::Menu;
            if (c == 'l' || c == 'L') return Leave::Folder;
            if (c == 's' || c == 'S') return Leave::Soundfont;
            if (c == CardputerWifi::HELP_KEY) {
                if (help) {
                    closeHelp = true;
                } else {
                    help = true;
                    helpLine = drawHelpScreen(0);
                }
                break;
            }
            if (help) {
                if (c == ';') helpLine = drawHelpScreen(helpLine - 1);
                if (c == '.') helpLine = drawHelpScreen(helpLine + 1);
                continue;
            }
            if (c == ',' || c == '/') {
                failures = 0;
                select(c == ',' ? -1 : 1);
                redraw = true;
            } else if (isPause(c)) {
                if (halted) {
                    failures = 0;
                    select(0);  // fin du dossier : rejoue le morceau
                    redraw = true;
                } else {
                    paused = !paused;
                }
            } else if (c == '[' || c == '{' || c == ']' || c == '}') {
                if (!halted) seekSteps += c == '[' || c == '{' ? -1 : 1;
            } else if (c == 'r' || c == 'R') {
                repeat = Repeat((int(repeat) + 1) % 3);
                Config::set("mp3Repeat", int(repeat));
                drawRepeatIcon();
            } else if (const uint32_t overlay = handleCommonKey(c)) {
                if (overlay > 1) overlayUntil = millis() + overlay;
            }
        }
        if (closeHelp) {
            help = false;
            redraw = true;
            overlayUntil = 0;
            drawScreen();
        }

        const uint32_t now = millis();
        // Un fichier illisible reste affiche un instant avant de passer au suivant
        if (finished) {
            if (state == State::Error && !failedAt) failedAt = now;
            if (!failedAt || now - failedAt > 1500) {
                finished = false;
                failedAt = 0;
                if (help) {
                    // select() dessine le lecteur : l'aide est reaffichee apres
                    advance(failures);
                    helpLine = drawHelpScreen(helpLine);
                } else {
                    advance(failures);
                    redraw = true;
                }
            }
        } else {
            failedAt = 0;
        }

        if (!help) {
            if (overlayUntil && now >= overlayUntil) {
                overlayUntil = 0;
                redraw = true;
            }
            const State actual = state;
            if (!overlayUntil && now - lastFrame >= 20) {
                lastFrame = now;
                if (redraw || actual != shown || paused != wasPaused) {
                    redraw = false;
                    wasPaused = paused;
                    shown = actual;
                    clearMiddle();
                    if (actual == State::Error) drawMessage(errorText.load(), RED);
                    if (actual == State::Loading) drawMessage(tr("Loading..."), DARKGREY);
                    if (actual == State::Stopped) drawMessage(tr("End of folder"), DARKGREY);
                    if (actual == State::Playing && wasPaused) drawMessage(tr("Paused"), AMBER);
                }
                if (actual == State::Playing && !wasPaused) updateVisualizer();
            }
            if (now - lastProgress > 500) {
                lastProgress = now;
                drawProgress();
            }
        }
        delay(5);
    }
}

void stopAudio() {
    stopRequested = true;
    while (!taskDone) delay(10);
}

bool startAudio() {
    stopRequested = false;
    taskDone = false;
    finished = false;
    generation++;
    if (xTaskCreatePinnedToCore(audioTask, "music", 12288, nullptr, 2, nullptr,
                                PRO_CPU_NUM) == pdPASS) {
        return true;
    }
    taskDone = true;
    CardputerWifi::showAndWait("Music Player", N_("Not enough memory"));
    return false;
}

// Charge le dossier et le garde d'un demarrage a l'autre
void useFolder(const String& path) {
    folder = path;
    files = listFiles(folder, EXTENSIONS);
    current = 0;
    resumeAt = 0;
    progress = 0;
    halted = false;
    Config::set("mp3Folder", folder);
}

}  // namespace

void runMusicPlayer() {
    if (!CardputerWifi::beginSD()) {
        CardputerWifi::showAndWait("No SD card", "Insert a card");
        return;
    }
    const String saved = Config::getString("mp3Folder", "/");
    soundfont = Config::getString("soundfont", "");
    repeat = Repeat(abs(Config::getInt("mp3Repeat", int(Repeat::All))) % 3);

    // Meme dossier qu'avant : on reprend sur le meme morceau s'il existe encore
    const String playing = saved == folder && current < (int)files.size() ? files[current] : String();
    useFolder(saved);
    for (size_t i = 0; i < files.size(); i++) {
        if (files[i] == playing) current = i;
    }
    if (files.empty()) {
        String chosen = folder;
        if (pickFolder(chosen, EXTENSIONS) != Pick::Folder) return;
        useFolder(chosen);
        if (files.empty()) return;
    }

    setupAudio();
    applySettings();
    paused = false;
    seekSteps = 0;

    while (true) {
        drawScreen();
        if (!startAudio()) break;
        const Leave leave = loopUi();
        stopAudio();  // libere aussi la soundfont chargee
        if (leave == Leave::Menu) break;

        if (leave == Leave::Soundfont) {
            String path = MidiSynth::soundfont(soundfont);
            if (path.isEmpty()) path = ZAB_SOUNDFONT "/";
            const Pick pick = pickFile(path, ".sf2");
            if (pick == Pick::Menu) break;
            // Le morceau reprend ou il en etait, avec la nouvelle soundfont
            if (pick == Pick::File) {
                soundfont = path;
                Config::set("soundfont", soundfont);
            }
            continue;
        }

        String chosen = folder;
        const Pick pick = pickFolder(chosen, EXTENSIONS);
        if (pick == Pick::Menu) break;
        // Annulation : le morceau reprend ou il en etait
        if (pick == Pick::Folder && chosen != folder) {
            useFolder(chosen);
            if (files.empty()) break;
        }
    }
}
