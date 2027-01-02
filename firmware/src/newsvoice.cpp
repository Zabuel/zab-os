// Lecture d'un article par Pixel : voir newsvoice.h. Le protocole est celui des longues reponses de
// l'assistant : « /say » renvoie le premier morceau et X-More, puis « next identifiant numero ».
#include "newsvoice.h"

#include <HTTPClient.h>
#include <M5Cardputer.h>
#include <SD.h>
#include <new>

#include "i18n.h"
#include "pclink.h"
#include "storage.h"
#include "wav.h"

namespace NewsVoice {

namespace {

constexpr int BLOCK = 2048, BLOCKS = 3, CHANNEL = 2;
const char* const PATHS[2] = {ZAB_NEWS "/_say_a.wav", ZAB_NEWS "/_say_b.wav"};

// Un morceau a chercher sur le PC
struct Part {
    String body, more;  // "more" : identifiant de la suite, vide si c'etait le dernier
    const char* path = nullptr;
    bool ok = false;
    volatile bool done = true;
};

Part parts[2];
String text;  // la demande, gardee pour la tache
volatile State current = State::Idle;
volatile bool cancel = false, running = false;
const char* problem = "";
int16_t* audio = nullptr;  // pris a la premiere lecture, rendu par wait()

void fetch(Part& part) {
    part.ok = false;
    part.more = "";
    // Un envoi mal ecrit sur la carte se redemande : le meme numero redonne le meme son
    for (int attempt = 0; attempt < 3 && !part.ok && !cancel; attempt++) {
        HTTPClient http;
        http.setConnectTimeout(3000);
        http.setTimeout(30000);  // le premier morceau attend aussi la page de l'article
        const char* wanted[] = {"X-More"};
        http.collectHeaders(wanted, 1);
        if (!http.begin(PcLink::server.toString(), PcLink::PORT, "/say")) continue;
        http.addHeader("X-Sign", PcLink::sign(part.body));
        http.addHeader("X-Lang", I18n::CODES[I18n::lang()]);
        http.addHeader("X-Stream", "1");
        const int code = http.POST(part.body);
        if (code == HTTP_CODE_OK) {
            const int expected = http.getSize();
            File file = SD.open(part.path, FILE_WRITE);
            if (file) {
                part.ok = http.writeToStream(&file) > 0;
                file.close();
                part.ok = part.ok && PcLink::saved(part.path, expected);
            }
            part.more = http.header("X-More");
        }
        http.end();
        if (code == 403 || code == 404 || code == 400) break;  // redemander ne changerait rien
    }
}

void fetchTask(void* argument) {
    Part& part = *static_cast<Part*>(argument);
    fetch(part);
    part.done = true;
    vTaskDelete(nullptr);
}

// Joue un fichier, bloc par bloc
bool play(const char* path) {
    File file = SD.open(path, FILE_READ);
    Wave wave;
    if (!file || !readWave(file, wave) || wave.stereo) {
        if (file) file.close();
        return false;
    }
    file.seek(wave.start);
    current = State::Speaking;
    uint32_t sent = 0;
    int slot = 0, failures = 0;
    while (!cancel && (sent < wave.size || M5Cardputer.Speaker.isPlaying(CHANNEL))) {
        if (sent < wave.size && M5Cardputer.Speaker.isPlaying(CHANNEL) < 2) {
            int16_t* block = audio + slot * BLOCK;
            const int bytes = file.read(reinterpret_cast<uint8_t*>(block), min(uint32_t(BLOCK * 2), wave.size - sent));
            if (bytes >= 2) {
                M5Cardputer.Speaker.playRaw(block, bytes / 2, wave.rate, false, 1, CHANNEL);
                sent += bytes;
                slot = (slot + 1) % BLOCKS;
                failures = 0;
            } else if (++failures > 5) {
                break;
            } else {  // la carte a parfois un rate : on rouvre au meme endroit
                file.close();
                delay(5);
                file = SD.open(path, FILE_READ);
                if (file) file.seek(wave.start + sent);
            }
        }
        delay(3);
    }
    if (cancel) M5Cardputer.Speaker.stop(CHANNEL);
    while (M5Cardputer.Speaker.isPlaying(CHANNEL)) delay(1);
    file.close();
    return true;
}

void readTask(void*) {
    if (!PcLink::findServer()) {
        problem = N_("PC not found : start the server");
        current = State::Failed;
        running = false;
        vTaskDelete(nullptr);
    }
    parts[0].body = text;
    parts[0].path = PATHS[0];
    fetch(parts[0]);

    // "now" se joue pendant que "now ^ 1" arrive
    for (int now = 0, number = 1; !cancel; now ^= 1, number++) {
        Part& part = parts[now];
        if (!part.ok) {
            problem = number == 1 ? N_("No answer from the PC") : N_("Voice cut : download");
            current = State::Failed;
            break;
        }
        Part& next = parts[now ^ 1];
        const bool again = part.more.length();
        if (again) {
            next.body = "next " + part.more + " " + number;
            next.path = PATHS[now ^ 1];
            next.done = false;
            if (xTaskCreatePinnedToCore(fetchTask, "newspart", 8192, &next, 1, nullptr, PRO_CPU_NUM) != pdPASS) {
                fetch(next);
                next.done = true;
            }
        }
        const bool played = play(part.path);
        while (again && !next.done) delay(5);  // la tache ecrit encore : on l'attend
        if (!played && !cancel) {
            problem = N_("Voice cut : card read");
            current = State::Failed;
            break;
        }
        if (!again) break;
    }
    if (current != State::Failed) current = State::Idle;
    running = false;
    vTaskDelete(nullptr);
}

}  // namespace

bool start(const String& request) {
    cancel = true;
    while (running) delay(5);  // la lecture precedente, qu'on vient d'arreter
    cancel = false;
    current = State::Idle;
    if (!PcLink::loadToken()) {
        problem = N_("No secret code on the card");
        return false;
    }
    if (!audio) audio = new (std::nothrow) int16_t[BLOCK * BLOCKS];
    if (!audio) {
        problem = N_("Not enough memory");
        return false;
    }
    text = request;
    current = State::Loading;
    running = true;
    // Le son sur le coeur 0, l'ecran garde le coeur 1
    if (xTaskCreatePinnedToCore(readTask, "newsread", 8192, nullptr, 2, nullptr, PRO_CPU_NUM) != pdPASS) {
        running = false;
        current = State::Idle;
        problem = N_("Not enough memory");
        return false;
    }
    return true;
}

void stop() {
    if (running) cancel = true;
    current = State::Idle;
}

void wait() {
    cancel = true;
    while (running) delay(5);
    current = State::Idle;
    delete[] audio;
    audio = nullptr;
    text = String();
}

State state() {
    // Apres stop(), la tache peut encore changer l'etat : il n'est plus montre
    return cancel ? State::Idle : State(current);
}

const char* error() { return problem; }

bool busy() { return running; }

}  // namespace NewsVoice
