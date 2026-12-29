// Assistant vocal au visage expressif. On maintient R pour parler, ou on dit
// « Hey Pixel » quand l'ecoute est activee (P) ; le PC de la maison
// (assistant/server.py) ecoute, reflechit et renvoie la voix.
// Le code secret de /zab/assistant/token.txt ne circule jamais sur le reseau :
// il signe la question, et le PC doit prouver qu'il le connait.
#include <M5Cardputer.h>
#include <CardputerWifi.h>
#include <CardputerWifiUI.h>
#include <HTTPClient.h>
#include <SD.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <mbedtls/md.h>
#include <memory>

#include "apps.h"
#include "config.h"
#include "face.h"
#include "faceacts.h"
#include "player.h"
#include "storage.h"
#include "wav.h"

namespace {

using namespace Player;

const char* TOKEN_PATH = ZAB_ASSISTANT "/token.txt";
const char* QUESTION_PATH = ZAB_ASSISTANT "/_question.raw";
const char* ANSWER_PATH = ZAB_ASSISTANT "/_answer.wav";
constexpr uint16_t PORT = 8737;
constexpr uint32_t RATE = 16000;
constexpr int CHUNK = 1024, CHUNKS = 4;  // micro : blocs de 64 ms
constexpr int BLOCK = 2048, BLOCKS = 3;  // haut-parleur
constexpr int SAMPLES = BLOCK * BLOCKS;  // la memoire sert a l'un puis a l'autre
constexpr uint32_t MAX_BYTES = RATE * 2 * 15, MIN_BYTES = RATE * 2 * 2 / 5;
constexpr int FACE_Y = 14, CHANNEL = 2;
constexpr int RING = 12, PREROLL = 8;  // ecoute : un demi-seconde gardee avant la voix
constexpr int END_QUIET = 14;          // 900 ms de silence : la phrase est finie
constexpr uint32_t MAX_PHRASE = RATE * 2 * 10, SLEEP_AFTER = 180000;
constexpr int MEMORY = RING * CHUNK > SAMPLES ? RING * CHUNK : SAMPLES;

int16_t* audio = nullptr;
char pendingKey = 0;  // touche frappee pendant l'ecoute, traitee ensuite ('\b' : Del)
String token;

// Minuteur demande a la voix : le Cardputer decompte lui-meme et annonce les
// rappels, dont la voix a ete recue d'avance. Il survit a la sortie de l'appli.
constexpr int MARKS = 6;
struct Countdown {
    bool active = false;
    uint32_t end = 0;       // en millis()
    uint32_t at[MARKS];     // secondes restantes a chaque annonce, la derniere a 0
    bool said[MARKS];
    int count = 0;

    uint32_t left() const {
        const int32_t ms = int32_t(end - millis());
        return active && ms > 0 ? (ms + 999) / 1000 : 0;
    }

    // Annonce a faire maintenant, -1 sinon. Les rappels manques sont sautes.
    int due() {
        int found = -1;
        for (int i = 0; active && i < count; i++) {
            if (!said[i] && left() <= at[i]) {
                said[i] = true;
                found = i;
            }
        }
        return found;
    }
};
Countdown countdown;

String reminderPath(int index) { return String(ZAB_ASSISTANT "/_remind") + index + ".wav"; }

// « total;rappel,rappel,0 » : lance ; « 0; » : annule
void readTimer(const String& spec, uint32_t from, Countdown& out) {
    const int split = spec.indexOf(';');
    const uint32_t total = split > 0 ? spec.substring(0, split).toInt() : 0;
    out = Countdown();
    if (!total) return;
    out.active = true;
    out.end = from + total * 1000;
    for (int start = split + 1; start < int(spec.length()) && out.count < MARKS;) {
        int comma = spec.indexOf(',', start);
        if (comma < 0) comma = spec.length();
        out.at[out.count] = spec.substring(start, comma).toInt();
        out.said[out.count++] = false;
        start = comma + 1;
    }
}

// La demande au PC part dans une autre tache : le visage reste anime
struct Request {
    bool wake = false;      // a traiter seulement si elle commence par « Hey Pixel »
    bool ignored = false;   // ce n'etait pas le cas
    bool follow = false;    // « Hey Pixel » seul : la question vient ensuite
    String timer;           // ordre de minuteur, vide si aucun
    String play;            // numeros a jouer apres la reponse : « clin,danse »
    volatile bool done = false;
    const char* error = nullptr;
    face::Emotion emotion = face::NEUTRAL;
};
IPAddress server;
bool found = false;

// ---------------------------------------------------------------- signature

String hex(const uint8_t* bytes, int count) {
    String out;
    char two[3];
    for (int i = 0; i < count; i++) {
        snprintf(two, sizeof(two), "%02x", bytes[i]);
        out += two;
    }
    return out;
}

// HMAC-SHA256 d'un texte, ou d'un fichier si "file" est donne
String sign(const String& text, File* file = nullptr) {
    mbedtls_md_context_t context;
    mbedtls_md_init(&context);
    mbedtls_md_setup(&context, mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), 1);
    mbedtls_md_hmac_starts(&context, reinterpret_cast<const uint8_t*>(token.c_str()), token.length());
    if (file) {
        uint8_t piece[512];
        int got;
        while ((got = file->read(piece, sizeof(piece))) > 0) mbedtls_md_hmac_update(&context, piece, got);
        file->seek(0);
    } else {
        mbedtls_md_hmac_update(&context, reinterpret_cast<const uint8_t*>(text.c_str()), text.length());
    }
    uint8_t digest[32];
    mbedtls_md_hmac_finish(&context, digest);
    mbedtls_md_free(&context);
    return hex(digest, sizeof(digest));
}

// ------------------------------------------------------------------ reseau

// Cherche le PC par une diffusion, et verifie qu'il connait le code
bool findServer() {
    WiFiUDP udp;
    if (!udp.begin(PORT)) return false;
    const String nonce = String(esp_random(), HEX) + String(esp_random(), HEX);
    const String expected = "ZABAI! " + sign(nonce);
    for (int attempt = 0; attempt < 3; attempt++) {
        udp.beginPacket(WiFi.broadcastIP(), PORT);
        udp.print("ZABAI? " + nonce);
        udp.endPacket();
        const uint32_t start = millis();
        while (millis() - start < 700) {
            if (udp.parsePacket()) {
                char reply[96] = {};
                udp.read(reply, sizeof(reply) - 1);
                if (expected == reply) {
                    server = udp.remoteIP();
                    udp.stop();
                    return true;
                }
            }
            delay(10);
        }
    }
    udp.stop();
    return false;
}

face::Emotion emotionFrom(const String& name) {
    if (name == "joie") return face::JOY;
    if (name == "surprise") return face::SURPRISE;
    if (name == "triste") return face::SAD;
    if (name == "pensif") return face::THINKING;
    return face::NEUTRAL;
}

// Demande au PC la voix de chaque rappel et la garde sur la carte
void fetchReminders(const String& spec) {
    Countdown planned;
    readTimer(spec, 0, planned);
    const String total = spec.substring(0, spec.indexOf(';'));
    for (int i = 0; i < planned.count; i++) {
        SD.remove(reminderPath(i));  // jamais la voix d'un ancien minuteur
        const String body = total + ":" + planned.at[i];
        HTTPClient http;
        http.setConnectTimeout(3000);
        http.setTimeout(10000);
        if (!http.begin(server.toString(), PORT, "/say")) continue;
        http.addHeader("X-Sign", sign(body));
        if (http.POST(body) == HTTP_CODE_OK) {
            File file = SD.open(reminderPath(i), FILE_WRITE);
            if (file) {
                http.writeToStream(&file);
                file.close();
            }
        }
        http.end();
    }
}

void send(Request& request) {
    if (!found) found = findServer();
    if (!found) {
        request.error = "PC not found : start the server";
        return;
    }
    File question = SD.open(QUESTION_PATH, FILE_READ);
    if (!question) {
        request.error = "Cannot read the card";
        return;
    }
    const String signature = sign("", &question);
    HTTPClient http;
    http.setConnectTimeout(5000);
    http.setTimeout(60000);
    const char* wanted[] = {"X-Emotion", "X-Follow", "X-Set-Timer", "X-Play"};
    http.collectHeaders(wanted, 4);
    int code = 0;
    if (http.begin(server.toString(), PORT, "/ask")) {
        http.addHeader("X-Sign", signature);
        http.addHeader("X-Timer", String(countdown.left()));
        if (request.wake) http.addHeader("X-Wake", "1");
        code = http.sendRequest("POST", &question, question.size());
    }
    question.close();
    if (code == HTTP_CODE_OK) {
        File answer = SD.open(ANSWER_PATH, FILE_WRITE);
        if (!answer || http.writeToStream(&answer) <= 0) request.error = "Answer lost";
        if (answer) answer.close();
        request.emotion = emotionFrom(http.header("X-Emotion"));
        request.follow = http.header("X-Follow") == "1";
        request.timer = http.header("X-Set-Timer");
        request.play = http.header("X-Play");
        if (request.timer.length()) {
            http.end();
            fetchReminders(request.timer);
        }
    } else if (code == 204) {
        request.ignored = true;
    } else if (code == 403) {
        request.error = "Wrong secret code";
    } else {
        request.error = "No answer from the PC";
        found = false;  // son adresse a peut-etre change
    }
    http.end();
}

void requestTask(void* argument) {
    Request& request = *static_cast<Request*>(argument);
    send(request);
    request.done = true;
    vTaskDelete(nullptr);
}

// ------------------------------------------------------------------- ecran

struct Screen {
    M5Canvas canvas{&M5Cardputer.Display};
    bool buffered = false;
    face::Pose pose;
    face::Shape shape;
    uint32_t active = 0;  // derniere activite : sans rien, il s'endort
    uint32_t nextBlink = 1500, blinkAt = 0, nextLook = 3000;
    float aimX = 0, aimY = 0;

    void begin() {
        canvas.setColorDepth(8);
        buffered = canvas.createSprite(face::WIDTH, face::HEIGHT) != nullptr;
    }

    // Clignements et coups d'oeil, puis le dessin (a appeler souvent)
    void animate() {
        const uint32_t now = millis();
        if (now - pose.ms < 40) return;
        pose.ms = now;
        face::Pose wanted = pose;
        if (pose.state != face::IDLE || !active) active = now;
        if (now - active > 45000 && pose.emotion == face::NEUTRAL) wanted.emotion = face::SLEEPY;
        face::ease(shape, face::shapeFor(wanted), 0.3f);  // environ un quart de seconde
        if (now >= nextBlink) {
            blinkAt = now;
            nextBlink = now + 1800 + random(3500);
        }
        const uint32_t since = now - blinkAt;
        pose.blink = since < 180 ? 1 - fabsf(since / 90.0f - 1) : 0;
        if (pose.state == face::IDLE) {
            if (now >= nextLook) {
                const bool away = random(3) == 0;
                aimX = away ? (random(21) - 10) / 10.0f : 0;
                aimY = away ? (random(11) - 5) / 10.0f : 0;
                nextLook = now + (away ? 900 : 2500 + random(3000));
            }
        } else if (pose.state == face::WAITING) {
            aimX = sinf(now / 420.0f) * 0.8f;
            aimY = -0.8f;
        } else {
            aimX = aimY = 0;
        }
        pose.lookX += (aimX - pose.lookX) * 0.3f;
        pose.lookY += (aimY - pose.lookY) * 0.3f;
        draw();
    }

    // Une image d'un numero : la pose est imposee, les formes glissent toujours
    void show(const face::Pose& wanted) {
        const uint32_t now = millis();
        if (now - pose.ms < 40) return;
        const float x = pose.lookX, y = pose.lookY;
        pose = wanted;
        pose.ms = now;
        pose.lookX = x + (wanted.lookX - x) * 0.5f;
        pose.lookY = y + (wanted.lookY - y) * 0.5f;
        face::ease(shape, face::shapeFor(pose), 0.35f);
        draw();
        pose.wink = 0;
    }

    void draw() {
        if (buffered) {
            face::draw(canvas, pose, shape, color(), uint16_t(BLACK));
            canvas.pushSprite(0, FACE_Y);
        } else {
            face::draw(M5Cardputer.Display, pose, shape, color(), uint16_t(BLACK));
        }
    }
};

void footer(const String& text, uint16_t ink = DARKGREY) {
    auto& lcd = M5Cardputer.Display;
    lcd.fillRect(0, 119, 240, 16, BLACK);
    lcd.setTextColor(ink, BLACK);
    lcd.drawCentreString(text, 120, 119);
}

bool listening = false;  // « Hey Pixel » active (P) ; choix garde d'une fois a l'autre

const char* hint() {
    static char text[40];
    const uint32_t left = countdown.left();
    if (left) {
        snprintf(text, sizeof(text), "Timer : %u:%02u    H : Help", unsigned(left / 60), unsigned(left % 60));
        return text;
    }
    return listening ? "Say : Hey Pixel    H : Help" : "Hold R : Talk    H : Help";
}

void drawScreen(Screen& screen) {
    auto& lcd = M5Cardputer.Display;
    lcd.fillScreen(BLACK);
    drawWifiIcon(color());
    footer(hint());
    screen.pose.ms = 0;
}

int drawHelpScreen(int first) {
    static const char* const LINES[] = {
        "R (hold) : Talk",
        "P : Hey Pixel listening",
        "Say : Hey Pixel, then ask",
        "Left / Right : Sensitivity",
        "Say : Minuteur 5 minutes",
        "Timer rings in this app only",
        "Say : Fais tes animations",
        "Say : Que sais-tu faire",
        "Shake it : see what happens",
        "R : Stop the answer",
        "C : Change the color",
        "Up / Down : Volume",
        "- / = : Brightness",
        "Del : Back",
        "Esc : Return to menu",
    };
    return drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), first);
}

bool talking() { return M5Cardputer.Keyboard.isKeyPressed('r') || M5Cardputer.Keyboard.isKeyPressed('R'); }

// -------------------------------------------------------------------- micro

bool startMic() {
    M5Cardputer.Speaker.end();
    if (!M5Cardputer.Mic.begin()) {
        M5Cardputer.Speaker.begin();
        return false;
    }
    applyMicGain();
    return true;
}

void startSpeaker() {
    while (M5Cardputer.Mic.isRecording()) delay(1);
    M5Cardputer.Mic.end();
    M5Cardputer.Speaker.begin();
    applySettings();
}

// Le micro reste eveille au repos : la parole est prise des l'appui sur R, sans
// la seconde de reveil du codec. Renvoie le nombre d'octets enregistres.
uint32_t record(Screen& screen) {
    File file = SD.open(QUESTION_PATH, FILE_WRITE);
    if (!file) return 0;
    screen.pose.state = face::LISTENING;
    screen.pose.emotion = face::NEUTRAL;
    footer("Listening...", color());

    while (M5Cardputer.Mic.isRecording()) delay(1);  // le bloc a vide en cours
    uint32_t queued = 0, written = 0, size = 0;
    bool stopping = false;
    while (!stopping || written < queued) {
        CardputerWifi::readKeys();
        if (!talking() || size >= MAX_BYTES) stopping = true;
        if (!stopping && queued - written < CHUNKS && M5Cardputer.Mic.isRecording() < 2) {
            M5Cardputer.Mic.record(audio + (queued % CHUNKS) * CHUNK, CHUNK, RATE);
            queued++;
        }
        if (written < queued - M5Cardputer.Mic.isRecording()) {
            const int16_t* block = audio + (written % CHUNKS) * CHUNK;
            int peak = 0;
            for (int i = 0; i < CHUNK; i++) peak = max(peak, abs(int(block[i])));
            screen.pose.level = min(1.0f, peak / 12000.0f);
            const size_t bytes = CHUNK * sizeof(int16_t);
            if (file.write(reinterpret_cast<const uint8_t*>(block), bytes) == bytes) {
                size += bytes;
            } else {
                stopping = true;
            }
            written++;
        }
        screen.animate();
        delay(2);
    }
    file.close();
    screen.pose.level = 0;
    return size;
}

// Au repos, le micro tourne a vide
void idleMic() {
    static int slot = 0;
    if (M5Cardputer.Mic.isRecording() < 1) {
        M5Cardputer.Mic.record(audio + slot * CHUNK, CHUNK, RATE);
        slot = (slot + 1) % CHUNKS;
    }
}

// ------------------------------------------------------------------- ecoute

// Le micro tourne sans interruption dans un anneau : quand la voix depasse le
// bruit de fond, la phrase est ecrite sur la carte, debut compris.
struct Ear {
    uint32_t queued = 0, done = 0;
    float floor = 100, level = 0;  // bruit de fond et volume du dernier bloc
    int sensitivity = 3;           // 1 (voix forte) a 5 (voix lointaine)
    int loud = 0, recent = 0;

    void reset() {
        while (M5Cardputer.Mic.isRecording()) delay(1);
        queued = done = 0;
        loud = recent = 0;
    }

    // Ajoute un bloc a remplir, sans ecraser ceux a partir de "oldest"
    void feed(uint32_t oldest) {
        if (M5Cardputer.Mic.isRecording() < 2 && queued - oldest < RING) {
            M5Cardputer.Mic.record(audio + (queued % RING) * CHUNK, CHUNK, RATE);
            queued++;
        }
    }

    const int16_t* poll() {
        feed(done);
        if (done >= queued - M5Cardputer.Mic.isRecording()) return nullptr;
        return audio + (done++ % RING) * CHUNK;
    }

    bool voice(const int16_t* block) {
        static const float FACTOR[] = {4, 3, 2.2f, 1.8f, 1.5f};
        static const float MARGIN[] = {500, 300, 180, 100, 60};
        long sum = 0, spread = 0;
        for (int i = 0; i < CHUNK; i++) sum += block[i];
        const int mean = sum / CHUNK;
        for (int i = 0; i < CHUNK; i++) spread += abs(block[i] - mean);
        level = float(spread) / CHUNK;
        const float threshold = max(floor * FACTOR[sensitivity - 1], floor + MARGIN[sensitivity - 1]);
        const bool yes = level > threshold;
        // Un bruit continu finit par devenir le fond, une voix a peine
        floor += (level - floor) * (yes ? 0.005f : 0.05f);
        return yes;
    }

    // Deux blocs forts rapproches : quelqu'un parle
    bool started() {
        const int16_t* block = poll();
        if (!block) return false;
        const bool yes = voice(block);
        if (done < 8) return false;  // reveil du micro
        recent = ((recent << 1) | (yes ? 1 : 0)) & 7;  // les trois derniers blocs
        loud = (recent & 1) + ((recent >> 1) & 1) + ((recent >> 2) & 1);
        return yes && loud >= 2;
    }

    // Ecrit la phrase commencee. 0 : un simple bruit, ou abandon.
    uint32_t phrase(Screen& screen, bool& leave) {
        File file = SD.open(QUESTION_PATH, FILE_WRITE);
        if (!file) return 0;
        const uint32_t first = done > PREROLL ? done - PREROLL : 0;
        feed(first);
        screen.pose.state = face::LISTENING;
        screen.pose.emotion = face::NEUTRAL;
        footer("Listening...", color());
        feed(first);
        const size_t bytes = CHUNK * sizeof(int16_t);
        uint32_t size = 0;
        for (uint32_t i = first; i < done; i++) {
            size += file.write(reinterpret_cast<const uint8_t*>(audio + (i % RING) * CHUNK), bytes);
            feed(i + 1);
        }
        int quiet = 0, voiced = loud;
        bool cancelled = false;
        while (quiet < END_QUIET && size < MAX_PHRASE && !cancelled) {
            const CardputerWifi::Keys keys = CardputerWifi::readKeys();
            if (keys.del) {
                cancelled = true;
                pendingKey = '\b';
            }
            for (char c : keys.word) {
                cancelled = true;  // une touche passe avant l'ecoute
                if (isEscape(c)) leave = true;
                else pendingKey = c;
            }
            if (const int16_t* block = poll()) {
                if (voice(block)) {
                    voiced++;
                    quiet = 0;
                } else {
                    quiet++;
                }
                screen.pose.level = min(1.0f, level / 4000.0f);
                if (file.write(reinterpret_cast<const uint8_t*>(block), bytes) != bytes) break;
                size += bytes;
            }
            screen.animate();
            delay(2);
        }
        file.close();
        screen.pose.level = 0;
        loud = recent = 0;
        return cancelled || voiced < 5 ? 0 : size;  // moins de 0,3 s : un claquement
    }
};

// ------------------------------------------------------------------ reponse

enum class Next { Home, Menu, Back };

// La bouche suit le son en train de sortir
Next speak(Screen& screen, face::Emotion emotion, const String& path = ANSWER_PATH) {
    File file = SD.open(path, FILE_READ);
    Wave wave;
    if (!file || !readWave(file, wave) || wave.stereo) {
        if (file) file.close();
        return Next::Home;
    }
    file.seek(wave.start);
    screen.pose.state = face::SPEAKING;
    screen.pose.emotion = emotion;
    footer("R : Stop", color());

    uint32_t sent = 0, start = 0;
    int slot = 0;
    Next next = Next::Home;
    bool stop = false;
    while (!stop && (sent < wave.size || M5Cardputer.Speaker.isPlaying(CHANNEL))) {
        if (sent < wave.size && M5Cardputer.Speaker.isPlaying(CHANNEL) < 2) {
            int16_t* block = audio + slot * BLOCK;
            const int bytes = file.read(reinterpret_cast<uint8_t*>(block),
                                        min(uint32_t(BLOCK * 2), wave.size - sent));
            if (bytes < 2) {
                sent = wave.size;
            } else {
                M5Cardputer.Speaker.playRaw(block, bytes / 2, wave.rate, false, 1, CHANNEL);
                if (!sent) start = millis();
                sent += bytes;
                slot = (slot + 1) % BLOCKS;
            }
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del) stop = true;
        for (char c : keys.word) {
            if (c == 'r' || c == 'R') stop = true;
            if (isEscape(c)) {
                stop = true;
                next = Next::Menu;
            }
            if (c == ';' || c == '.') handleCommonKey(c);
        }
        // Les trois blocs se suivent : la position lue se retrouve dans la memoire
        const uint32_t at = uint64_t(millis() - start) * wave.rate / 1000;
        long sum = 0;
        if (start && at < wave.size / 2) {
            for (int i = 0; i < 256; i++) sum += abs(int(audio[(at + i) % SAMPLES]));
        }
        screen.pose.level += (min(1.0f, sum / 256 / 4500.0f) - screen.pose.level) * 0.5f;
        screen.animate();
        delay(3);
    }
    M5Cardputer.Speaker.stop(CHANNEL);
    while (M5Cardputer.Speaker.isPlaying(CHANNEL)) delay(1);
    file.close();
    screen.pose.level = 0;
    return next;
}

// Joue les numeros demandes, l'un apres l'autre. Une touche les arrete.
Next perform(Screen& screen, const String& names) {
    footer("Any key : Stop", color());
    for (int start = 0; start < int(names.length());) {
        int comma = names.indexOf(',', start);
        if (comma < 0) comma = names.length();
        const int act = face::actIndex(names.substring(start, comma).c_str());
        start = comma + 1;
        if (act < 0) continue;  // numero inconnu de cette version
        const uint32_t from = millis();
        while (millis() - from < face::ACTS[act].ms) {
            const CardputerWifi::Keys keys = CardputerWifi::readKeys();
            for (char c : keys.word) return isEscape(c) ? Next::Menu : Next::Home;
            if (keys.del) return Next::Home;
            screen.show(face::actPose(act, millis() - from));
            delay(5);
        }
    }
    return Next::Home;
}

// Secousse : plusieurs a-coups forts en moins d'une seconde
struct Shake {
    uint32_t first = 0, last = 0;
    int hits = 0;

    bool felt() {
        float x, y, z;
        if (!M5.Imu.isEnabled()) return false;
        M5.Imu.update();
        if (!M5.Imu.getAccel(&x, &y, &z)) return false;
        const uint32_t now = millis();
        if (fabsf(sqrtf(x * x + y * y + z * z) - 1) < 0.8f || now - last < 80) return false;
        last = now;
        if (now - first > 900) {
            first = now;
            hits = 0;
        }
        if (++hits < 4) return false;
        hits = 0;
        return true;
    }
};

// Sa vie au repos : surprises, ennui quand on l'oublie, joie au retour. Sans
// bloquer la boucle : le micro continue d'ecouter pendant ce temps.
struct Life {
    int act = -1;
    uint32_t from = 0, next = 0, met = 0;
    bool bored = false;

    static constexpr uint32_t BORED_AFTER = 100000;

    void start(const char* name) {
        act = face::actIndex(name);
        from = millis();
    }

    void schedule() { next = millis() + 25000 + esp_random() % 35000; }

    // On s'occupe de lui : fin de l'ennui
    void attention() {
        if (bored) start("joie");
        bored = false;
        met = millis();
        schedule();
    }

    void tick(Screen& screen) {
        const uint32_t now = millis();
        if (!bored && now - met > BORED_AFTER) {
            bored = true;
            start("baille");
            schedule();
        } else if (act < 0 && int32_t(now - next) > 0) {
            static const char* const CALM[] = {"clin", "regarde", "baille"}, * const BORED[] = {"baille", "triste", "regarde"};
            start((bored ? BORED : CALM)[esp_random() % 3]);
            schedule();
        }
        if (act >= 0 && now - from >= face::ACTS[act].ms) {  // retour au calme
            act = -1;
            screen.pose.state = face::IDLE;
            screen.pose.emotion = face::NEUTRAL;
            screen.pose.level = screen.pose.blink = 0;
        }
        if (act >= 0) screen.show(face::actPose(act, now - from));
    }
};

// Tard le soir, le PC fournit la phrase ; sinon il ne renvoie rien
bool fetchLate(const String& path) {
    if (!found) return false;
    HTTPClient http;
    http.setConnectTimeout(1500);
    http.setTimeout(8000);
    bool ready = false;
    if (http.begin(server.toString(), PORT, "/say")) {
        http.addHeader("X-Sign", sign("tard"));
        if (http.POST("tard") == HTTP_CODE_OK) {
            File file = SD.open(path, FILE_WRITE);
            if (file) {
                ready = http.writeToStream(&file) > 0;
                file.close();
            }
        }
        http.end();
    }
    return ready;
}

// Envoie la question enregistree et dit la reponse. Le micro est allume a
// l'entree comme a la sortie.
Next exchange(Screen& screen, Request& request, const char*& problem, face::Emotion& mood) {
    // Avec « Hey Pixel », on ne sait pas encore si on nous parle : visage discret
    auto think = [&screen]() {
        screen.pose.state = face::WAITING;
        screen.pose.emotion = face::FOCUS;
        footer("Thinking...", color());
    };
    if (request.wake) {
        screen.pose.state = face::IDLE;
        footer("...");
    } else {
        think();
    }

    if (xTaskCreatePinnedToCore(requestTask, "ask", 10240, &request, 1, nullptr, 0) != pdPASS) {
        problem = "Not enough memory";
        return Next::Home;
    }
    bool leave = false, shown = !request.wake;
    const uint32_t asked = millis();
    while (!request.done) {  // Esc : on sort des que la tache a fini
        // D'abord concentre, puis songeur si la reflexion dure
        if (millis() - asked > 1200) {
            if (!shown) think();  // le PC a garde la phrase : il repond
            shown = true;
            screen.pose.emotion = face::THINKING;
        }
        for (char c : CardputerWifi::readKeys().word) {
            if (isEscape(c)) {
                leave = true;
                footer("Leaving...");
            } else if (request.wake) {
                pendingKey = c;
            }
        }
        screen.animate();
        delay(5);
    }
    if (leave) return Next::Menu;
    if (request.error) {
        problem = request.error;
        mood = face::SAD;
        return Next::Home;
    }
    if (request.ignored) return Next::Home;
    // Le decompte part de la question, pas de la fin du telechargement des rappels
    if (request.timer.length()) readTimer(request.timer, asked, countdown);
    CardputerWifi::wakeScreen();
    mood = request.emotion;
    startSpeaker();
    // « avant|apres » : par exemple le suspense avant d'annoncer le de
    const int bar = request.play.indexOf('|');
    Next next = bar < 0 ? Next::Home : perform(screen, request.play.substring(0, bar));
    if (next == Next::Home) next = speak(screen, request.emotion);
    if (next == Next::Home && request.play.length()) next = perform(screen, request.play.substring(bar + 1));
    startMic();
    return next;
}

// Question posee en maintenant R
Next converse(Screen& screen, const char*& problem, face::Emotion& mood) {
    if (record(screen) < MIN_BYTES) {
        problem = "Hold R while you talk";
        return Next::Home;
    }
    Request request;
    return exchange(screen, request, problem, mood);
}

// Phrase entendue par l'ecoute. Apres « Hey Pixel » seul, on attend la suite.
Next overheard(Screen& screen, Ear& ear, const char*& problem, face::Emotion& mood, bool& answered) {
    bool leave = false, follow = false;
    do {
        if (!ear.phrase(screen, leave)) return leave ? Next::Menu : Next::Home;
        Request request;
        request.wake = !follow;
        const Next next = exchange(screen, request, problem, mood);
        if (!request.ignored && !request.error) answered = true;
        ear.reset();
        if (next != Next::Home || !request.follow) return next;
        follow = true;
        screen.pose.state = face::LISTENING;
        screen.pose.emotion = face::NEUTRAL;
        footer("Your question ?", color());
        const uint32_t since = millis();
        while (!ear.started()) {
            for (char c : CardputerWifi::readKeys().word) {
                if (isEscape(c)) return Next::Menu;
                pendingKey = c;
                return Next::Home;
            }
            if (millis() - since > 10000) return Next::Home;
            screen.animate();
            delay(2);
        }
    } while (true);
}

// Rappel ou sonnerie : ecran rallume, bips, puis la voix. Micro allume avant et apres.
Next announce(Screen& screen, int index) {
    const bool last = countdown.at[index] == 0;
    CardputerWifi::wakeScreen();
    screen.pose.emotion = face::SURPRISE;
    startSpeaker();
    for (int i = 0; i < (last ? 6 : 1); i++) {
        M5Cardputer.Speaker.tone(i % 2 ? 1320 : 1760, 150);
        for (int wait = 0; wait < 22; wait++) {
            screen.animate();
            delay(10);
        }
    }
    const Next next = speak(screen, face::JOY, reminderPath(index));
    if (last) countdown.active = false;
    startMic();
    return next;
}

}  // namespace

void runAssistant() {
    if (!CardputerWifi::beginSD()) {
        CardputerWifi::showAndWait("No SD card", "Insert a card");
        return;
    }
    setupAudio();  // lit aussi la couleur enregistree
    applySettings();
    File secret = SD.open(TOKEN_PATH, FILE_READ);
    token = secret ? secret.readStringUntil('\n') : String();
    if (secret) secret.close();
    token.trim();
    if (token.length() < 16) {
        CardputerWifi::showAndWait("Assistant", "No secret code on the card");
        return;
    }
    std::unique_ptr<int16_t[]> memory(new (std::nothrow) int16_t[MEMORY]);
    if (!memory) {
        CardputerWifi::showAndWait("Assistant", "Not enough memory");
        return;
    }
    audio = memory.get();
    Screen screen;
    screen.begin();
    drawScreen(screen);
    footer("Looking for the PC...");
    found = findServer();
    if (!startMic()) {
        CardputerWifi::showAndWait("Assistant", "Microphone unavailable");
        return;
    }
    drawScreen(screen);
    if (!found) footer("PC not found : start the server", RED);

    face::Emotion mood = face::NEUTRAL;
    Ear ear;
    ear.sensitivity = constrain(Config::getInt("wakeSensitivity", 3), 1, 5);
    pendingKey = 0;
    listening = Config::getInt("wakeListening", 0) != 0;
    drawScreen(screen);
    if (!found) footer("PC not found : start the server", RED);
    uint32_t used = millis();  // dernier echange : sans rien, l'ecran s'eteint
    bool dozed = false, hearing = false;
    uint32_t shownLeft = 0;
    uint32_t moodEnd = 0, overlayEnd = 0;
    const String latePath = ZAB_ASSISTANT "/_late.wav";
    uint32_t lateCheck = millis() + 20000;
    bool lateSaid = false;
    Shake shake;
    Life life;
    life.attention();
    bool help = false, running = true;
    int helpLine = 0;
    while (running) {
        CardputerWifi::Keys keys = CardputerWifi::readKeys();
        const int due = countdown.due();
        if (due >= 0) {
            help = false;
            drawScreen(screen);
            if (announce(screen, due) == Next::Menu) break;
            hearing = false;
            used = millis();
            screen.pose.state = face::IDLE;
            moodEnd = millis() + 4000;
            footer(hint());
            continue;
        }
        // Secoue : il a le tournis, meme s'il dormait
        if (!help && shake.felt()) {
            CardputerWifi::wakeScreen();
            dozed = false;
            used = millis();
            life.attention();
            screen.active = millis();
            life.start("tournis");
        }
        // Une fois par soiree, il dit qu'il a sommeil
        if (!help && !dozed && !lateSaid && int32_t(millis() - lateCheck) > 0 && !countdown.active) {
            lateCheck = millis() + 600000;
            if (fetchLate(latePath)) {
                lateSaid = true;
                startSpeaker();
                const Next next = speak(screen, face::SLEEPY, latePath);
                startMic();
                if (next == Next::Menu) break;
                life.start("baille");
                screen.pose.state = face::IDLE;
                footer(hint());
            }
            hearing = false;
        }
        // Le temps restant, a chaque seconde
        if (!help && !overlayEnd && countdown.left() != shownLeft) {
            shownLeft = countdown.left();
            footer(hint());
        }
        if (listening && !help) {
            if (!hearing) ear.reset();  // le micro tournait a vide : on repart de zero
            hearing = true;
            if (ear.started()) {
                screen.active = millis();
                const char* problem = nullptr;
                face::Emotion felt = face::NEUTRAL;  // reste neutre si on ne lui parlait pas
                bool answered = false;
                const Next next = overheard(screen, ear, problem, felt, answered);
                ear.reset();
                screen.pose.state = face::IDLE;
                if (next == Next::Menu) break;
                screen.pose.emotion = felt;
                moodEnd = felt == face::NEUTRAL ? 0 : millis() + 4000;
                footer(problem ? problem : hint(), problem ? RED : DARKGREY);
                if (answered) used = millis();
                if (answered) life.attention();
                if (!answered && pendingKey == '\b') keys.del = true;
                else if (!answered && pendingKey) keys.word.push_back(pendingKey);
                pendingKey = 0;
            }
        } else {
            hearing = false;
            idleMic();
        }
        if (listening && dozed && !CardputerWifi::screenAsleep()) {
            dozed = false;
            used = millis();
            life.attention();
        }
        if (listening && !dozed && millis() - used > SLEEP_AFTER) {
            dozed = true;
            CardputerWifi::sleepScreen();
        }
        if (keys.word.size() || keys.del) {
            used = millis();
            life.attention();
        }
        if (keys.del) {
            if (!help) break;
            help = false;
            drawScreen(screen);
        }
        for (char c : keys.word) {
            if (isEscape(c)) {
                running = false;
            } else if (c == 'h' || c == 'H') {
                help = !help;
                if (help) helpLine = drawHelpScreen(0);
                else drawScreen(screen);
            } else if (help) {
                if (c == ';') helpLine = drawHelpScreen(helpLine - 1);
                if (c == '.') helpLine = drawHelpScreen(helpLine + 1);
            } else if (c == 'r' || c == 'R') {
                screen.active = millis();  // il se reveille
                const char* problem = nullptr;
                ear.reset();
                life.act = -1;
                const Next next = converse(screen, problem, mood);
                life.attention();
                ear.reset();
                used = millis();
                moodEnd = millis() + 4000;
                screen.pose.state = face::IDLE;
                screen.pose.emotion = mood;
                if (next == Next::Menu) {
                    running = false;
                } else {
                    footer(problem ? problem : hint(), problem ? RED : DARKGREY);
                }
                break;
            } else if (c == 'p' || c == 'P') {
                listening = !listening;
                Config::set("wakeListening", listening ? 1 : 0);
                ear.reset();
                drawScreen(screen);
            } else if (listening && (c == ',' || c == '/')) {
                ear.sensitivity = constrain(ear.sensitivity + (c == '/' ? 1 : -1), 1, 5);
                Config::set("wakeSensitivity", ear.sensitivity);
                footer("Sensitivity : " + String(ear.sensitivity) + " / 5", color());
                overlayEnd = millis() + 1200;
            } else if (c == 'c' || c == 'C') {
                stepColor();
                drawScreen(screen);
            } else if (handleCommonKey(c)) {  // volume ou luminosite, montre un instant
                overlayEnd = millis() + 1200;
            }
        }
        if (moodEnd && millis() > moodEnd) {
            moodEnd = 0;
            screen.pose.emotion = face::NEUTRAL;
        }
        if (overlayEnd && millis() > overlayEnd && !help) {
            overlayEnd = 0;
            drawScreen(screen);
        }
        if (!help && !overlayEnd) {
            if (!dozed && !moodEnd) life.tick(screen);
            if (life.act < 0 || moodEnd) screen.animate();
        }
        delay(5);
    }
    startSpeaker();
    SD.remove(QUESTION_PATH);
    SD.remove(ANSWER_PATH);
    SD.remove(ZAB_ASSISTANT "/_late.wav");
    token = "";
}
