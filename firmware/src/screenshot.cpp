// Le bouton est surveille par un minuteur, pour ne pas manquer un appui bref. L'image, elle, est lue
// et ecrite depuis la boucle principale : l'ecran ne supporte pas deux taches a la fois.
#include "screenshot.h"

#include "pilot.h"
#include "seriallink.h"

#include <CardputerWifi.h>
#include <M5Cardputer.h>
#include <SD.h>
#include <atomic>
#include <driver/gpio.h>
#include <esp_timer.h>

namespace Screenshot {
namespace {

constexpr gpio_num_t BUTTON = GPIO_NUM_0;
constexpr uint32_t STALE_MS = 2000;  // appui trop ancien : l'ecran a surement change
constexpr int WIDTH = 240, HEIGHT = 135;
const char* const FOLDER = "/zab/screenshot";

std::atomic<uint32_t> asked{0};  // instant de l'appui, 0 : aucun
bool allowed = true;
int number = 1;
// lectures basses de suite : deux pour ignorer les rebonds, 3 tant que l'appui deja compte dure
std::atomic<int> low{0};

void watch(void*) {
    if (gpio_get_level(BUTTON)) low = 0;
    else if (low < 3 && ++low == 2) asked = millis() | 1;
}

bool save() {
    if (SD.cardType() == CARD_NONE && !CardputerWifi::beginSD()) return false;
    SD.mkdir("/zab");
    SD.mkdir(FOLDER);
    char path[40];
    do {
        snprintf(path, sizeof(path), "%s/shot-%04d.bmp", FOLDER, number++);
    } while (SD.exists(path));

    // BMP 24 bits : lignes de bas en haut, 720 octets chacune (multiple de 4)
    constexpr uint32_t PIXELS = WIDTH * HEIGHT * 3;
    uint8_t header[54] = {'B', 'M'};
    auto put = [&](int at, uint32_t value) { memcpy(header + at, &value, 4); };
    put(2, sizeof(header) + PIXELS);
    put(10, sizeof(header));
    put(14, 40);
    put(18, WIDTH);
    put(22, HEIGHT);
    put(26, 1 | 24 << 16);  // un plan, 24 bits
    put(34, PIXELS);

    File file = SD.open(path, FILE_WRITE);
    if (!file) return false;
    bool done = file.write(header, sizeof(header)) == sizeof(header);
    static lgfx::rgb888_t line[WIDTH];  // en memoire dans l'ordre bleu, vert, rouge, comme en BMP
    for (int y = HEIGHT - 1; done && y >= 0; y--) {
        M5Cardputer.Display.readRect(0, y, WIDTH, 1, line);
        done = file.write(reinterpret_cast<const uint8_t*>(line), sizeof(line)) == sizeof(line);
    }
    file.close();
    if (!done) SD.remove(path);
    else Serial.printf("screenshot: %s\n", path);
    return done;
}

// Le retroeclairage clignote : une fois c'est enregistre, trois fois c'est rate. Rien n'est dessine,
// pour ne pas abimer l'ecran de l'appli.
void blink(int times) {
    const uint8_t lit = M5Cardputer.Display.getBrightness();
    for (int i = 0; i < times; i++) {
        M5Cardputer.Display.setBrightness(0);
        delay(80);
        M5Cardputer.Display.setBrightness(lit);
        delay(80);
    }
}

}  // namespace

void begin() {
    pinMode(BUTTON, INPUT_PULLUP);
    esp_timer_create_args_t args = {};
    args.callback = watch;
    args.name = "g0";
    args.skip_unhandled_events = true;  // pas de rattrapage apres une veille
    esp_timer_handle_t timer;
    if (esp_timer_create(&args, &timer) == ESP_OK) esp_timer_start_periodic(timer, 10000);
}

void poll() {
#if ZAB_CAPTURE
    SerialLink::poll();  // le PC pilote aussi depuis les applis
#endif
    const uint32_t at = asked.exchange(0);
    if (!at || !allowed || millis() - at > STALE_MS) return;
    blink(save() ? 1 : 3);
}

void enable(bool allow) { allowed = allow; }

bool enabled() { return allowed; }

void forget() {
    low = 3;
    asked = 0;
}

}  // namespace Screenshot
