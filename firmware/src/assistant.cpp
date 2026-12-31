// Assistant vocal au visage expressif. On maintient R pour parler, ou on dit
// « Pixel » quand l'ecoute est activee (P) ; le PC de la maison
// (assistant/server.py) ecoute, reflechit et renvoie la voix.
// « Dors » : yeux fermes jusqu'a ce qu'on l'appelle (« Pixel ») ou qu'on
// appuie sur R ; les annonces (minuteur, rappels) passent quand meme.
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

#include "agenda.h"
#include "i18n.h"
#include "apps.h"
#include "dates.h"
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
const char* PART_PATH = ZAB_ASSISTANT "/_part.wav";  // la suite d'une longue reponse
constexpr uint16_t PORT = 8737;
constexpr uint32_t RATE = 16000;
constexpr int CHUNK = 1024, CHUNKS = 4;  // micro : blocs de 64 ms
constexpr int BLOCK = 2048, BLOCKS = 3;  // haut-parleur
constexpr int SAMPLES = BLOCK * BLOCKS;  // la memoire sert a l'un puis a l'autre
constexpr uint32_t MAX_BYTES = RATE * 2 * 15, MIN_BYTES = RATE * 2 * 2 / 5;
constexpr int FACE_Y = 17, CHANNEL = 2;
constexpr int RING = 12, PREROLL = 8;  // ecoute : un demi-seconde gardee avant la voix
constexpr int END_QUIET = 14;          // 900 ms de silence : la phrase est finie
constexpr uint32_t MAX_PHRASE = RATE * 2 * 10, SLEEP_AFTER = 180000;
constexpr uint32_t ANSWER_WAIT = 20000;  // le temps de repondre a une question
constexpr int MEMORY = RING * CHUNK > SAMPLES ? RING * CHUNK : SAMPLES;

int16_t* audio = nullptr;
char pendingKey = 0;  // touche frappee pendant l'ecoute, traitee ensuite ('\b' : Del)
String token;
bool asleep = false;  // on lui a demande de dormir
String wantedApp;     // appli a ouvrir en sortant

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
    bool wake = false;      // a traiter seulement si elle commence par « Pixel »
    bool ignored = false;   // ce n'etait pas le cas
    bool follow = false;    // « Pixel » seul : la question vient ensuite
    String timer;           // ordre de minuteur, vide si aucun
    String play;            // numeros a jouer apres la reponse : « clin,danse »
    String order;           // « app=Nom », « volume=+15 », « brightness=50 », « note=texte »
    String more;            // longue reponse : de quoi demander la suite, vide si tout est la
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
        http.addHeader("X-Lang", I18n::CODES[I18n::lang()]);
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

// La liste de courses, une note du Notepad : envoyee avec chaque question
const char* COURSES_PATH = ZAB_NOTEPAD "/courses.txt";
constexpr size_t COURSES_MAX = 1500;  // au-dela, elle ne tient plus dans un en-tete

String urlEncode(const String& text) {
    String out;
    for (size_t i = 0; i < text.length(); i++) {
        if (isalnum((unsigned char)text[i])) {  // en clair : l'en-tete reste court
            out += text[i];
            continue;
        }
        char hex[4];
        snprintf(hex, sizeof(hex), "%%%02X", uint8_t(text[i]));
        out += hex;
    }
    return out;
}

String urlDecode(const String& text) {
    String out;
    for (size_t i = 0; i < text.length(); i++) {
        if (text[i] == '%' && i + 2 < text.length()) {
            out += char(strtol(text.substring(i + 1, i + 3).c_str(), nullptr, 16));
            i += 2;
        } else {
            out += text[i];
        }
    }
    return out;
}

// La fin de la note « notes », que le PC lit a voix haute (dans ANSWER_PATH)
// La carte peut perdre la fin d'un fichier sans le dire : on compare avec la taille annoncee
bool saved(const char* path, int expected) {
    File file = SD.open(path, FILE_READ);
    const bool whole = file && (expected <= 0 || file.size() == size_t(expected));
    if (file) file.close();
    return whole;
}

// Redemande le dernier son au PC, mal ecrit la premiere fois
void fetchAgain(const char* path) {
    for (int attempt = 0; attempt < 2; attempt++) {
        HTTPClient http;
        http.setConnectTimeout(3000);
        http.setTimeout(15000);
        if (!http.begin(server.toString(), PORT, "/say")) continue;
        http.addHeader("X-Sign", sign("again"));
        http.addHeader("X-Lang", I18n::CODES[I18n::lang()]);
        int expected = -1;
        if (http.POST("again") == HTTP_CODE_OK) {
            expected = http.getSize();
            File file = SD.open(path, FILE_WRITE);
            if (file) {
                http.writeToStream(&file);
                file.close();
            }
        }
        http.end();
        if (expected > 0 && saved(path, expected)) return;
    }
}

bool fetchNotes(String& more) {
    String body = "notes\n";
    File file = SD.open(ZAB_NOTEPAD "/notes.txt", FILE_READ);
    if (file) {
        constexpr size_t TAIL = 900;
        const bool cut = file.size() > TAIL;
        if (cut) file.seek(file.size() - TAIL);
        if (cut) file.readStringUntil('\n');  // la ligne entamee
        while (file.available()) body += char(file.read());
        file.close();
    }
    HTTPClient http;
    http.setConnectTimeout(3000);
    http.setTimeout(30000);
    bool ready = false;
    const char* wanted[] = {"X-More"};
    http.collectHeaders(wanted, 1);
    if (http.begin(server.toString(), PORT, "/say")) {
        http.addHeader("X-Sign", sign(body));
        http.addHeader("X-Lang", I18n::CODES[I18n::lang()]);
        http.addHeader("X-Stream", "1");
        if (http.POST(body) == HTTP_CODE_OK) {
            const int expected = http.getSize();
            File answer = SD.open(ANSWER_PATH, FILE_WRITE);
            if (answer) {
                ready = http.writeToStream(&answer) > 0;
                answer.close();
            }
            more = http.header("X-More");
            http.end();
            if (ready && !saved(ANSWER_PATH, expected)) fetchAgain(ANSWER_PATH);
        }
        http.end();
    }
    return ready;
}

void send(Request& request) {
    if (!found) found = findServer();
    if (!found) {
        request.error = N_("PC not found : start the server");
        return;
    }
    File question = SD.open(QUESTION_PATH, FILE_READ);
    if (!question) {
        request.error = N_("Cannot read the card");
        return;
    }
    const String signature = sign("", &question);
    HTTPClient http;
    http.setConnectTimeout(5000);
    http.setTimeout(60000);
    const char* wanted[] = {"X-Emotion", "X-Follow", "X-Set-Timer", "X-Play", "X-Courses", "X-Do", "X-More"};
    http.collectHeaders(wanted, 7);
    String courses;
    File list = SD.open(COURSES_PATH, FILE_READ);
    const bool fits = !list || list.size() <= COURSES_MAX;
    if (list) {
        if (fits) {
            std::vector<uint8_t> raw(list.size() + 1, 0);
            list.read(raw.data(), list.size());
            courses = reinterpret_cast<const char*>(raw.data());
        }
        list.close();
    }
    int code = 0;
    if (http.begin(server.toString(), PORT, "/ask")) {
        http.addHeader("X-Sign", signature);
        http.addHeader("X-Lang", I18n::CODES[I18n::lang()]);
        http.addHeader("X-Timer", String(countdown.left()));
        http.addHeader("X-Stream", "1");  // les longues reponses arrivent par morceaux
        if (request.wake) http.addHeader("X-Wake", "1");
        if (fits) http.addHeader("X-Courses", urlEncode(courses));
        const String city = Config::getString("weatherCity", "");  // choisie dans l'appli Weather
        if (city.length()) http.addHeader("X-City", urlEncode(city));
        // Sans l'heure, on ne sait pas ce qui est a venir
        if (time(nullptr) > 1700000000) {
            bool readable;
            const String events = Agenda::forAssistant(3000, &readable);
            if (readable) http.addHeader("X-Calendar", urlEncode(events));  // sinon le PC dit qu'il ne peut pas lire
        }
        code = http.sendRequest("POST", &question, question.size());
    }
    question.close();
    if (code == HTTP_CODE_OK) {
        File answer = SD.open(ANSWER_PATH, FILE_WRITE);
        const int expected = http.getSize();  // a lire avant le telechargement
        const bool received = answer && http.writeToStream(&answer) > 0;
        if (!received) request.error = N_("Answer lost");
        if (answer) answer.close();
        request.emotion = emotionFrom(http.header("X-Emotion"));
        request.follow = http.header("X-Follow") == "1";
        request.more = http.header("X-More");
        request.timer = http.header("X-Set-Timer");
        request.play = http.header("X-Play");
        request.order = urlDecode(http.header("X-Do"));
        const String updated = http.header("X-Courses");
        if (received && !saved(ANSWER_PATH, expected)) {
            http.end();
            fetchAgain(ANSWER_PATH);
        }
        if (updated.length()) {
            SD.mkdir(ZAB_NOTEPAD);
            File out = SD.open(COURSES_PATH, FILE_WRITE);
            if (out) {
                out.print(urlDecode(updated));
                out.close();
            }
        }
        if (request.timer.length()) {
            http.end();
            fetchReminders(request.timer);
        }
        if (request.order == "read=notes") {
            http.end();
            request.more = "";
            if (!fetchNotes(request.more)) request.error = N_("Cannot read the notes");
        }
    } else if (code == 204) {
        request.ignored = true;
    } else if (code == 403) {
        request.error = N_("Wrong secret code");
    } else {
        request.error = N_("No answer from the PC");
        found = false;  // son adresse a peut-etre change
    }
    http.end();
}

// Une ligne de plus dans la note « notes » du Notepad, qui a une taille limite
const char* NOTES_PATH = ZAB_NOTEPAD "/notes.txt";
constexpr size_t NOTES_MAX = 11500;

const char* addNote(const String& line) {
    SD.mkdir(ZAB_NOTEPAD);
    File file = SD.open(NOTES_PATH, FILE_APPEND);
    if (!file) return N_("Note not saved");
    const char* problem = nullptr;
    if (file.size() + line.length() > NOTES_MAX) problem = N_("Notes full : clean it in Notepad");
    else if (file.print(line + "\n") != line.length() + 1) problem = N_("Note not saved");
    file.close();
    return problem;
}

// Volume ou luminosite demandes a la voix : « +15 », « -20 » ou « 50 »
int changed(const String& value, int current) {
    const int number = value.toInt();
    return value.startsWith("+") || value.startsWith("-") ? current + number : number;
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
        const bool closed = asleep && pose.state != face::SPEAKING;
        if (closed) {  // un bruit ne lui ouvre pas les yeux
            wanted.state = face::IDLE;
            wanted.emotion = face::SLEEPY;
        }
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
        if (!closed) {
            draw();
            return;
        }
        const face::Pose awake = pose;
        pose.state = face::IDLE;
        pose.blink = 1;
        pose.lookX = 0;
        pose.lookY = 0.6f;
        draw();
        pose = awake;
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
    lcd.drawCentreString(tr(text.c_str()), 120, 119);
}

bool listening = false;  // « Pixel » active (P) ; choix garde d'une fois a l'autre

const char* hint() {
    static char text[64];
    const uint32_t left = countdown.left();
    if (left) {
        snprintf(text, sizeof(text), tr("Timer : %u:%02u"), unsigned(left / 60), unsigned(left % 60));
        return text;
    }
    return asleep ? "Zzz..." : "";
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
        "P : Pixel listening",
        "Say : Pixel, then ask",
        "Left / Right : Sensitivity",
        "Say : Set a 5 minute timer",
        "Timer speaks in this app only",
        "Say : Go to sleep",
        "Say : Open the metronome",
        "Say : How does Morse work",
        "App opened by voice : Esc = back",
        "Say : Wake me up at 7",
        "Alarm armed : it cannot hear",
        "Say : Show your animations",
        "Say : What can you do",
        "Shake it : see what happens",
        "Lay it flat : it sleeps",
        "S : Skills list",
        "Fn + Opt : Voice and speed",
        "R : Stop the answer",
        "C : Change the color",
        "Up / Down : Volume",
        "- / = : Brightness",
        "Del : Back",
        "Esc : Return to menu",
    };
    return drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), first);
}

// Ce qu'on peut lui demander, en francais puisqu'il ecoute en francais
int drawSkillsScreen(int first) {
    static const char* const LINES[] = {
        "Timer : Set a 5 minute timer",
        "Game : Rock paper scissors",
        "Game : Guess the number",
        "8 ball : Should I...",
        "Dice : Roll a die",
        "Coin : Heads or tails",
        "Joke : Tell me a joke",
        "Horoscope : My horoscope",
        "Faces : Show your animations",
        "Noises : Burp, fart",
        "Reminder : Remind me at 7 pm",
        "Shopping : Add milk to the list",
        "Translate : Translate hello to Greek",
        "Pomodoro : Start a pomodoro",
        "Sleep : Go to sleep",
        "Note : Note that...",
        "Memory : Remember that...",
        "Find : Where is the car",
        "Briefing : My briefing",
        "Settings : Speak more quietly",
        "Apps : Open the metronome",
        "Manual : How does Morse work",
        "Math : 15 percent of 80",
        "Story : Tell me a story",
        "Alarm : Wake me up at 7",
        "Sounds : Play rain 20 minutes",
        "Sounds : What sounds ?",
        "Breathe : Breathing exercise",
        "Calendar : What's on tomorrow ?",
        "Birthday : Remember a birthday...",
        "Notes : Read my notes",
        "Interpreter : French interpreter",
        "Voice : Talk like a robot",
        "Voice : Normal voice",
        "Fun : Compliment me, roast me",
        "Weather : How's the weather",
        "Wikipedia : Who is...",
        "Web : Search the internet",
        "News : The news",
        "All : What can you do",
    };
    return drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), first, false, "SKILLS");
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
    footer(N_("Listening..."), color());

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
        if (!asleep) footer(N_("Listening..."), color());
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
// "act" : une tete imposee pendant le son (rot, pet), gardee au moins sa duree
bool halted = false;  // la derniere voix a ete coupee au clavier

Next speak(Screen& screen, face::Emotion emotion, const String& path = ANSWER_PATH, int act = -1) {
    halted = false;
    File file = SD.open(path, FILE_READ);
    Wave wave;
    if (!file || !readWave(file, wave) || wave.stereo) {
        if (file) file.close();
        return Next::Home;
    }
    file.seek(wave.start);
    screen.pose.state = face::SPEAKING;
    screen.pose.emotion = emotion;
    footer("");

    uint32_t sent = 0, start = 0;
    int slot = 0;
    Next next = Next::Home;
    bool stop = false;
    const char* cut = wave.missing ? N_("Voice cut : incomplete file") : nullptr;  // pourquoi il s'arrete
    int failures = 0;
    const uint32_t begin = millis();
    while (!stop && (sent < wave.size || M5Cardputer.Speaker.isPlaying(CHANNEL) ||
                     (act >= 0 && millis() - begin < face::ACTS[act].ms))) {
        if (sent < wave.size && M5Cardputer.Speaker.isPlaying(CHANNEL) < 2) {
            int16_t* block = audio + slot * BLOCK;
            const int bytes = file.read(reinterpret_cast<uint8_t*>(block),
                                        min(uint32_t(BLOCK * 2), wave.size - sent));
            if (bytes < 2) {
                // La carte a parfois un rate : on revient au meme endroit avant d'abandonner
                if (++failures > 5) {
                    cut = N_("Voice cut : card read");
                    sent = wave.size;
                } else {
                    delay(5);
                    file.close();  // FatFs garde l'erreur sur le fichier ouvert : on le rouvre
                    file = SD.open(path, FILE_READ);
                    if (file) file.seek(wave.start + sent);
                }
            } else {
                failures = 0;
                M5Cardputer.Speaker.playRaw(block, bytes / 2, wave.rate, false, 1, CHANNEL);
                if (!sent) start = millis();
                sent += bytes;
                slot = (slot + 1) % BLOCKS;
            }
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del) stop = halted = true;
        for (char c : keys.word) {
            if (c == 'r' || c == 'R') stop = halted = true;
            if (isEscape(c)) {
                stop = halted = true;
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
        if (act >= 0) screen.show(face::actPose(act, millis() - begin));
        else screen.animate();
        delay(3);
    }
    M5Cardputer.Speaker.stop(CHANNEL);
    while (M5Cardputer.Speaker.isPlaying(CHANNEL)) delay(1);
    file.close();
    screen.pose.level = 0;
    if (cut) {
        Serial.printf("voix : %s, %u / %u octets\n", cut, unsigned(sent), unsigned(wave.size + wave.missing));
        footer(cut, WHITE);
        delay(1500);
    }
    return next;
}

// Sans le serveur du PC, Pixel ne peut rien faire : il le dit, avec un son de la carte dans la langue choisie
Next sayNoServer(Screen& screen) {
    const String path = String(ZAB_ASSISTANT "/noserver_") + I18n::CODES[I18n::lang()] + ".wav";
    if (!SD.exists(path)) return Next::Home;
    startSpeaker();
    const Next next = speak(screen, face::SAD, path);
    startMic();
    footer(N_("PC not found : start the server"), RED);
    return next;
}

// Joue les numeros demandes, l'un apres l'autre. Une touche les arrete.
Next perform(Screen& screen, const String& names) {
    footer("");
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
        http.addHeader("X-Lang", I18n::CODES[I18n::lang()]);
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

// Ce que le PC a a dire de lui-meme : un rappel, le pomodoro
struct News {
    face::Emotion emotion = face::NEUTRAL;
    String play;
    bool follow = false;
};

// Renvoie false s'il n'a rien. "lost" : le PC ne repond plus
bool fetchNews(const String& path, News& news, bool& lost) {
    lost = false;
    HTTPClient http;
    http.setConnectTimeout(800);
    http.setTimeout(8000);
    const char* wanted[] = {"X-Emotion", "X-Follow", "X-Play"};
    http.collectHeaders(wanted, 3);
    bool ready = false;
    if (http.begin(server.toString(), PORT, "/say")) {
        http.addHeader("X-Sign", sign("due"));
        http.addHeader("X-Lang", I18n::CODES[I18n::lang()]);
        const int code = http.POST("due");
        lost = code < 0;
        if (code == HTTP_CODE_OK) {
            File file = SD.open(path, FILE_WRITE);
            if (file) {
                ready = http.writeToStream(&file) > 0;
                file.close();
            }
            news.emotion = emotionFrom(http.header("X-Emotion"));
            news.follow = http.header("X-Follow") == "1";
            news.play = http.header("X-Play");
        }
        http.end();
    }
    return ready;
}

// Pose a plat sur le dos, ecran vers le ciel : il dort. Seul le geste de le
// poser compte, et une touche le reveille jusqu'au prochain.
struct Flat {
    uint32_t since = 0;
    bool laid = true;  // deja pose au demarrage : rien ne se passe

    // +1 : on vient de le poser ; -1 : on vient de le prendre ; 0 : rien
    int poll() {
        float x, y, z;
        if (!M5.Imu.isEnabled()) return 0;
        M5.Imu.update();
        if (!M5.Imu.getAccel(&x, &y, &z)) return 0;
        const bool flat = z > 0.95f && fabsf(x) < 0.18f && fabsf(y) < 0.18f;
        if (flat == laid) {
            since = millis();
            return 0;
        }
        if (millis() - since < (flat ? 2500u : 300u)) return 0;
        laid = flat;
        since = millis();
        return flat ? 1 : -1;
    }
};

// ------------------------------------------------- longues reponses par morceaux

// Le morceau suivant, cherche pendant que le precedent est dit
struct Part {
    String id;
    int number = 0;
    const char* path = nullptr;
    String more;  // vide : c'etait le dernier
    bool follow = false, ok = false;
    volatile bool done = false, cancel = false;
};

void fetchPart(Part& part) {
    const String body = "next " + part.id + " " + part.number;
    // Le meme numero redonne le meme son : un envoi rate se redemande
    for (int attempt = 0; attempt < 3 && !part.ok && !part.cancel; attempt++) {
        HTTPClient http;
        http.setConnectTimeout(3000);
        http.setTimeout(15000);
        const char* wanted[] = {"X-More", "X-Follow"};
        http.collectHeaders(wanted, 2);
        if (!http.begin(server.toString(), PORT, "/say")) continue;
        http.addHeader("X-Sign", sign(body));
        http.addHeader("X-Lang", I18n::CODES[I18n::lang()]);
        const int code = http.POST(body);
        if (code == HTTP_CODE_OK) {
            const int expected = http.getSize();
            File file = SD.open(part.path, FILE_WRITE);
            if (file) {
                part.ok = http.writeToStream(&file) > 0;
                file.close();
                part.ok = part.ok && saved(part.path, expected);  // sinon on le redemande
            }
            part.more = http.header("X-More");
            part.follow = http.header("X-Follow") == "1";
        }
        http.end();
        if (code == 404) break;  // le PC l'a oublie
    }
}

void partTask(void* argument) {
    Part& part = *static_cast<Part*>(argument);
    fetchPart(part);
    part.done = true;
    vTaskDelete(nullptr);
}

// Dit la reponse deja recue, puis ses suites. Le haut-parleur est allume
Next speakAll(Screen& screen, face::Emotion emotion, String more, bool& follow) {
    const char* playing = ANSWER_PATH;
    const char* coming = PART_PATH;  // jamais celui qu'on est en train de lire
    for (int number = 1;; number++) {
        const bool again = more.length();
        Part part;
        part.id = more;
        part.number = number;
        part.path = coming;
        if (again && xTaskCreatePinnedToCore(partTask, "part", 8192, &part, 1, nullptr, 0) != pdPASS) {
            fetchPart(part);
            part.done = true;
        }
        Next next = speak(screen, emotion, playing);
        bool stopped = halted || next != Next::Home;
        while (again && !part.done) {  // la tache ecrit encore : on l'attend avant de sortir
            const CardputerWifi::Keys keys = CardputerWifi::readKeys();
            if (keys.del) stopped = true;
            for (char c : keys.word) {
                if (c == 'r' || c == 'R') stopped = true;
                if (isEscape(c)) {
                    stopped = true;
                    next = Next::Menu;
                }
            }
            part.cancel = stopped;
            screen.animate();
            delay(5);
        }
        if (!again || stopped) return next;
        if (!part.ok) {
            footer(N_("Voice cut : download"), WHITE);
            delay(1500);
            return next;
        }
        more = part.more;
        follow = follow || part.follow;
        std::swap(playing, coming);
    }
}

// ------------------------------------------- synchronisation de Google Agenda

const char* SYNC_PATH = ZAB_ASSISTANT "/_sync.json";

// Envoie "body" au PC et range sa reponse dans "path"
bool fetchFile(const char* route, const String& body, const char* path) {
    HTTPClient http;
    http.setConnectTimeout(3000);
    http.setTimeout(20000);
    bool ready = false;
    if (http.begin(server.toString(), PORT, route)) {
        http.addHeader("X-Sign", sign(body));
        http.addHeader("X-Lang", I18n::CODES[I18n::lang()]);
        if (http.POST(body) == HTTP_CODE_OK) {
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

// ------------------------------------------------------ voix et vitesse (ecran Options)

const char* const VOICE_IDS[] = {"normale", "robot", "geant", "ogre", "souris", "lutin", "helium", "fantome"};
const char* const VOICE_NAMES[] = {N_("Pixel"), N_("Robot"), N_("Giant"), N_("Ogre"), N_("Mouse"), N_("Elf"), N_("Helium"), N_("Ghost")};
const char* const SPEED_NAMES[] = {N_("Very slow"), N_("Slow"), N_("Normal"), N_("Fast"), N_("Very fast")};
const char* const CHARACTER_IDS[] = {"normal", "grognon", "coach", "pirate", "majordome", "dragueur", "grossier", "technique"};
const char* const CHARACTER_NAMES[] = {N_("Usual"), N_("Grumpy"), N_("Coach"), N_("Pirate"), N_("Butler"), N_("Flirt"), N_("Rude"), N_("Technical")};
constexpr int VOICE_COUNT = 8, SPEED_COUNT = 5, CHARACTER_COUNT = 8;

// Le PC garde les reglages : "options" les lit, "options voix=robot" en change un
bool askOptions(const String& body, int& voice, int& speed, int& character) {
    HTTPClient http;
    http.setConnectTimeout(2000);
    http.setTimeout(8000);
    bool ready = false;
    if (http.begin(server.toString(), PORT, "/say")) {
        http.addHeader("X-Sign", sign(body));
        http.addHeader("X-Lang", I18n::CODES[I18n::lang()]);
        if (http.POST(body) == HTTP_CODE_OK) {
            const String answer = http.getString();  // « voix=robot;vitesse=3 »
            const int cut = answer.indexOf(";vitesse=");
            if (answer.startsWith("voix=") && cut > 0) {
                const String id = answer.substring(5, cut);
                for (int i = 0; i < VOICE_COUNT; i++) {
                    if (id == VOICE_IDS[i]) voice = i;
                }
                speed = constrain(int(answer.substring(cut + 9).toInt()) - 1, 0, SPEED_COUNT - 1);
                const int last = answer.indexOf(";caractere=");  // absent d'un serveur plus ancien
                const String mood = last > 0 ? answer.substring(last + 11) : String("normal");
                for (int i = 0; i < CHARACTER_COUNT; i++) {
                    if (mood == CHARACTER_IDS[i]) character = i;
                }
                ready = true;
            }
        }
        http.end();
    }
    return ready;
}

void drawOptions(int row, int voice, int speed, int character) {
    auto& lcd = M5Cardputer.Display;
    lcd.fillScreen(BLACK);
    lcd.setTextSize(1);  // la police de base fait deja 16 points
    lcd.setTextColor(color(), BLACK);
    lcd.drawString(tr("OPTIONS"), 8, 8);
    const String lines[] = {String(tr("Voice")) + " : " + tr(VOICE_NAMES[voice]), String(tr("Speed")) + " : " + tr(SPEED_NAMES[speed]),
                            String(tr("Character")) + " : " + tr(CHARACTER_NAMES[character])};
    for (int i = 0; i < 3; i++) {
        lcd.setTextColor(i == row ? BLACK : WHITE, i == row ? color() : BLACK);
        lcd.drawString(lines[i], 8, 30 + i * 22);
    }
    lcd.setTextColor(DARKGREY, BLACK);
    lcd.drawCentreString(tr("Up / Down, then Left / Right"), 120, 98);
}

// Renvoie Menu si on quitte l'application avec Esc
Next optionsScreen(Screen& screen) {
    if (!found) found = findServer();
    int voice = 0, speed = 2, character = 0, row = 0;
    if (!found || !askOptions("options", voice, speed, character)) {
        footer(N_("PC not found : start the server"), RED);
        delay(1500);
        return Next::Home;
    }
    drawOptions(row, voice, speed, character);
    for (;;) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del) return Next::Home;
        if (keys.enter) {  // un exemple avec la voix choisie
            if (fetchFile("/say", "options test", ANSWER_PATH)) {
                startSpeaker();
                const Next next = speak(screen, face::JOY);
                startMic();
                if (next != Next::Home) return next;
            }
            drawOptions(row, voice, speed, character);
        }
        for (char c : keys.word) {
            if (isEscape(c)) return Next::Menu;
            if (c == ';' || c == '.') {
                row = constrain(row + (c == ';' ? -1 : 1), 0, 2);
            } else if (c == ',' || c == '/') {
                const int step = c == '/' ? 1 : -1;
                const String body = row == 0
                    ? String("options voix=") + VOICE_IDS[(voice + step + VOICE_COUNT) % VOICE_COUNT]
                    : row == 1 ? String("options vitesse=") + (constrain(speed + step, 0, SPEED_COUNT - 1) + 1)
                               : String("options caractere=") + CHARACTER_IDS[(character + step + CHARACTER_COUNT) % CHARACTER_COUNT];
                if (!askOptions(body, voice, speed, character)) {
                    footer(N_("PC not found : start the server"), RED);
                    delay(1500);
                }
            } else {
                continue;
            }
            drawOptions(row, voice, speed, character);
        }
        delay(10);
    }
}

// Une phrase du PC, dite pendant la synchronisation
Next tell(Screen& screen, const String& what, face::Emotion emotion) {
    if (!fetchFile("/say", "sync " + what, ANSWER_PATH)) return Next::Home;
    startSpeaker();
    const Next next = speak(screen, emotion);
    startMic();
    return next;
}

void showImport(int done, int total) {
    if (done % 5 == 0 || done == total) footer(String(tr("Import")) + " : " + String(done) + " / " + String(total), color());
}

// Attend que le PC ait lu l'agenda (2 minutes au plus), puis le fusionne
Next syncCalendar(Screen& screen, const char*& problem, face::Emotion& mood) {
    auto fail = [&](const char* what, const char* shown) {
        problem = shown;
        mood = face::SAD;
        return tell(screen, String("error ") + what, face::SAD);
    };
    screen.pose.state = face::WAITING;
    screen.pose.emotion = face::FOCUS;
    footer(N_("Reading Google...  Esc : Stop"), color());
    const uint32_t began = millis();
    const char* body = "start";
    bool told = false;
    String head;
    while (true) {
        if (!fetchFile("/calendar", body, SYNC_PATH)) return fail("pc", N_("No answer from the PC"));
        body = "poll";
        File file = SD.open(SYNC_PATH, FILE_READ);
        char start[64] = "";
        if (file) {
            file.read(reinterpret_cast<uint8_t*>(start), sizeof(start) - 1);
            file.close();
        }
        head = start;
        if (head.indexOf("\"state\":\"ok\"") >= 0) break;
        if (head.indexOf("\"state\":\"error\"") >= 0) {
            const char* what = head.indexOf("address") >= 0   ? "address"
                               : head.indexOf("refused") >= 0 ? "refused"
                               : head.indexOf("library") >= 0 ? "library"
                                                              : "internet";
            return fail(what, N_("Sync failed"));
        }
        if (!told && head.indexOf("\"state\":\"address\"") >= 0) {
            told = true;
            const Next next = tell(screen, "address x", face::NEUTRAL);
            if (next == Next::Menu) return next;
            screen.pose.state = face::WAITING;
            footer(N_("Paste the address on the PC"), color());
        }
        if (millis() - began > 120000) return fail("internet", N_("Sync : too long"));
        const uint32_t asked = millis();
        while (millis() - asked < 2500) {
            for (char c : CardputerWifi::readKeys().word) {
                if (isEscape(c)) return Next::Home;
            }
            screen.animate();
            delay(5);
        }
    }

    File file = SD.open(SYNC_PATH, FILE_READ);
    const int count = file && file.find("\"count\":") ? file.parseInt() : 0;
    if (file) file.close();
    const Next next = tell(screen, "import " + String(count), face::JOY);
    if (next == Next::Menu) return next;

    screen.pose.state = face::WAITING;
    screen.pose.emotion = face::FOCUS;
    screen.animate();
    footer(N_("Import..."), color());
    int omitted = 0;
    const int added = Agenda::importGoogle(SYNC_PATH, omitted, showImport);
    SD.remove(SYNC_PATH);
    if (added == -1) return fail("pc", N_("Sync : incomplete answer"));
    if (added < 0) return fail("card", N_("Calendar not saved"));
    mood = face::JOY;
    return tell(screen, "done " + String(added) + " " + String(omitted), face::JOY);
}

// Envoie la question enregistree et dit la reponse. Le micro est allume a
// l'entree comme a la sortie.
Next exchange(Screen& screen, Request& request, const char*& problem, face::Emotion& mood) {
    // Avec « Pixel », on ne sait pas encore si on nous parle : visage discret
    auto think = [&screen]() {
        screen.pose.state = face::WAITING;
        screen.pose.emotion = face::FOCUS;
        footer(N_("Thinking..."), color());
    };
    if (request.wake) {
        screen.pose.state = face::IDLE;
        if (!asleep) footer("...");
    } else {
        think();
    }

    if (xTaskCreatePinnedToCore(requestTask, "ask", 10240, &request, 1, nullptr, 0) != pdPASS) {
        problem = N_("Not enough memory");
        return Next::Home;
    }
    bool leave = false, shown = !request.wake;
    const uint32_t asked = millis();
    while (!request.done) {  // Esc : on sort des que la tache a fini
        // D'abord concentre, puis songeur si la reflexion dure
        if (millis() - asked > 1200) {
            if (!shown && !asleep) think();  // le PC a garde la phrase : il repond
            shown = true;
            screen.pose.emotion = face::THINKING;
        }
        for (char c : CardputerWifi::readKeys().word) {
            if (isEscape(c)) {
                leave = true;
                footer(N_("Leaving..."));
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
        return found ? Next::Home : sayNoServer(screen);
    }
    if (request.ignored) return Next::Home;
    asleep = false;  // on lui parle : il se reveille
    const bool toSleep = request.play.endsWith("sommeil");
    if (toSleep) request.play = "";
    // Le decompte part de la question, pas de la fin du telechargement des rappels
    if (request.timer.length()) readTimer(request.timer, asked, countdown);
    CardputerWifi::wakeScreen();
    mood = request.emotion;
    const int equals = request.order.indexOf('=');
    const String order = request.order.substring(0, equals > 0 ? equals : 0);
    const String value = request.order.substring(equals + 1);
    if (order == "note") {
        if ((problem = addNote(value))) {  // il ne dit pas « c'est note » pour rien
            mood = face::SAD;
            return Next::Home;
        }
    } else if (order == "event" || order == "unevent") {
        const bool done = order == "event" ? Agenda::addFromText(value) : Agenda::remove(value.toInt());
        if (!done) {
            problem = N_("Calendar not saved");
            mood = face::SAD;
            return Next::Home;
        }
    } else if (order == "volume") {
        volume = constrain(changed(value, volume), 10, 100);  // il reste audible
    } else if (order == "brightness") {
        brightness = constrain(changed(value, brightness), 10, 100);
        Config::set("brightness", brightness);
    }
    startSpeaker();  // applique le volume et la luminosite
    // « avant|apres » : par exemple le suspense avant d'annoncer le de
    if (request.play.startsWith("=")) {
        const Next during = speak(screen, request.emotion, ANSWER_PATH, face::actIndex(request.play.c_str() + 1));
        startMic();
        return during;
    }
    const int bar = request.play.indexOf('|');
    Next next = bar < 0 ? Next::Home : perform(screen, request.play.substring(0, bar));
    if (next == Next::Home) next = speakAll(screen, request.emotion, request.more, request.follow);
    if (next == Next::Home && request.play.length()) next = perform(screen, request.play.substring(bar + 1));
    startMic();
    asleep = toSleep;
    if (order == "sync" && next == Next::Home) return syncCalendar(screen, problem, mood);  // apres l'annonce
    if (order == "app" && next == Next::Home) {  // il l'annonce, puis l'ouvre
        wantedApp = value;
        return Next::Menu;
    }
    return next;
}

// Question posee en maintenant R ; "follow" : le PC attend une reponse
Next converse(Screen& screen, const char*& problem, face::Emotion& mood, bool& follow) {
    if (record(screen) < MIN_BYTES) {
        problem = N_("Hold R while you talk");
        return Next::Home;
    }
    Request request;
    const Next next = exchange(screen, request, problem, mood);
    follow = request.follow;
    return next;
}

// Phrase entendue par l'ecoute. Quand l'assistant attend une reponse ("follow"),
// elle est ecoutee aussitot, sans « Pixel », et ainsi de suite.
Next overheard(Screen& screen, Ear& ear, const char*& problem, face::Emotion& mood, bool& answered,
               bool follow = false) {
    bool leave = false;
    while (true) {
        if (follow) {
            const uint32_t since = millis();
            bool heard = false;
            while (!heard) {
                screen.pose.state = face::LISTENING;
                screen.pose.emotion = face::NEUTRAL;
                footer(N_("Your answer ?"), color());
                while (!ear.started()) {
                    for (char c : CardputerWifi::readKeys().word) {
                        if (isEscape(c)) return Next::Menu;
                        pendingKey = c;
                        return Next::Home;
                    }
                    if (millis() - since > ANSWER_WAIT) return Next::Home;
                    screen.animate();
                    delay(2);
                }
                heard = ear.phrase(screen, leave) > 0;
                if (leave) return Next::Menu;
                if (pendingKey) return Next::Home;
                // Un simple bruit : on continue d'attendre la reponse
            }
        } else if (!ear.phrase(screen, leave)) {
            return leave ? Next::Menu : Next::Home;
        }
        Request request;
        request.wake = !follow;
        const Next next = exchange(screen, request, problem, mood);
        if (!request.ignored && !request.error) answered = true;
        ear.reset();
        if (next != Next::Home || !request.follow) return next;
        follow = true;
    }
}

// Rappel ou fin du minuteur : ecran rallume, puis la voix, sans sonnerie. Micro
// allume avant et apres.
Next announce(Screen& screen, int index) {
    const bool last = countdown.at[index] == 0;
    CardputerWifi::wakeScreen();
    screen.pose.emotion = face::SURPRISE;
    startSpeaker();
    // Sans la voix (PC eteint a la commande), un bip pour ne pas finir en silence
    if (last && !SD.exists(reminderPath(index))) {
        footer(N_("Timer done"), color());
        M5Cardputer.Speaker.tone(1320, 200);
        delay(1500);
    }
    const Next next = speak(screen, face::JOY, reminderPath(index));
    if (last) countdown.active = false;
    startMic();
    return next;
}

}  // namespace

const char* runAssistant() {
    wantedApp = "";
    if (!CardputerWifi::beginSD()) {
        CardputerWifi::showAndWait("No SD card", "Insert a card");
        return nullptr;
    }
    setupAudio();  // lit aussi la couleur enregistree
    applySettings();
    File secret = SD.open(TOKEN_PATH, FILE_READ);
    token = secret ? secret.readStringUntil('\n') : String();
    if (secret) secret.close();
    token.trim();
    if (token.length() < 16) {
        CardputerWifi::showAndWait("Assistant", N_("No secret code on the card"));
        return nullptr;
    }
    std::unique_ptr<int16_t[]> memory(new (std::nothrow) int16_t[MEMORY]);
    if (!memory) {
        CardputerWifi::showAndWait("Assistant", N_("Not enough memory"));
        return nullptr;
    }
    audio = memory.get();
    Screen screen;
    screen.begin();
    drawScreen(screen);
    footer(N_("Looking for the PC..."));
    found = findServer();
    if (!startMic()) {
        CardputerWifi::showAndWait("Assistant", "Microphone unavailable");
        return nullptr;
    }
    drawScreen(screen);
    if (!found) footer(N_("PC not found : start the server"), RED);

    face::Emotion mood = face::NEUTRAL;
    Ear ear;
    ear.sensitivity = constrain(Config::getInt("wakeSensitivity", 3), 1, 5);
    pendingKey = 0;
    asleep = false;
    listening = Config::getInt("wakeListening", 0) != 0;
    Dates::readClock("Assistant");  // pour l'agenda
    drawScreen(screen);
    if (!found) {
        footer(N_("PC not found : start the server"), RED);
    }
    uint32_t used = millis();  // dernier echange : sans rien, l'ecran s'eteint
    bool dozed = false, hearing = false;
    uint32_t shownLeft = 0;
    uint32_t moodEnd = 0, overlayEnd = 0;
    const String latePath = ZAB_ASSISTANT "/_late.wav";
    const String newsPath = ZAB_ASSISTANT "/_news.wav";
    uint32_t newsCheck = millis() + 5000;
    Flat flat;
    bool napping = false;
    uint32_t lateCheck = millis() + 20000;
    bool lateSaid = false;
    Shake shake;
    Life life;
    life.attention();
    bool help = false, skills = false, running = true;  // help : une liste est affichee
    int helpLine = 0;
    if (!found) running = sayNoServer(screen) != Next::Menu;
    while (running) {
        CardputerWifi::Keys keys = CardputerWifi::readKeys();
        const int due = countdown.due();
        if (due >= 0) {
            help = false;
            const bool slept = asleep;
            asleep = false;
            drawScreen(screen);
            if (announce(screen, due) == Next::Menu) break;
            asleep = slept;
            hearing = false;
            used = millis();
            screen.pose.state = face::IDLE;
            moodEnd = millis() + 4000;
            footer(hint());
            continue;
        }
        // Pose a plat : il se tait et dort ; repris en main : il revient
        const int moved = flat.poll();
        if (asleep) {
            napping = false;  // il dort deja, et doit entendre son nom
        } else if (moved > 0 && !help) {
            napping = true;
            footer("Zzz...");
            CardputerWifi::sleepScreen();
        } else if (napping && (moved < 0 || !CardputerWifi::screenAsleep() || keys.word.size() || keys.del)) {
            napping = false;
            dozed = false;
            used = millis();
            CardputerWifi::wakeScreen();
            drawScreen(screen);
            life.attention();
            hearing = false;
        }
        // Rappels et pomodoro : le PC est interroge de temps en temps
        if (!help && !ear.loud && int32_t(millis() - newsCheck) > 0) {
            newsCheck = millis() + 15000;
            if (!found) {
                found = findServer();
                hearing = false;
                if (found) footer(hint());  // efface « PC not found »
            }
            News news;
            bool lost = false;
            if (found && fetchNews(newsPath, news, lost)) {
                hearing = false;
                CardputerWifi::wakeScreen();
                const bool slept = asleep;
                bool answered = false;
                asleep = false;
                startSpeaker();
                Next next = speak(screen, news.emotion, newsPath);
                if (next == Next::Home && news.play.length()) next = perform(screen, news.play);
                startMic();
                if (next == Next::Home && news.follow) {
                    ear.reset();
                    const char* problem = nullptr;
                    face::Emotion felt = face::NEUTRAL;
                    next = overheard(screen, ear, problem, felt, answered, true);
                }
                if (next == Next::Menu) break;
                if (slept && !answered) asleep = true;
                if (napping) CardputerWifi::sleepScreen();
                used = millis();
                screen.pose.state = face::IDLE;
                moodEnd = millis() + 4000;
                footer(hint());
            }
            if (lost) found = false;  // on le recherchera au prochain tour
        }
        // Secoue : il a le tournis, meme s'il dormait
        if (!help && !asleep && shake.felt()) {
            CardputerWifi::wakeScreen();
            dozed = false;
            used = millis();
            life.attention();
            screen.active = millis();
            life.start("tournis");
        }
        // Une fois par soiree, il dit qu'il a sommeil
        if (!help && !dozed && !napping && !asleep && !lateSaid && int32_t(millis() - lateCheck) > 0 && !countdown.active) {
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
        if (listening && !help && !napping) {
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
            } else if (c == CardputerWifi::HELP_KEY) {
                help = !help;
                skills = false;
                if (help) helpLine = drawHelpScreen(0);
                else drawScreen(screen);
            } else if (c == 's' || c == 'S') {
                help = !(help && skills);  // S de nouveau : retour au visage
                skills = help;
                if (help) helpLine = drawSkillsScreen(0);
                else drawScreen(screen);
            } else if (help) {
                const int step = c == ';' ? -1 : c == '.' ? 1 : 0;
                if (step) helpLine = skills ? drawSkillsScreen(helpLine + step) : drawHelpScreen(helpLine + step);
            } else if (c == 'r' || c == 'R') {
                screen.active = millis();  // il se reveille
                asleep = false;
                const char* problem = nullptr;
                ear.reset();
                life.act = -1;
                bool follow = false, answered = false;
                Next next = converse(screen, problem, mood, follow);
                if (next == Next::Home && follow) {  // il a pose une question
                    ear.reset();
                    next = overheard(screen, ear, problem, mood, answered, true);
                }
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
            } else if (c == CardputerWifi::OPTIONS_KEY) {
                screen.active = millis();
                asleep = false;
                const Next next = optionsScreen(screen);
                life.attention();
                ear.reset();
                used = millis();
                hearing = false;
                screen.pose.state = face::IDLE;
                if (next == Next::Menu) running = false;
                else drawScreen(screen);
                break;
            } else if (c == 'p' || c == 'P') {
                listening = !listening;
                Config::set("wakeListening", listening ? 1 : 0);
                ear.reset();
                drawScreen(screen);
            } else if (listening && (c == ',' || c == '/')) {
                ear.sensitivity = constrain(ear.sensitivity + (c == '/' ? 1 : -1), 1, 5);
                Config::set("wakeSensitivity", ear.sensitivity);
                footer(String(tr("Sensitivity")) + " : " + String(ear.sensitivity) + " / 5", color());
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
        if (asleep) {  // ni mimique ni humeur en attente
            life.act = -1;
            moodEnd = 0;
            screen.pose.emotion = face::NEUTRAL;
        }
        if (!help && !overlayEnd) {
            if (!dozed && !napping && !asleep && !moodEnd) life.tick(screen);
            if (life.act < 0 || moodEnd) screen.animate();
        }
        delay(5);
    }
    startSpeaker();
    SD.remove(QUESTION_PATH);
    SD.remove(ANSWER_PATH);
    SD.remove(ZAB_ASSISTANT "/_late.wav");
    SD.remove(ZAB_ASSISTANT "/_news.wav");
    token = "";
    return wantedApp.length() ? wantedApp.c_str() : nullptr;
}
