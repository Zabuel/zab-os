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
constexpr int BASE_Y = 106, MAX_H = 40;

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
const char* const STYLES[] = {"Bars", "Wave", "Colors"};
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

void monitor(void*, const int16_t* stereo, size_t frames) {
    if (!stereo || frames < SAMPLES) return;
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
    lcd.fillRect(x, BASE_Y - MAX_H - 3, 8, MAX_H - height, BLACK);
    lcd.fillRect(x, BASE_Y - height - 3, 8, 2, WHITE);
    lcd.fillRect(x, BASE_Y - height - 1, 8, 1, BLACK);
    lcd.fillRect(x, BASE_Y - height, 8, height, multicolor() ? rainbow(i / float(BARS - 1)) : color());
}

// Energie de 20 frequences entre 80 Hz et 12 kHz (algorithme de Goertzel)
void computeLevels() {
    if (!fresh) {
        for (float& l : level) l = max(l - 2.0f, 0.0f);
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
        level[i] = max(h, level[i] - 3);
    }
    fresh = false;
}

// La forme du son, ajustee a la hauteur disponible
void drawWave() {
    if (!fresh) return;
    constexpr int CENTER = 86, HALF = 22;
    int16_t next[240];
    int peak = 0;
    for (int i = 0; i < SAMPLES; i++) peak = max(peak, abs(int(scope[i])));
    // Le gain suit le volume du morceau, sans amplifier le silence
    wavePeak = max(float(peak), wavePeak * 0.95f);
    const float gain = HALF / max(wavePeak, 2000.0f);
    for (int x = 0; x < 240; x++) next[x] = CENTER - int(scope[x] * gain);
    fresh = false;

    CardputerWifi::buffered(0, 62, 240, 48, [&]() {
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
        lcd.fillRect(10 + i * 11, 63, 10, 46, tint);
    }
}

}  // namespace

void stepStyle() {
    styleIndex = (styleIndex + 1) % STYLE_COUNT;
    saveLook();
    clearMiddle();
}

void feedScope(const int16_t* mono, int count, uint32_t rate) {
    if (count < SAMPLES || fresh) return;
    memcpy(scope, mono, sizeof(scope));
    scopeRate = rate;
    fresh = true;
}

bool multicolor() { return colorIndex == COLOR_COUNT - 1; }

uint16_t sectionColor(int which) {
    static const uint8_t INKS[][3] = {{255, 60, 180}, {0, 230, 255}, {80, 255, 60},  {255, 230, 0},
                                      {255, 110, 30}, {180, 90, 255}, {60, 140, 255}};
    const uint8_t* c = INKS[which % 7];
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

int micGainDb() {
    micGain = constrain(Config::getInt("micgain", micGain), 0, 30) / 6 * 6;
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
    M5Cardputer.Display.fillRect(0, 62, 240, 48, BLACK);
    for (int i = 0; i < BARS; i++) {
        shownHeight[i] = -1;
        shownBlock[i] = -1;
    }
    waveShown = false;
}

void updateVisualizer() {
    if (styleIndex == 1) {
        drawWave();
    } else if (styleIndex == 2) {
        drawColors();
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
