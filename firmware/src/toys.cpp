// Jouet sonore : la boite a meuh (canard, cochon) qu'on pivote.
// Les cris sont des WAV de /zab/moobox.
#include <SD.h>
#include "fonts_latin.h"
#include "i18n.h"
#include <math.h>
#include <memory>

#include "apps.h"
#include "game.h"
#include "player.h"
#include "storage.h"
#include "wav.h"
#include "widgets.h"

using namespace Game;

namespace {

const char* const ANIMALS[] = {N_("Cow"), N_("Duck"), N_("Pig")};
const char* const FILES[] = {"cow", "duck", "pig"};

void drawAnimal(int animal, bool shouting) {
    auto& lcd = M5Cardputer.Display;
    lcd.fillRect(0, 22, 240, 96, BLACK);
    lcd.setFont(&Fonts::bold24);
    lcd.setTextColor(shouting ? WHITE : Player::color());
    static const char* const CRIES[] = {N_("Moooo !"), N_("Quack !"), N_("Oink !")};
    lcd.drawCentreString(tr(shouting ? CRIES[animal] : ANIMALS[animal]), 120, 48);
    lcd.setFont(&Fonts::small);
}

}  // namespace

void runMooBox() {
    Widgets::openApp();
    constexpr int CHUNK = 2048, CHANNEL = 2;
    std::unique_ptr<int16_t[]> blocks(new (std::nothrow) int16_t[CHUNK * 3]);
    if (!blocks) return noMemory("Moo Box");
    auto& lcd = M5Cardputer.Display;
    lcd.fillScreen(BLACK);
    Widgets::drawHeader("MOO BOX", "");
    lcd.setTextColor(DARKGREY);
    lcd.drawCentreString(tr("Turn it left or right    < >"), 120, 119);
    int animal = 0, slot = 0;
    drawAnimal(animal, false);
    bool upright = false, shouting = false;
    File file;
    Wave wave;
    uint32_t sent = 0;
    auto silence = [&]() {
        M5Cardputer.Speaker.stop(CHANNEL);
        while (M5Cardputer.Speaker.isPlaying(CHANNEL)) delay(1);
        if (file) file.close();
    };
    for (;;) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (leaving(keys)) break;
        bool play = keys.enter;
        for (char c : keys.word) {
            if (c == ',' || c == '/') {
                silence();
                shouting = false;
                animal = (animal + (c == '/' ? 1 : 2)) % 3;
                drawAnimal(animal, false);
            }
            if (c == ' ') play = true;
        }
        float ax, ay, az;
        M5.Imu.update();
        if (M5.Imu.getAccel(&ax, &ay, &az)) {
            // Ecran face a soi, on le pivote d'un quart de tour : il crie. Il faut le redresser avant de recommencer
            if (fabsf(ax) < 0.35f) upright = true;
            else if (upright && fabsf(ax) > 0.8f) {
                upright = false;
                play = true;
            }
        }
        if (play) {
            silence();
            // Les sons sont des WAV de la carte : on peut les remplacer par les siens
            const String path = String(ZAB_MOOBOX) + "/" + FILES[animal] + ".wav";
            file = SD.open(path, FILE_READ);
            sent = 0;
            if (file && readWave(file, wave) && file.seek(wave.start)) {
                drawAnimal(animal, true);
                shouting = true;
            } else {
                if (file) file.close();
                drawAnimal(animal, false);
                lcd.setTextColor(DARKGREY);
                lcd.drawCentreString(String(tr("No file")) + " : " + path, 120, 96);
            }
        }
        if (file && M5Cardputer.Speaker.isPlaying(CHANNEL) < 2) {
            int16_t* block = blocks.get() + slot * CHUNK;
            const int bytes = sent < wave.size ? file.read(reinterpret_cast<uint8_t*>(block),
                                                           min(uint32_t(CHUNK * 2), wave.size - sent))
                                               : 0;
            if (bytes < 2) {
                file.close();  // le haut-parleur finit ses blocs
            } else {
                M5Cardputer.Speaker.playRaw(block, bytes / 2, wave.rate, wave.stereo, 1, CHANNEL);
                sent += bytes;
                slot = (slot + 1) % 3;
            }
        }
        if (shouting && !file && !M5Cardputer.Speaker.isPlaying(CHANNEL)) {
            drawAnimal(animal, false);
            shouting = false;
        }
        delay(10);
    }
    silence();
}

