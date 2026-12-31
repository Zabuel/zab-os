// Fireworks : un feu d'artifice au-dessus de la ville, a regarder et a ecouter.
// Les fusees partent seules (ou avec Espace), trois jets jaillissent du sol (J) ; les sons sont calcules
// au fil de l'eau.
#include <SD.h>
#include "fonts_latin.h"
#include "i18n.h"
#include <freertos/queue.h>
#include <math.h>
#include <atomic>
#include <memory>

#include "apps.h"
#include "game.h"
#include "player.h"
#include "widgets.h"

namespace {

constexpr int RATE = 16000, BLOCK = 512, CHANNEL = 1;
constexpr int WATER = 116;  // en dessous, le reflet

float unit() { return esp_random() / 4294967295.0f; }
float between(float low, float high) { return low + (high - low) * unit(); }

// Sifflement de la montee, detonation sourde, puis crepitement ; et le souffle des jets
enum Sound : uint8_t { SILENT, WHISTLE, BOOM, CRACKLE, FOUNTAIN };

struct Voice {
    Sound sound = SILENT;
    int at = 0, length = 0;  // en echantillons ; "at" negatif : pas encore
    float gain = 0, phase = 0, low = 0, deep = 0;
    float first = 0, second = 0, pace = 0;  // enveloppes et allure, recalculees toutes les 2 ms
};

struct Order {
    Sound sound;
    float seconds, gain, delaySeconds;
};

// Tourne dans sa propre tache, sur l'autre coeur : le dessin ne le fait pas attendre, ni l'inverse
struct Mixer {
    static constexpr int VOICES = 10, TABLE = 256;
    // L'echo des detonations, comme renvoye par les immeubles : un point sur 4 suffit a ces sons sourds
    static constexpr int ECHO = RATE * 27 / 100 / 4;  // 270 ms
    float echo[ECHO] = {0};
    float gathered = 0;
    int echoAt = 0, quarter = 0, tail = 0;  // "tail" : echantillons d'echo encore a jouer
    Voice voices[VOICES];
    int16_t blocks[3][BLOCK];
    float wave[TABLE];
    int slot = 0;
    uint32_t noiseState = 0x9E3779B9;
    QueueHandle_t orders = nullptr;
    std::atomic<bool> stop{false}, done{true};
    std::atomic<uint32_t> busy{0};  // microsecondes passees a calculer

    bool begin() {
        for (int i = 0; i < TABLE; i++) wave[i] = sinf(TWO_PI * i / TABLE);
        orders = xQueueCreate(16, sizeof(Order));
        if (!orders) return false;
        done = false;
        if (xTaskCreatePinnedToCore(run, "fireworks", 4096, this, 2, nullptr, PRO_CPU_NUM) == pdPASS) return true;
        done = true;
        return false;
    }

    void end() {
        stop = true;
        while (!done) delay(5);
        M5Cardputer.Speaker.stop(CHANNEL);
        while (M5Cardputer.Speaker.isPlaying(CHANNEL)) delay(1);  // les blocs vont etre liberes
        if (orders) vQueueDelete(orders);
        orders = nullptr;
    }

    void add(Sound sound, float seconds, float gain, float delaySeconds = 0) {
        const Order order = {sound, seconds, gain, delaySeconds};
        xQueueSend(orders, &order, 0);
    }

    static void run(void* self) {
        Mixer& mixer = *static_cast<Mixer*>(self);
        while (!mixer.stop) {
            mixer.take();
            mixer.feed();
            delay(4);  // laisse vivre le reste de ce coeur
        }
        mixer.done = true;
        vTaskDelete(nullptr);
    }

    void take() {
        Order order;
        while (xQueueReceive(orders, &order, 0) == pdTRUE) {
            for (Voice& v : voices) {
                if (v.sound != SILENT) continue;
                v = Voice();
                v.sound = order.sound;
                v.length = order.seconds * RATE;
                v.at = -int(order.delaySeconds * RATE);
                v.gain = order.gain;
                break;
            }
        }
    }

    float noise() {  // bien plus rapide que le generateur materiel
        noiseState ^= noiseState << 13;
        noiseState ^= noiseState >> 17;
        noiseState ^= noiseState << 5;
        return int32_t(noiseState) * (1.0f / 2147483648.0f);
    }

    float sine(float& phase, float turns) {  // "phase" en tours
        phase += turns;
        if (phase >= 1) phase -= 1;
        return wave[int(phase * TABLE) & (TABLE - 1)];
    }

    // Ce qui change lentement
    static void shape(Voice& v) {
        const float t = v.at / float(RATE), part = v.at / float(v.length);
        if (v.sound == WHISTLE) {
            v.first = sinf(PI * part);
            v.pace = (1500 + 1900 * part) / RATE;
        } else if (v.sound == BOOM) {
            v.first = 5.5f * expf(-3.2f * t);
            v.second = 0.9f * expf(-4.5f * t);
            v.pace = (38 + 55 * expf(-18 * t)) / RATE;
        } else if (v.sound == CRACKLE) {
            v.first = 0.012f * expf(-2.6f * t);
        } else {
            v.first = min(1.0f, min(part * 8, (1 - part) * 3));
        }
    }

    float sample(Voice& v) {
        if ((v.at & 31) == 0) shape(v);
        const float n = noise();
        if (v.sound == WHISTLE) return (0.07f * sine(v.phase, v.pace) + 0.02f * n) * v.first * v.gain;
        if (v.sound == BOOM) {
            const float cut = 0.035f + 0.19f * v.second * v.second * v.second;  // deux filtres : un bruit etouffe
            v.low += cut * (n - v.low);
            v.deep += cut * (v.low - v.deep);
            return (v.deep * v.first + sine(v.phase, v.pace) * v.second) * v.gain;
        }
        if (v.sound == FOUNTAIN) {  // un souffle qui chuinte, seme de petits claquements
            const float hiss = n - v.low;
            v.low = n;
            if (noise() < -0.992f) v.deep = (n < 0 ? -1 : 1) * (0.55f + 0.25f * n);
            const float snap = v.deep;
            v.deep *= -0.7f;
            return (0.07f * hiss + snap) * v.first * v.gain;
        }
        if (noise() * 0.5f + 0.5f < v.first) v.low = (n < 0 ? -1 : 1) * (0.4f + 0.6f * fabsf(noise()));
        const float out = v.low * v.gain;
        v.low *= -0.72f;  // un claquement bref et clair
        return out;
    }

    void feed() {
        if (M5Cardputer.Speaker.isPlaying(CHANNEL) >= 2) return;
        bool any = false;
        for (const Voice& v : voices) {
            any = any || v.sound != SILENT;
            if (v.sound == BOOM && v.at >= 0) tail = ECHO * 4 * 5;  // cinq rebonds et l'echo est eteint
        }
        if (!any && tail <= 0) return;
        const uint32_t started = micros();
        int16_t* out = blocks[slot];
        float sum[64], booms[64];
        for (int from = 0; from < BLOCK; from += 64) {
            for (float& s : sum) s = 0;
            for (float& s : booms) s = 0;
            for (Voice& v : voices) {
                if (v.sound == SILENT) continue;
                for (int i = 0; i < 64; i++) {
                    if (v.at >= 0) {
                        const float value = sample(v);
                        sum[i] += value;
                        if (v.sound == BOOM) booms[i] += value;
                    }
                    if (++v.at >= v.length) {
                        v.sound = SILENT;
                        break;
                    }
                }
            }
            for (int i = 0; i < 64; i++) {  // ecretage doux, proche de tanh
                const float now = echo[echoAt], next = echo[(echoAt + 1) % ECHO];
                const float back = now + (next - now) * quarter * 0.25f;
                gathered += booms[i];
                if (++quarter == 4) {
                    echo[echoAt] = gathered * 0.25f + 0.35f * back;
                    echoAt = (echoAt + 1) % ECHO;
                    gathered = 0;
                    quarter = 0;
                }
                const float x = constrain(sum[i] + 0.32f * back, -3.0f, 3.0f);
                out[from + i] = int16_t(29000 * x * (27 + x * x) / (27 + 9 * x * x));
            }
        }
        tail -= BLOCK;
        busy += micros() - started;
        M5Cardputer.Speaker.playRaw(out, BLOCK, RATE, false, 1, CHANNEL, false);
        slot = (slot + 1) % 3;
    }
};

// SPHERE : une boule ; RING : un anneau ; WILLOW : un saule dore ; GLITTER : qui crepite ; HEART : un coeur ;
// BERTHA : la grosse Bertha, enorme et multicolore
enum Shape : uint8_t { SPHERE, RING, WILLOW, GLITTER, HEART, BERTHA };

// L'image : 16 couleurs a soi, chaque teinte avec sa version sombre qui fait le halo. Double tampon
// par bandes : l'ecran entier (16 Ko) s'il tient, sinon des tranches composees l'une apres l'autre
enum Dot : uint8_t { EMPTY_DOT, WHITE_DOT, GREY_DOT, TOWN_DOT, BRIGHT = 4, HALO = 10 };
enum Hue : uint8_t { GOLD, PINK_HUE, CYAN_HUE, GREEN_HUE, VIOLET_HUE, ORANGE_HUE, HUES };

struct Picture : M5Canvas {
    bool ok = false;
    int band = 0, top = 0;  // hauteur d'une tranche, et premiere ligne de celle en cours

    Picture() : M5Canvas(&M5Cardputer.Display) {
        setColorDepth(4);
        for (int rows : {135, 68, 45, 27, 17}) {
            if (createSprite(240, rows) != nullptr) {
                band = rows;
                break;
            }
        }
        ok = band > 0;
        if (!ok) return;
        static const uint16_t INKS[16] = {0x0000, 0xFFFF, 0x52AA, 0x10C6,
                                          0xFEA0, 0xFB56, 0x3EFF, 0x47E8, 0xBB9F, 0xFC60,   // vives
                                          0x6260, 0x608A, 0x01EA, 0x0261, 0x40AD, 0x6980};  // halos
        for (int i = 0; i < 16; i++) setPaletteColor(i, INKS[i]);
        setFont(&Fonts::small);
        pixels = static_cast<uint8_t*>(getBuffer());
    }

    // "paint" dessine toute l'image a chaque tranche ; ce qui en sort est ignore
    template <class Paint>
    void compose(Paint paint) {
        for (top = 0; top < 135; top += band) {
            paint();
            pushSprite(0, top);
        }
    }

    // Ecrit droit dans la memoire de l'image (4 bits par point, le pair en haut de l'octet) : bien plus
    // rapide que les fonctions generales. Coordonnees de l'ecran
    uint8_t* pixels = nullptr;

    void span(int x, int y, int w, uint8_t ink) {
        y -= top;
        if (y < 0 || y >= band) return;
        if (x < 0) {
            w += x;
            x = 0;
        }
        if (x + w > 240) w = 240 - x;
        if (w <= 0) return;
        uint8_t* at = pixels + y * 120 + (x >> 1);
        if (x & 1) {
            *at = (*at & 0xF0) | ink;
            at++;
            w--;
        }
        for (; w >= 2; w -= 2) *at++ = ink << 4 | ink;
        if (w) *at = (*at & 0x0F) | (ink << 4);
    }
    void dot(int x, int y, uint8_t ink) {
        y -= top;
        if (unsigned(x) >= 240 || unsigned(y) >= unsigned(band)) return;
        uint8_t& at = pixels[y * 120 + (x >> 1)];
        at = x & 1 ? (at & 0xF0) | ink : (at & 0x0F) | (ink << 4);
    }
    void box(int x, int y, int w, int h, uint8_t ink) {
        for (int row = 0; row < h; row++) span(x, y + row, w, ink);
    }
    void line(int x0, int y0, int x1, int y1, uint8_t ink) {
        const int dx = abs(x1 - x0), dy = -abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
        for (int error = dx + dy;;) {
            dot(x0, y0, ink);
            if (x0 == x1 && y0 == y1) return;
            const int twice = 2 * error;
            if (twice >= dy) {
                error += dy;
                x0 += sx;
            }
            if (twice <= dx) {
                error += dx;
                y0 += sy;
            }
        }
    }
    void disc(int x, int y, int r, uint8_t ink) {
        for (int row = -r; row <= r; row++) {
            const int half = sqrtf(float(r * r + r - row * row));
            span(x - half, y + row, 2 * half + 1, ink);
        }
    }
    void text(const String& words, int x, int y) { drawCentreString(tr(words.c_str()), x, y - top); }
};

struct Rocket {
    bool on = false;
    float x, y, speed, top, vx;
    uint8_t hue;
    Shape shape;
};

struct Spark {
    float x, y, vx, vy;
    int16_t life = 0, full = 1;
    uint8_t hue;
    Shape shape;
};

// L'eclair d'une detonation : un nuage de points autour d'elle, qui s'elargit
struct Flash {
    int16_t x, y;
    uint8_t hue, age = 0;  // 0 : eteint
};

struct Show {
    static constexpr int ROCKETS = 5, SPARKS = 240, JETS = 180, FLASHES = 4;
    static constexpr int FOUNTAIN_FRAMES = 80;
    Rocket rockets[ROCKETS];
    Spark sparks[SPARKS];
    Spark jets[JETS];
    Flash flashes[FLASHES];
    Mixer mixer;
    int thin = 1;               // 2 : moitie moins de particules
    bool mirror = true;         // les reflets dans l'eau
    int shots = ROCKETS;        // fusees en l'air au plus
    int next = 0, nextJet = 0, nextFlash = 0;  // les plus anciens sont repris les premiers
    int pouring = 0;                           // images pendant lesquelles les jets jaillissent
    uint8_t jetHue[3] = {GOLD, GOLD, GOLD};
    int glow = 0;  // images pendant lesquelles les toits gardent la couleur du dernier eclat
    uint8_t glowHue = GOLD;

    static uint8_t anyHue() { return esp_random() % HUES; }

    // Le scintillement : le meme tirage pour toutes les tranches d'une image
    uint32_t seed = 1;
    float flicker() {
        seed = seed * 1664525 + 1013904223;
        return (seed >> 8) / 16777216.0f;
    }

    void launch() {
        int flying = 0;
        for (const Rocket& r : rockets) flying += r.on;
        if (flying >= shots) return;
        for (Rocket& r : rockets) {
            if (r.on) continue;
            r.on = true;
            r.x = between(30, 210);
            r.y = WATER - 14;
            r.top = between(24, 56);
            r.speed = between(2.3f, 3.1f);
            // il part de biais, vers un point tire au sort qui reste sur l'ecran
            r.vx = constrain(between(25, 215) - r.x, -75.0f, 75.0f) * r.speed / (r.y - r.top);
            const int draw = esp_random() % 24;  // une Bertha sur douze, un coeur sur six
            r.shape = draw < 2 ? BERTHA : draw < 6 ? HEART : Shape(esp_random() % 4);
            r.hue = r.shape == WILLOW ? uint8_t(GOLD) : r.shape == HEART ? uint8_t(PINK_HUE) : anyHue();
            if (r.shape == BERTHA) {  // elle monte plus lentement et eclate bien au milieu
                r.speed = 2.0f;
                r.top = between(44, 56);
            }
            mixer.add(WHISTLE, (r.y - r.top) / r.speed * 0.033f, 1);
            return;
        }
    }

    // Trois jets : au centre et de chaque cote ; parfois tout en or, sinon les cotes d'une autre teinte
    void fountain() {
        if (pouring) return;
        pouring = FOUNTAIN_FRAMES;
        const uint8_t side = esp_random() % 3 ? anyHue() : uint8_t(GOLD);
        jetHue[0] = jetHue[2] = side;
        jetHue[1] = side == GOLD ? anyHue() : uint8_t(GOLD);
        mixer.add(FOUNTAIN, FOUNTAIN_FRAMES * 0.033f, 0.8f);
    }

    void burst(const Rocket& r) {
        const int count = (r.shape == BERTHA ? 200 : r.shape == RING ? 36 : r.shape == WILLOW ? 55 : r.shape == HEART ? 56 : 70) / thin;
        const uint8_t second = anyHue();
        const float power = r.shape == BERTHA ? 4.4f : between(1.9f, 2.9f), turn = between(0, TWO_PI);
        for (int i = 0; i < count; i++) {
            Spark& s = sparks[next];
            next = (next + 1) % SPARKS;
            const float angle = turn + (r.shape == RING ? TWO_PI * i / count : between(0, TWO_PI));
            const float force = power * (r.shape == RING ? 1 : sqrtf(unit()));
            s.x = r.x;
            s.y = r.y;
            s.vx = cosf(angle) * force;
            s.vy = sinf(angle) * force * (r.shape == RING ? 0.6f : 1);
            s.full = s.life = r.shape == WILLOW ? between(45, 70) : r.shape == BERTHA ? between(40, 62) : between(24, 42);
            s.hue = r.shape == SPHERE && force < power * 0.55f ? second : r.hue;  // coeur d'une autre couleur
            s.shape = r.shape;
            if (r.shape == HEART) {  // toutes les etincelles sur le contour d'un coeur, pointe en bas
                const float a = TWO_PI * i / count, side = sinf(a);
                s.vx = side * side * side * power;
                s.vy = -(13 * cosf(a) - 5 * cosf(2 * a) - 2 * cosf(3 * a) - cosf(4 * a)) / 16 * power;
                s.full = s.life = between(36, 42);
            } else if (r.shape == BERTHA) {
                s.hue = anyHue();
            }
        }
        Flash& flash = flashes[nextFlash];
        nextFlash = (nextFlash + 1) % FLASHES;
        flash.x = r.x;
        flash.y = r.y;
        flash.hue = r.hue;
        flash.age = 1;
        glow = 6;
        glowHue = r.hue;
        const float near = between(0.7f, 1);
        mixer.add(BOOM, 1.7f, near);
        if (r.shape == GLITTER || r.shape == WILLOW) mixer.add(CRACKLE, 1.3f, 0.55f * near, 0.25f);
        if (r.shape == BERTHA) {  // un second coup et des crepitements
            mixer.add(BOOM, 2.2f, 1.0f, 0.12f);
            mixer.add(CRACKLE, 1.8f, 0.7f, 0.3f);
        }
    }

    void step() {
        for (Rocket& r : rockets) {
            if (!r.on) continue;
            r.y -= r.speed;
            r.x += r.vx + between(-0.3f, 0.3f);
            if (r.y <= r.top) {
                r.on = false;
                burst(r);
            }
        }
        for (Spark& s : sparks) {
            if (!s.life) continue;
            s.life--;
            const float drag = s.shape == WILLOW ? 0.94f : 0.93f;
            s.vx *= drag;
            s.vy = s.vy * drag + (s.shape == WILLOW ? 0.055f : 0.04f);
            s.x += s.vx;
            s.y += s.vy;
        }
        for (Spark& s : jets) {
            if (!s.life) continue;
            s.life--;
            s.vy += 0.14f;
            s.x += s.vx;
            s.y += s.vy;
            if (s.y > WATER) s.life = 0;  // retombee au sol
        }
        if (pouring) {
            pouring--;
            const float strength = min(1.0f, min((FOUNTAIN_FRAMES - pouring) / 10.0f, pouring / 18.0f));
            for (int jet = 0; jet < 3; jet++) {
                for (int i = 0; i < 3 / thin; i++) {
                    Spark& s = jets[nextJet];
                    nextJet = (nextJet + 1) % JETS;
                    s.x = 40 + jet * 80;
                    s.y = WATER - 1;
                    s.vx = between(-0.75f, 0.75f) * unit();
                    s.vy = -between(1.6f, jet == 1 ? 3.9f : 3.3f) * (0.4f + 0.6f * strength);
                    s.full = s.life = between(26, 46);
                    s.hue = unit() < 0.25f ? uint8_t(GOLD) : jetHue[jet];  // des paillettes d'or partout
                }
            }
        }
        for (Flash& f : flashes) {
            if (f.age && ++f.age > 9) f.age = 0;
        }
        if (glow) glow--;
    }

    // Le halo d'un point : une petite croix sombre autour de lui
    static void halo(Picture& g, int x, int y, uint8_t hue) {
        g.box(x - 1, y, 4, 2, HALO + hue);
        g.box(x, y - 1, 2, 4, HALO + hue);
    }

    void draw(Picture& g, uint32_t frame) {
        seed = frame * 2654435761u + 1;
        g.fillScreen(EMPTY_DOT);
        for (int i = 0; i < 26; i++) {  // les etoiles, qui clignotent a tour de role
            if ((frame / 9 + i * 7) % 23) g.dot((i * i * 37 + i * 61 + 11) % 240, (i * i * 13 + i * 29 + 5) % 70, GREY_DOT);
        }
        // Les eclairs, derriere tout le reste : des points de plus en plus espaces
        for (const Flash& f : flashes) {
            if (!f.age) continue;
            const int radius = 8 + f.age * 3, gap = f.age < 4 ? 3 : f.age < 7 ? 4 : 6;
            for (int y = -radius; y <= radius; y += 2) {
                for (int x = -radius + ((y / 2) & 1) * (gap / 2); x <= radius; x += gap) {
                    if (x * x + y * y <= radius * radius) g.dot(f.x + x, f.y + y, HALO + f.hue);
                }
            }
        }
        // La ville : des immeubles sombres, leurs fenetres, et les toits eclaires par le dernier eclat
        static const uint8_t TALL[] = {14, 24, 18, 32, 12, 22, 28, 16, 36, 20, 13, 26, 17, 30, 15};
        for (int i = 0; i < 15; i++) {
            const int x = i * 16, top = WATER - TALL[i];
            g.box(x, top, 15, TALL[i], TOWN_DOT);
            if (glow) g.box(x, top, 15, 1, BRIGHT + glowHue);
            for (int row = 0; row < (TALL[i] - 4) / 6; row++) {
                for (int col = 0; col < 3; col++) {
                    if ((i * 7 + row * 5 + col * 3) % 6 == 0) g.box(x + 2 + col * 4, top + 4 + row * 6, 2, 2, BRIGHT + GOLD);
                }
            }
        }
        g.box(0, WATER, 240, 1, GREY_DOT);
        // D'abord tous les halos, puis les points vifs par-dessus
        for (const Spark& s : sparks) {
            if (s.life && s.life * 4 > s.full) halo(g, s.x, s.y, s.hue);
        }
        for (const Spark& s : jets) {
            if (s.life) halo(g, s.x, s.y, s.hue);
        }
        if (pouring) {  // la bouche de chaque jet
            for (int jet = 0; jet < 3; jet++) {
                g.disc(40 + jet * 80, WATER - 1, 5, HALO + jetHue[jet]);
                g.disc(40 + jet * 80, WATER - 1, 2, WHITE_DOT);
            }
        }
        for (const Rocket& r : rockets) {
            if (!r.on) continue;
            g.disc(int(r.x), int(r.y) + 1, 3, HALO + ORANGE_HUE);
            g.box(int(r.x), int(r.y), 2, 3, WHITE_DOT);
            for (int i = 1; i < 6; i++) {  // la trainee, dans l'axe du vol
                const int back = int(r.vx / r.speed * (3 + i * 2));
                g.dot(int(r.x) - back + int(flicker() * 3) - 1, int(r.y) + 3 + i * 2, BRIGHT + ORANGE_HUE);
            }
        }
        for (const Spark& s : sparks) {
            if (!s.life) continue;
            const float age = 1 - s.life / float(s.full);
            if (age > 0.7f && (s.shape == GLITTER || age > 0.85f) && flicker() < 0.45f) continue;  // scintille en mourant
            const uint8_t ink = age < 0.12f ? uint8_t(WHITE_DOT) : uint8_t(BRIGHT + s.hue);
            const float tail = s.shape == WILLOW ? 4 : 1.8f;
            g.line(int(s.x - s.vx * tail), int(s.y - s.vy * tail), int(s.x), int(s.y), ink);
            if (age < 0.6f) g.box(int(s.x), int(s.y), 2, 2, ink);
            reflect(g, s);
        }
        for (const Spark& s : jets) {
            if (!s.life) continue;
            const uint8_t ink = s.full - s.life < 4 ? uint8_t(WHITE_DOT) : uint8_t(BRIGHT + s.hue);
            if (s.life < 10 && flicker() < 0.4f) continue;
            g.line(int(s.x - s.vx), int(s.y - s.vy), int(s.x), int(s.y), ink);
            if (s.life & 1) reflect(g, s);
        }
    }

    // Le reflet dans l'eau, en traits
    void reflect(Picture& g, const Spark& s) {
        if (!mirror) return;
        const int mirrored = WATER + 2 + int((WATER - s.y) * 0.16f);
        if (mirrored > WATER && mirrored < 135) g.box(int(s.x) - 2 + int(flicker() * 3), mirrored, 3, 1, BRIGHT + s.hue);
    }
};

// Banc de mesure : la meme scene chargee sous chaque reglage, sans attendre entre les images.
// Resultat a l'ecran et dans /zab/fireworks-bench.txt
void bench(Show& show, Picture& g) {
    struct Setting {
        const char* name;
        int thin, shots;
        bool mirror;
    };
    static const Setting SETTINGS[] = {{"Full", 1, 5, true},       {"Half sparks", 2, 5, true}, {"No reflection", 1, 5, false},
                                       {"2 shots max", 1, 2, true}, {"All light", 2, 2, false}};
    constexpr int FRAMES = 120, COUNT = sizeof(SETTINGS) / sizeof(SETTINGS[0]);
    String lines[COUNT + 2];
    lines[0] = "Band : " + String(g.band) + " lines";
    const uint32_t soundBefore = show.mixer.busy, benchStart = millis();
    for (int n = 0; n < COUNT; n++) {
        const Setting& set = SETTINGS[n];
        show.thin = set.thin;
        show.shots = set.shots;
        show.mirror = set.mirror;
        for (Rocket& r : show.rockets) r.on = false;
        for (Spark& s : show.sparks) s.life = 0;
        for (Spark& s : show.jets) s.life = 0;
        show.pouring = 0;
        uint32_t move = 0, paint = 0, all = 0;
        for (int frame = 0; frame < FRAMES; frame++) {
            if (frame % 12 == 0) show.launch();
            if (frame % 90 == 0) show.fountain();
            const uint32_t start = micros();
            show.step();
            const uint32_t stepped = micros();
            move += stepped - start;
            g.compose([&]() {
                const uint32_t from = micros();
                show.draw(g, frame);
                g.setTextColor(WHITE_DOT);
                g.text(String("Bench : ") + set.name, 120, 2);
                paint += micros() - from;
            });
            all += micros() - start;
            delay(1);
        }
        const float each = 1000.0f * FRAMES;
        lines[n + 1] = String(set.name) + " : " + String(all / each, 1) + " ms (d" + String(paint / each, 1) + " p" +
                       String((all - paint - move) / each, 1) + ")";
    }
    show.thin = 1;
    show.shots = Show::ROCKETS;
    show.mirror = true;
    const float load = (show.mixer.busy - soundBefore) / 10.0f / max<uint32_t>(1, millis() - benchStart);
    lines[COUNT + 1] = "Sound : " + String(load, 1) + " % of core 0";
    File file = SD.open("/zab/fireworks-bench.txt", FILE_WRITE);
    for (const String& line : lines) {
        Serial.println(line);
        if (file) file.println(line);
    }
    if (file) file.close();
    auto& lcd = M5Cardputer.Display;
    lcd.fillScreen(BLACK);
    lcd.setFont(&fonts::Font0);
    lcd.setTextColor(WHITE);
    for (int i = 0; i < COUNT + 2; i++) lcd.drawString(lines[i], 2, 8 + i * 14);
    lcd.setFont(&Fonts::small);  // Font0 n'a pas les accents
    lcd.setFont(&Fonts::small);
    for (;;) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (!keys.word.empty() || keys.enter || keys.del) return;
        delay(10);
    }
}

void help() {
    static const char* const LINES[] = {
        "Space / Enter : Launch",
        "J : Ground fountains",
        "A : Automatic On / Off",
        "B : Benchmark",
        "Up / Down : Volume",
        "Left / Right : Brightness",
        "Opt : Screen off / on",
        "Del : Back",
        "Esc : Return to menu",
    };
    Player::drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), 0, false);
}

}  // namespace

void runFireworks() {
    Widgets::openApp();
    Picture g;
    std::unique_ptr<Show> show(new (std::nothrow) Show);
    if (!g.ok || !show || !show->mixer.begin()) return Game::noMemory("Fireworks");
    M5Cardputer.Speaker.setChannelVolume(CHANNEL, 255);
    bool automatic = true, helping = false;
    String note;
    uint32_t noteUntil = millis() + 3500, launchAt = millis() + 400, pourAt = millis() + 5000, drawnAt = 0, frame = 0;
    for (bool quit = false; !quit;) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del) {
            if (!helping) break;
            helping = false;
        }
        if (keys.enter && !helping) show->launch();
        for (char c : keys.word) {
            if (Player::isEscape(c)) {
                quit = true;
                break;
            }
            if (c == CardputerWifi::HELP_KEY) {
                helping = !helping;
                if (helping) help();
                continue;
            }
            if (helping) {
                Player::scrollHelp(c);
                continue;
            }
            if (c == ' ') {
                show->launch();
                continue;
            }
            if (c == 'j' || c == 'J') {
                show->fountain();
                continue;
            }
            if (c == 'b' || c == 'B') {
                bench(*show, g);
                continue;
            }
            if (c == 'a' || c == 'A') {
                automatic = !automatic;
                note = automatic ? N_("Automatic : On") : N_("Automatic : Off");
            } else if (c == ';' || c == '.') {
                Player::volume = constrain(Player::volume + (c == ';' ? 5 : -5), 0, 100);
                Player::applySettings();
                note = String(tr("Volume")) + " : " + String(Player::volume) + " %";
            } else if (c == ',' || c == '/') {
                Player::stepBrightness(c == '/');
                note = String(tr("Brightness")) + " : " + String(Player::brightness) + " %";
            } else {
                continue;
            }
            noteUntil = millis() + 1500;
        }
        const uint32_t now = millis();
        if (automatic && int32_t(now - launchAt) >= 0) {
            show->launch();
            if (esp_random() % 5 == 0) show->launch();  // parfois deux d'un coup
            launchAt = now + 800 + esp_random() % 1800;
        }
        if (automatic && int32_t(now - pourAt) >= 0) {
            show->fountain();
            pourAt = now + 9000 + esp_random() % 7000;
        }
        if (now - drawnAt >= 33) {
            drawnAt = now;
            show->step();
            if (!helping) {
                const bool noting = now < noteUntil;
                g.compose([&]() {
                    show->draw(g, frame);
                    if (noting) {
                        g.setTextColor(WHITE_DOT);
                        g.text(note, 120, 2);
                    }
                });
                frame++;
            }
        }
        delay(2);
    }
    show->mixer.end();
}
