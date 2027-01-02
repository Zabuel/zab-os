#include "player.h"
#include "fonts_latin.h"
#include "i18n.h"

#include <M5Cardputer.h>
#include <CardputerWifiUI.h>
#include <atomic>
#include <math.h>

#include "config.h"

namespace Player {

AudioOutputM5Speaker out(&M5.Speaker, 0);
int volume = 40;
int brightness = 70;

namespace {

constexpr int BARS = 20;
constexpr int SAMPLES = 256;
constexpr int MAX_H = 40;
// Le bas de la zone du visualiseur : plus bas la ou rien ne s'affiche dessous
int floorY = 110;

// Derniers echantillons joues, pour le visualiseur
int16_t scope[SAMPLES];
std::atomic<bool> fresh{false};
uint32_t scopeRate = 0;  // frequence des echantillons du micro, 0 : ceux de "out"
float level[BARS];

struct Color {
    const char* name;
    uint8_t r, g, b;
};
// Teintes vives, facon afficheur a LED
const Color COLORS[] = {
    {"Green", 57, 255, 20},  {"Light blue", 0, 230, 255}, {"Blue", 30, 110, 255},
    {"Red", 255, 30, 30},    {"Pink", 255, 40, 170},      {"Purple", 170, 60, 255},
    {"Orange", 255, 140, 0}, {"Yellow", 255, 240, 0},  {"White", 255, 255, 255},
    {"Multicolor", 255, 140, 0},
};
constexpr int COLOR_COUNT = sizeof(COLORS) / sizeof(COLORS[0]);
const char* const STYLES[] = {"Bars", "Wave", "Colors", "Spectrum"};
constexpr int STYLE_COUNT = sizeof(STYLES) / sizeof(STYLES[0]);
int colorIndex = 6;  // orange
int styleIndex = 0;
int section = 0;

// Une couleur de l'arc-en-ciel, de 0 (rouge) a 1 (violet)
uint16_t rainbow(float position) {
    const float hue = position * 280.0f / 60.0f;
    const int sector = int(hue) % 6;
    const float rise = hue - int(hue), fall = 1 - rise;
    const float r[] = {1, fall, 0, 0, rise, 1};
    const float g[] = {rise, 1, 1, fall, 0, 0};
    const float b[] = {0, 0, rise, 1, 1, fall};
    return M5Cardputer.Display.color565(255 * r[sector], 255 * g[sector], 255 * b[sector]);
}

// Ce qui est affiche, pour ne redessiner que les changements
int shownHeight[BARS];
int32_t shownBlock[BARS];
int16_t shownWave[240];
bool waveShown = false;
float wavePeak = 0;

void saveLook() {
    CardputerWifi::setAccentColor(color());
    Config::set("color", colorIndex);
    Config::set("visual", styleIndex);
}

// Le spectre : sa propre memoire des derniers echantillons, alimentee meme quand
// l'ecran n'a pas encore lu les precedents. Les sources a 44 kHz sont moyennees
// deux par deux, pour mieux separer les graves.
constexpr int FFT_N = 512, BANDS = 60, SPECTRUM_TOP = 63;
int spectrumHeight() { return floorY - 1 - SPECTRUM_TOP; }
int16_t history[FFT_N];
uint32_t historyRate = 16000;
std::atomic<uint32_t> heard{0};  // blocs recus
float band[BANDS], goal[BANDS], crest[BANDS];
int barShown[BANDS], crestShown[BANDS];

template <class Sample>
void remember(int count, uint32_t rate, const Sample& sample) {
    const int step = rate > 24000 ? 2 : 1;
    const int fresh_ = min(count / step, FFT_N);
    if (fresh_ <= 0) return;
    memmove(history, history + fresh_, (FFT_N - fresh_) * sizeof(int16_t));
    const int from = count - fresh_ * step;
    for (int i = 0; i < fresh_; i++) {
        const int at = from + i * step;
        history[FFT_N - fresh_ + i] = step == 2 ? (sample(at) + sample(at + 1)) / 2 : sample(at);
    }
    historyRate = rate / step;
    heard++;
}

void monitor(void*, const int16_t* stereo, size_t frames) {
    if (!stereo) return;
    remember(frames, out.getRate() ? out.getRate() : 44100,
             [&](int i) { return (stereo[2 * i] + stereo[2 * i + 1]) / 2; });
    if (frames < SAMPLES) return;
    if (fresh) return;  // l'interface n'a pas fini de lire les precedents
    for (int i = 0; i < SAMPLES; i++) {
        scope[i] = (stereo[2 * i] + stereo[2 * i + 1]) / 2;
    }
    scopeRate = 0;
    fresh = true;
}

void drawBar(int i, int height) {
    if (height == shownHeight[i]) return;
    shownHeight[i] = height;
    auto& lcd = M5Cardputer.Display;
    const int x = 11 + i * 11;
    const int base = floorY - 4, most = floorY - 70;
    height = height * most / MAX_H;
    lcd.fillRect(x, base - most - 3, 8, most - height, BLACK);
    lcd.fillRect(x, base - height - 3, 8, 2, WHITE);
    lcd.fillRect(x, base - height - 1, 8, 1, BLACK);
    lcd.fillRect(x, base - height, 8, height, multicolor() ? rainbow(i / float(BARS - 1)) : color());
}

// Energie de 20 frequences entre 80 Hz et 12 kHz (algorithme de Goertzel)
void computeLevels() {
    // La descente suit le temps, quel que soit le nombre d'images par seconde
    static uint32_t before = 0;
    const uint32_t now = millis();
    const float frames = min<uint32_t>(now - before, 200) / 40.0f;
    before = now;
    if (!fresh) {
        for (float& l : level) l = max(l - 2.0f * frames, 0.0f);
        return;
    }
    const float rate = scopeRate ? scopeRate : out.getRate() ? out.getRate() : 44100;
    for (int i = 0; i < BARS; i++) {
        const float frequency = 80.0f * powf(150.0f, i / float(BARS - 1));
        const float k = 2.0f * cosf(2.0f * PI * frequency / rate);
        float s1 = 0, s2 = 0;
        for (int n = 0; n < SAMPLES; n++) {
            const float s0 = scope[n] + k * s1 - s2;
            s2 = s1;
            s1 = s0;
        }
        const float power = s1 * s1 + s2 * s2 - k * s1 * s2;
        const float amplitude = sqrtf(max(power, 0.0f)) / (SAMPLES / 2);
        // Echelle logarithmique, les aigus etant naturellement plus faibles
        float h = (log10f(amplitude + 1) - 1.5f) * 18 + i * 0.5f;
        h = constrain(h, 0.0f, float(MAX_H));
        level[i] = max(h, level[i] - 3 * frames);
    }
    fresh = false;
}

// La forme du son, ajustee a la hauteur disponible
void drawWave() {
    if (!fresh) return;
    const int CENTER = (62 + floorY) / 2, HALF = (floorY - 62) / 2 - 2;
    int16_t next[240];
    int peak = 0;
    for (int i = 0; i < SAMPLES; i++) peak = max(peak, abs(int(scope[i])));
    // Le gain suit le volume du morceau, sans amplifier le silence
    wavePeak = max(float(peak), wavePeak * 0.95f);
    const float gain = HALF / max(wavePeak, 2000.0f);
    for (int x = 0; x < 240; x++) next[x] = CENTER - int(scope[x] * gain);
    fresh = false;

    CardputerWifi::buffered(0, 62, 240, floorY - 62, [&]() {
        auto& lcd = CardputerWifi::gfx();
        const int o = CardputerWifi::dy();
        // En dessin direct, l'ancienne courbe est effacee colonne par colonne
        const bool erase = waveShown && o == 0;
        lcd.startWrite();
        const uint16_t tint = color();
        for (int x = 1; x < 240; x++) {
            if (erase) lcd.drawLine(x - 1, shownWave[x - 1], x, shownWave[x], BLACK);
            lcd.drawLine(x - 1, next[x - 1] + o, x, next[x] + o, multicolor() ? rainbow(x / 239.0f) : tint);
        }
        lcd.endWrite();
    });
    memcpy(shownWave, next, sizeof(next));
    waveShown = true;
}

// Une colonne par frequence : la teinte va du rouge (graves) au violet
// (aigus), l'eclat suit la force et s'eteint en fondu
void drawColors() {
    computeLevels();
    auto& lcd = M5Cardputer.Display;
    for (int i = 0; i < BARS; i++) {
        const float hue = i * 280.0f / (BARS - 1) / 60.0f;
        const int sector = int(hue) % 6;
        const float rise = hue - int(hue), fall = 1 - rise;
        const float r[] = {1, fall, 0, 0, rise, 1};
        const float g[] = {rise, 1, 1, fall, 0, 0};
        const float b[] = {0, 0, rise, 1, 1, fall};
        const float power = level[i] / MAX_H;
        const float shine = 255 * power * power;
        const uint16_t tint = lcd.color565(r[sector] * shine, g[sector] * shine, b[sector] * shine);
        if (int32_t(tint) == shownBlock[i]) continue;
        shownBlock[i] = tint;
        lcd.fillRect(10 + i * 11, 63, 10, floorY - 64, tint);
    }
}

// Transformee de Fourier rapide, en place ; les sinus sont calcules une fois
float window[FFT_N], cosine[FFT_N / 2], sine[FFT_N / 2];

void prepare() {
    static bool ready = false;
    if (ready) return;
    ready = true;
    const float turn = 2.0f * float(PI);
    for (int n = 0; n < FFT_N; n++) window[n] = 0.5f - 0.5f * cosf(turn * n / (FFT_N - 1));
    for (int k = 0; k < FFT_N / 2; k++) {
        cosine[k] = cosf(-turn * k / FFT_N);
        sine[k] = sinf(-turn * k / FFT_N);
    }
}

void fft(float* re, float* im) {
    for (int i = 1, j = 0; i < FFT_N; i++) {
        int bit = FFT_N >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) {
            std::swap(re[i], re[j]);
            std::swap(im[i], im[j]);
        }
    }
    for (int length = 2; length <= FFT_N; length <<= 1) {
        const int step = FFT_N / length;
        for (int start = 0; start < FFT_N; start += length) {
            for (int k = 0; k < length / 2; k++) {
                const int a = start + k, b = a + length / 2;
                const float wr = cosine[k * step], wi = sine[k * step];
                const float tr_ = re[b] * wr - im[b] * wi, ti = re[b] * wi + im[b] * wr;
                re[b] = re[a] - tr_;
                im[b] = im[a] - ti;
                re[a] += tr_;
                im[a] += ti;
            }
        }
    }
}

// La hauteur que vise chacune des 60 bandes, de 60 Hz au plus aigu audible.
// L'echelle montre les 30 dB sous le plus fort son recent : le moindre ecart se voit
void analyse(float seconds) {
    static float re[FFT_N], im[FFT_N];
    static float from[BANDS], to[BANDS];  // les limites des bandes, en cases
    static uint32_t ratedFor = 0;
    static float reference = 60;
    prepare();
    if (ratedFor != historyRate) {
        ratedFor = historyRate;
        const float width = float(historyRate) / FFT_N;
        const float top = min(12000.0f, historyRate * 0.47f);
        for (int i = 0; i < BANDS; i++) {
            from[i] = 60.0f * powf(top / 60.0f, i / float(BANDS)) / width;
            to[i] = 60.0f * powf(top / 60.0f, (i + 1) / float(BANDS)) / width;
        }
    }
    for (int n = 0; n < FFT_N; n++) {
        re[n] = history[n] * window[n];
        im[n] = 0;
    }
    fft(re, im);
    float level[BANDS], loudest = 0;
    for (int i = 0; i < BANDS; i++) {
        auto power = [&](int bin) {
            bin = constrain(bin, 1, FFT_N / 2 - 1);
            return re[bin] * re[bin] + im[bin] * im[bin];
        };
        // Bande plus etroite qu'une case (les graves) : entre les deux cases voisines
        const float centre = (from[i] + to[i]) / 2;
        const int bin = int(centre);
        float peak = power(bin) + (power(bin + 1) - power(bin)) * (centre - bin);
        for (int k = int(ceilf(from[i])); k <= int(to[i]); k++) peak = max(peak, power(k));
        level[i] = 10.0f * log10f(peak * (16.0f / (FFT_N * FFT_N)) + 1.0f);  // en dB
        loudest = max(loudest, level[i]);
    }
    // Le plafond monte aussitot et redescend doucement ; le silence reste plat
    reference = max(max(loudest, reference - 8.0f * seconds), 60.0f);
    for (int i = 0; i < BANDS; i++) {
        goal[i] = constrain((level[i] - reference + 30) * (spectrumHeight() / 30.0f) + i * 0.08f, 0.0f, float(spectrumHeight()));
        if (level[i] < 34) goal[i] = 0;
    }
}

// Soixante barres fines avec leur crete ; seul ce qui change est redessine
void drawSpectrum() {
    static uint32_t seen = 0, before = 0, last = 0;
    const uint32_t now = millis();
    const float frames = min<uint32_t>(now - before, 100) / 16.0f;
    before = now;
    if (heard != seen) {
        seen = heard;
        analyse(min<uint32_t>(now - last, 200) / 1000.0f);
        last = now;
    } else if (now - last > 250) {
        for (float& g : goal) g = 0;
    }
    auto& lcd = M5Cardputer.Display;
    const bool many = multicolor();
    // La descente dure autant quelle que soit la hauteur de la zone
    const float fall = spectrumHeight() / 29.0f * frames, drop = spectrumHeight() / 100.0f * frames;
    lcd.startWrite();
    for (int i = 0; i < BANDS; i++) {
        // Monte d'un coup ou presque, retombe doucement
        band[i] = goal[i] > band[i] ? band[i] + (goal[i] - band[i]) * min(1.0f, 0.75f * frames)
                                    : max(goal[i], band[i] - fall);
        crest[i] = max(band[i], crest[i] - drop);
        const int height = int(band[i]), mark = int(crest[i]);
        if (height == barShown[i] && mark == crestShown[i]) continue;
        const int x = i * 4, base = SPECTRUM_TOP + spectrumHeight();
        const uint16_t tint = many ? rainbow(i / float(BANDS - 1)) : color();
        const int old = max(barShown[i], 0);
        if (crestShown[i] > 0) lcd.drawFastHLine(x, base - crestShown[i], 3, crestShown[i] > height ? BLACK : tint);
        if (height > old) lcd.fillRect(x, base - height, 3, height - old, tint);
        if (height < old) lcd.fillRect(x, base - old, 3, old - height, BLACK);
        if (mark > height) lcd.drawFastHLine(x, base - mark, 3, WHITE);
        barShown[i] = height;
        crestShown[i] = mark;
    }
    lcd.endWrite();
}

}  // namespace

void setVisualizerBottom(int y) { floorY = y; }

void stepStyle() {
    styleIndex = (styleIndex + 1) % STYLE_COUNT;
    saveLook();
    clearMiddle();
}

void feedScope(const int16_t* mono, int count, uint32_t rate) {
    remember(count, rate, [&](int i) { return mono[i]; });
    if (count < SAMPLES || fresh) return;
    memcpy(scope, mono, sizeof(scope));
    scopeRate = rate;
    fresh = true;
}

bool multicolor() { return colorIndex == COLOR_COUNT - 1; }

uint16_t sectionColor(int which) {
    static const uint8_t INKS[][3] = {{255, 60, 180}, {0, 230, 255}, {80, 255, 60},  {255, 230, 0},
                                      {255, 110, 30}, {255, 70, 70}, {180, 90, 255}, {60, 140, 255}};
    const uint8_t* c = INKS[which % 8];  // la 6e : Modules
    return M5Cardputer.Display.color565(c[0], c[1], c[2]);
}

void setSection(int which) {
    section = which;
    CardputerWifi::setAccentColor(color());
}

uint16_t color() {
    if (multicolor()) return sectionColor(section);
    const Color& c = COLORS[colorIndex];
    return M5Cardputer.Display.color565(c.r, c.g, c.b);
}

void loadColor() {
    colorIndex = abs(Config::getInt("color", colorIndex)) % COLOR_COUNT;
    CardputerWifi::setAccentColor(color());
}

void loadBrightness() {
    brightness = constrain(Config::getInt("brightness", brightness), 10, 100);
}

void stepColor() {
    colorIndex = (colorIndex + 1) % COLOR_COUNT;
    saveLook();
}

void stepBrightness(bool more) {
    brightness = constrain(brightness + (more ? 10 : -10), 10, 100);
    M5Cardputer.Display.setBrightness(brightness * 255 / 100);
    Config::set("brightness", brightness);
}

namespace {
int micGain = 18;  // dB
}

// Lu une seule fois sur la carte : le sonometre le demande a chaque mesure
int micGainDb() {
    static bool loaded = false;
    if (!loaded) {
        loaded = true;
        micGain = constrain(Config::getInt("micgain", micGain), 0, 30) / 6 * 6;
    }
    return micGain;
}

void applyMicGain() {
    // La bibliotheque laisse le preampli de l'ES8311 a 0 dB : registre 0x14,
    // entree differentielle (0x10) et gain par pas de 3 dB
    M5.In_I2C.writeRegister8(0x18, 0x14, 0x10 | (micGainDb() / 3), 400000);
}

void stepMicGain(bool more) {
    micGain = constrain(micGainDb() + (more ? 6 : -6), 0, 30);
    Config::set("micgain", micGain);
    applyMicGain();
}

void setupAudio() {
    static bool ready = false;
    if (ready) return;
    loadColor();
    styleIndex = abs(Config::getInt("visual", styleIndex)) % STYLE_COUNT;
    out.setup();  // une seule fois, avant la premiere lecture
    out.setMonitor(monitor, nullptr);
    // Le haut-parleur sur l'autre coeur que le decodage, comme l'exemple M5
    auto speaker = M5Cardputer.Speaker.config();
    speaker.task_pinned_core = APP_CPU_NUM;
    M5Cardputer.Speaker.end();
    M5Cardputer.Speaker.config(speaker);
    M5Cardputer.Speaker.begin();
    ready = true;
}

void applySettings() {
    M5Cardputer.Speaker.setVolume(volume * 255 / 100);
    M5Cardputer.Display.setBrightness(brightness * 255 / 100);
}

void clearMiddle() {
    M5Cardputer.Display.fillRect(0, 62, 240, floorY - 62, BLACK);
    for (int i = 0; i < BARS; i++) {
        shownHeight[i] = -1;
        shownBlock[i] = -1;
    }
    for (int i = 0; i < BANDS; i++) barShown[i] = crestShown[i] = -1;
    waveShown = false;
}

void updateVisualizer() {
    if (styleIndex == 1) {
        drawWave();
    } else if (styleIndex == 2) {
        drawColors();
    } else if (styleIndex == 3) {
        drawSpectrum();
    } else {
        computeLevels();
        for (int i = 0; i < BARS; i++) drawBar(i, int(level[i]));
    }
}

void drawMessage(const String& text, uint16_t color) {
    auto& lcd = M5Cardputer.Display;
    lcd.setTextColor(color, BLACK);
    lcd.drawCentreString("  " + String(tr(text.c_str())) + "  ", 120, 76);
    lcd.setTextColor(color);
}

void drawTitle(const String& name) {
    auto& lcd = M5Cardputer.Display;
    lcd.fillRect(0, 24, 240, 36, BLACK);
    lcd.setTextColor(DARKGREY);
    lcd.drawString("<", 6, 34);
    lcd.drawRightString(">", 234, 34);
    lcd.setTextColor(WHITE);
    lcd.setFont(&Fonts::bold12);
    // Nom trop long : police normale, puis coupe
    String shown = name;
    if (lcd.textWidth(shown) > 200) {
        lcd.setFont(&Fonts::small);
        if (lcd.textWidth(shown) > 200) {
            while (shown.length() && lcd.textWidth(shown + "..") > 200) {
                dropLast(shown);
            }
            shown += "..";
        }
    }
    lcd.drawCentreString(shown, 120, 30);
    lcd.setFont(&Fonts::small);
}

void drawVolume() {
    auto& lcd = M5Cardputer.Display;
    lcd.fillRect(0, 116, 128, 19, BLACK);  // la suite est aux applis
    lcd.setTextColor(DARKGREY);
    lcd.drawString(tr("VOL"), 8, 119);
    lcd.fillRect(38, 124, 80, 5, DIM);
    lcd.fillRect(38, 124, volume * 80 / 100, 5, color());
}

void drawBrightness() {
    auto& lcd = M5Cardputer.Display;
    lcd.fillRect(30, 66, 180, 42, BLACK);
    lcd.drawRect(30, 66, 180, 42, DARKGREY);
    lcd.setTextColor(WHITE);
    lcd.drawString(tr("Brightness"), 40, 70);
    lcd.setTextColor(CYAN_UI);
    lcd.drawRightString(String(brightness) + "%", 200, 70);
    lcd.fillRect(40, 91, 160, 7, DIM);
    lcd.fillRect(40, 91, brightness * 160 / 100, 7, CYAN_UI);
}

namespace {
// La barre de volume posee par-dessus l'appli : l'image cachee est gardee pour la remettre
constexpr int BOX_X = 56, BOX_Y = 114, BOX_W = 128, BOX_H = 19;
bool fnVolumeAllowed = false;
std::unique_ptr<lgfx::swap565_t[]> under;  // ce que la barre cache
uint32_t boxSum = 0, boxUntil = 0;         // boxUntil a 0 : pas de barre

// Somme des points de la barre : si elle a change, l'appli a redessine et il n'y a rien a remettre
uint32_t boxChecksum() {
    lgfx::swap565_t line[BOX_W];
    uint32_t sum = 0;
    for (int y = 0; y < BOX_H; y++) {
        M5Cardputer.Display.readRect(BOX_X, BOX_Y + y, BOX_W, 1, line);
        const uint16_t* points = reinterpret_cast<const uint16_t*>(line);
        for (int x = 0; x < BOX_W; x++) sum = sum * 31 + points[x];
    }
    return sum;
}

void showVolumeBox() {
    auto& lcd = M5Cardputer.Display;
    // Une barre encore intacte : ce qu'elle cache est deja garde
    if (!boxUntil || boxChecksum() != boxSum) {
        under.reset(new (std::nothrow) lgfx::swap565_t[BOX_W * BOX_H]);
        if (under) lcd.readRect(BOX_X, BOX_Y, BOX_W, BOX_H, under.get());
    }
    const auto* font = lcd.getFont();
    const uint32_t ink = lcd.getTextStyle().fore_rgb888, paper = lcd.getTextStyle().back_rgb888;
    const auto datum = lcd.getTextDatum();
    lcd.fillRect(BOX_X, BOX_Y, BOX_W, BOX_H, BLACK);
    lcd.drawRect(BOX_X, BOX_Y, BOX_W, BOX_H, DIM);
    lcd.setFont(&Fonts::small);
    lcd.setTextDatum(textdatum_t::top_left);
    lcd.setTextColor(WHITE);
    lcd.drawString(tr("VOL"), BOX_X + 6, BOX_Y + 3);
    lcd.fillRect(BOX_X + 42, BOX_Y + 7, 80, 5, DIM);
    lcd.fillRect(BOX_X + 42, BOX_Y + 7, volume * 80 / 100, 5, color());
    lcd.setFont(font);
    lcd.setTextColor(ink, paper);
    lcd.setTextDatum(datum);
    boxSum = boxChecksum();
    boxUntil = millis() + 1200;
    if (!boxUntil) boxUntil = 1;
}
}  // namespace

bool setFnVolume(bool on) {
    const bool before = fnVolumeAllowed;
    fnVolumeAllowed = on;
    if (!on) {  // on quitte l'appli : l'ecran va changer
        under.reset();
        boxUntil = 0;
    }
    return before;
}

bool fnVolumeOn() { return fnVolumeAllowed; }

bool volumeKey(char code) {
    if (!fnVolumeAllowed) return false;
    const bool more = code == ';' || code == '=' || code == '+';
    if (!more && code != '.' && code != '-' && code != '_') return false;
    // A partir du volume reellement en cours : tous les jeux ne reglent pas celui du lecteur
    const int now = (M5Cardputer.Speaker.getVolume() * 100 + 127) / 255;
    volume = constrain(now + (more ? 5 : -5), 0, 100);
    M5Cardputer.Speaker.setVolume(volume * 255 / 100);
    showVolumeBox();
    return true;
}

void tickVolume() {
    if (!boxUntil || int32_t(millis() - boxUntil) < 0) return;
    if (under && boxChecksum() == boxSum) M5Cardputer.Display.pushImage(BOX_X, BOX_Y, BOX_W, BOX_H, under.get());
    under.reset();
    boxUntil = 0;
}

uint32_t handleCommonKey(char c) {
    uint32_t overlay = 1;
    if (c == ';' || c == '.') {
        volume = constrain(volume + (c == ';' ? 5 : -5), 0, 100);
        drawVolume();
    } else if (c == '=' || c == '+' || c == '-' || c == '_') {
        const bool more = c == '=' || c == '+';
        stepBrightness(more);
        drawBrightness();
        overlay = 1000;
    } else if (c == 'c' || c == 'C' || c == 'v' || c == 'V') {
        const bool tint = c == 'c' || c == 'C';
        if (tint) colorIndex = (colorIndex + 1) % COLOR_COUNT;
        else styleIndex = (styleIndex + 1) % STYLE_COUNT;
        saveLook();
        if (tint) drawVolume();  // la barre de volume suit la couleur
        // Visualiseur efface puis redessine aussitot ; l'echeance tres courte fait
        // reafficher un message ("Paused"...) s'il y en avait un
        clearMiddle();
        overlay = 2;
    } else {
        return 0;
    }
    applySettings();
    return overlay;
}

namespace {
struct {
    const char* const* lines;
    int count, first;
    bool optHint;
} shownHelp;
}  // namespace

void scrollHelp(char c) {
    if (c != ';' && c != '.') return;
    shownHelp.first = drawHelp(shownHelp.lines, shownHelp.count, shownHelp.first + (c == ';' ? -1 : 1),
                               shownHelp.optHint);
}

int drawHelp(const char* const* lines, int count, int first, bool optHint, const char* title) {
    constexpr int VISIBLE = 7;
    first = max(0, min(first, count - VISIBLE));
    shownHelp = {lines, count, first, optHint};
    CardputerWifi::buffered(0, 0, 240, 135, [&]() {
    auto& lcd = CardputerWifi::gfx();
    lcd.fillScreen(BLACK);
    lcd.setTextColor(AMBER);
    lcd.drawString(tr(title), 8, 2);
    lcd.setTextColor(DARKGREY);
    if (optHint) lcd.drawString(tr("Opt : Screen off"), max(48, 16 + int(lcd.textWidth(tr(title)))), 2);
    if (count > VISIBLE) {  // barre de defilement
        constexpr int TOP = 23, HEIGHT = VISIBLE * 16;
        lcd.drawFastVLine(236, TOP, HEIGHT, DIM);
        lcd.fillRect(234, TOP + HEIGHT * first / count, 5, HEIGHT * VISIBLE / count, AMBER);
    }
    lcd.drawFastHLine(0, 20, 240, DIM);
    lcd.setTextColor(WHITE);
    for (int i = 0; i < VISIBLE && first + i < count; i++) {
        lcd.drawString(tr(lines[first + i]), 8, 23 + i * 16);
    }
    });
    return first;
}

String plainText(const String& text) {
    // Les polices ont les lettres accentuees : restent les signes typographiques qu'elles n'ont pas
    static const char* const FROM[] = {"’", "‘", "“", "”", "–", "—", "…", "œ", "Œ"};
    static const char* const TO[] = {"'", "'", "\"", "\"", "-", "-", "...", "oe", "OE"};
    String out = text;
    for (size_t i = 0; i < sizeof(FROM) / sizeof(FROM[0]); i++) {
        out.replace(FROM[i], TO[i]);
    }
    return out;
}

}  // namespace Player
