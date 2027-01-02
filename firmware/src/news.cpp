// Actualites : des flux RSS ou Atom. Le Cardputer les telecharge lui-meme et les garde sur la carte
// (/zab/news), pour les relire sans reseau. Seule la lecture a voix haute demande le serveur du PC.
#include <M5Cardputer.h>
#include <CardputerWifi.h>
#include <CardputerWifiUI.h>
#include <HTTPClient.h>
#include <SD.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <algorithm>
#include <vector>

#include "apps.h"
#include "config.h"
#include "dates.h"
#include "fonts_latin.h"
#include "i18n.h"
#include "newsvoice.h"
#include "player.h"
#include "rss.h"
#include "storage.h"
#include "widgets.h"

namespace {

using namespace Player;

const char* const FEEDS_PATH = ZAB_NEWS "/feeds.txt";
const char* const DOWNLOAD_PATH = ZAB_NEWS "/_download.xml";
const char* const PARSED_PATH = ZAB_NEWS "/_parsed.txt";
constexpr size_t MAX_DOWNLOAD = 700 * 1024;  // au-dela, la fin du flux (les plus anciens) est ignoree
constexpr int MAX_ITEMS = 50, MAX_FEEDS = 30, ROWS = 6, ROW = 18, LINES_SHOWN = 7;
constexpr size_t MAX_URL = 200, MAX_NAME = 24;
constexpr uint16_t SOFT = DARKGREY, LINE = 0x3186;

struct Feed {
    String id, name, url;
};

// En memoire, seulement de quoi faire la liste : le texte reste sur la carte
struct Entry {
    uint32_t offset;  // sa ligne dans le cache
    int64_t date;
    String title;
};

enum class Next { Back, Menu };

String cachePath(const Feed& feed) { return String(ZAB_NEWS) + "/" + feed.id + ".txt"; }

// ---------------------------------------------------------------- flux enregistres

// Une ligne par flux : identifiant, nom, adresse, separes par des tabulations
std::vector<Feed> loadFeeds() {
    std::vector<Feed> feeds;
    File file = SD.open(FEEDS_PATH, FILE_READ);
    while (file && file.available() && int(feeds.size()) < MAX_FEEDS) {
        String line = file.readStringUntil('\n');
        line.trim();
        const int first = line.indexOf('\t'), second = line.indexOf('\t', first + 1);
        if (first <= 0 || second < 0) continue;
        feeds.push_back({line.substring(0, first), line.substring(first + 1, second), line.substring(second + 1)});
    }
    if (file) file.close();
    return feeds;
}

// Ecrit a cote puis renomme : une coupure ne perd pas la liste
bool saveFeeds(const std::vector<Feed>& feeds) {
    const String wanted = String(FEEDS_PATH) + ".new";
    File file = SD.open(wanted, FILE_WRITE);
    if (!file) return false;
    bool ok = true;
    for (const Feed& feed : feeds) {
        const String line = feed.id + "\t" + feed.name + "\t" + feed.url + "\n";
        ok = ok && file.print(line) == line.length();
    }
    file.close();
    if (!ok) return false;
    SD.remove(FEEDS_PATH);
    return SD.rename(wanted, FEEDS_PATH);
}

// ---------------------------------------------------------------- dessin

void header(const String& title, const String& right) {
    auto& lcd = CardputerWifi::gfx();
    const int x = CardputerWifi::dx(), y = CardputerWifi::dy();
    lcd.setTextColor(color());
    lcd.drawString(title, 8 + x, 2 + y);
    lcd.setTextColor(SOFT);
    lcd.drawRightString(right, 184 + x, 2 + y);
    drawWifiIcon();
    lcd.drawFastHLine(x, 20 + y, 240, LINE);
}

// Texte raccourci avec « ... » s'il depasse, sans couper un caractere UTF-8
String fit(String text, int width) {
    auto& lcd = M5Cardputer.Display;
    if (lcd.textWidth(text) <= width) return text;
    while (text.length() && lcd.textWidth(text + "...") > width) {
        int end = text.length() - 1;
        while (end > 0 && (text[end] & 0xC0) == 0x80) end--;
        text.remove(end);
    }
    text.trim();
    return text + "...";
}

// Decoupe en lignes aux espaces ; un mot trop long (ou le japonais) est coupe entre deux caracteres
void wrap(const String& text, int width, std::vector<String>& lines) {
    auto& lcd = M5Cardputer.Display;
    String line;
    int start = 0;
    const int size = text.length();
    while (start < size) {
        int end = start;
        while (end < size && text[end] != ' ' && text[end] != '\n') end++;
        String word = text.substring(start, end);
        const String test = line.length() ? line + " " + word : word;
        if (lcd.textWidth(test) <= width) {
            line = test;
        } else {
            if (line.length()) lines.push_back(line);
            while (lcd.textWidth(word) > width) {
                int cut = 0;
                while (cut < int(word.length())) {
                    int next = cut + 1;
                    while (next < int(word.length()) && (word[next] & 0xC0) == 0x80) next++;
                    if (lcd.textWidth(word.substring(0, next)) > width) break;
                    cut = next;
                }
                if (!cut) break;
                lines.push_back(word.substring(0, cut));
                word = word.substring(cut);
            }
            line = word;
        }
        if (end < size && text[end] == '\n') {
            lines.push_back(line);
            line = "";
        }
        start = end + 1;
    }
    if (line.length()) lines.push_back(line);
}

void scrollbar(int first, int shown, int count) {
    if (count <= shown) return;
    auto& lcd = CardputerWifi::gfx();
    const int x = CardputerWifi::dx(), y = CardputerWifi::dy();
    constexpr int TOP = 23, HEIGHT = 108;
    lcd.drawFastVLine(236 + x, TOP + y, HEIGHT, LINE);
    const int height = max(4, HEIGHT * shown / count);
    lcd.fillRect(234 + x, TOP + y + (HEIGHT - height) * first / (count - shown), 5, height, color());
}

// Un texte au milieu de l'ecran, sous l'en-tete
void note(const String& title, const char* text) {
    CardputerWifi::bufferedScreen([&]() {
        auto& lcd = CardputerWifi::gfx();
        lcd.fillScreen(BLACK);
        header(title, "");
        lcd.setTextColor(SOFT);
        lcd.drawCentreString(tr(text), 120 + CardputerWifi::dx(), 68 + CardputerWifi::dy());
    });
}

void message(const char* text) { CardputerWifi::showAndWait("News", text); }

// ---------------------------------------------------------------- Pixel

// Dans l'en-tete, a la place du numero : « ... » pendant l'attente, puis un haut-parleur qui ondule.
// Seul ce coin est redessine.
void drawSpeaking(NewsVoice::State state) {
    const uint32_t now = millis();
    CardputerWifi::buffered(146, 0, 40, 20, [&]() {
        auto& lcd = CardputerWifi::gfx();
        const int x = CardputerWifi::dx(), y = CardputerWifi::dy();
        lcd.fillRect(146 + x, y, 40, 20, BLACK);
        if (state == NewsVoice::State::Loading) {
            for (int i = 0; i < 3; i++) {
                lcd.fillRect(162 + i * 7 + x, 9 + y, 3, 3, int(now / 250 % 3) == i ? color() : LINE);
            }
        } else if (state == NewsVoice::State::Speaking) {
            lcd.fillRect(150 + x, 8 + y, 4, 6, color());
            lcd.fillTriangle(153 + x, 8 + y, 159 + x, 3 + y, 159 + x, 18 + y, color());
            lcd.fillTriangle(153 + x, 8 + y, 153 + x, 13 + y, 159 + x, 18 + y, color());
            for (int i = 0; i < 3; i++) {
                const int height = 4 + abs(int((now / 60 + i * 5) % 18) - 9);
                lcd.fillRect(164 + i * 6 + x, 11 - height / 2 + y, 3, height, color());
            }
        }
    });
}

// A appeler a chaque tour d'une boucle d'ecran. Vrai quand l'ecran est a redessiner
bool followVoice(NewsVoice::State& shown, uint32_t& next) {
    const NewsVoice::State state = NewsVoice::state();
    if (state == NewsVoice::State::Failed) {
        NewsVoice::stop();
        message(NewsVoice::error());
        shown = NewsVoice::State::Idle;
        return true;
    }
    if (state != NewsVoice::State::Idle && int32_t(millis() - next) >= 0) {
        next = millis() + 120;
        drawSpeaking(state);
    }
    const bool ended = state == NewsVoice::State::Idle && shown != NewsVoice::State::Idle;
    shown = state;
    return ended;
}

// L ou la demande a la voix : la connexion d'abord, puis la lecture
bool speakRequest(const String& request) {
    if (!ensureWifi()) return false;
    if (!NewsVoice::start(request)) {
        message(NewsVoice::error());
        return false;
    }
    return true;
}

bool speaking() { return NewsVoice::state() != NewsVoice::State::Idle; }

// ---------------------------------------------------------------- telechargement

// Ecrit sur la carte, jusqu'a la taille maximale
class CappedFile : public Stream {
public:
    CappedFile(File& file) : file(file) {}
    size_t write(uint8_t byte) override { return write(&byte, 1); }
    size_t write(const uint8_t* data, size_t size) override {
        if (written >= MAX_DOWNLOAD) return 0;
        const size_t done = file.write(data, size);
        written += done;
        return done;
    }
    int available() override { return 0; }
    int read() override { return -1; }
    int peek() override { return -1; }
    void flush() override {}
    size_t written = 0;

private:
    File& file;
};

// Les redirections sont suivies ici : HTTPClient ne sait pas passer de http a https
bool download(String url) {
    for (int hop = 0; hop < 5; hop++) {
        const bool secure = url.startsWith("https://");
        WiFiClient plain;
        WiFiClientSecure tls;
        tls.setInsecure();  // des nouvelles publiques : le certificat n'est pas verifie
        HTTPClient http;
        http.setConnectTimeout(8000);
        http.setTimeout(10000);
        http.setUserAgent("zab-os");
        const char* wanted[] = {"Location"};
        http.collectHeaders(wanted, 1);
        if (!http.begin(secure ? static_cast<WiFiClient&>(tls) : plain, url)) return false;
        // Sans PSRAM, TLS demande un gros bloc d'un seul tenant : a surveiller sur le port serie
        Serial.printf("news : tas %u, bloc %u\n", unsigned(ESP.getFreeHeap()), unsigned(ESP.getMaxAllocHeap()));
        const int code = http.GET();
        Serial.printf("news : code %d, tas %u, bloc %u\n", code, unsigned(ESP.getFreeHeap()),
                      unsigned(ESP.getMaxAllocHeap()));
        if (code == 301 || code == 302 || code == 303 || code == 307 || code == 308) {
            String next = http.header("Location");
            http.end();
            if (next.startsWith("//")) next = (secure ? "https:" : "http:") + next;
            else if (next.startsWith("/")) next = url.substring(0, url.indexOf('/', url.indexOf("//") + 2)) + next;
            if (!next.startsWith("http")) return false;
            url = next;
            continue;
        }
        bool ok = false;
        if (code == HTTP_CODE_OK) {
            File file = SD.open(DOWNLOAD_PATH, FILE_WRITE);
            if (file) {
                CappedFile sink(file);
                ok = http.writeToStream(&sink) > 0 || sink.written >= MAX_DOWNLOAD;
                file.close();
            }
        }
        http.end();
        return ok;
    }
    return false;
}

// Du flux telecharge au cache : une ligne par article (date, titre, lien, texte). Renvoie leur nombre
int parse(String& feedTitle) {
    File in = SD.open(DOWNLOAD_PATH, FILE_READ);
    File out = SD.open(PARSED_PATH, FILE_WRITE);
    if (!in || !out) {
        if (in) in.close();
        if (out) out.close();
        return 0;
    }
    int count = 0;
    bool written = true;
    Rss::Parser parser([&](Rss::Item& item) {
        for (char& c : item.title) {
            if (c == '\n') c = ' ';
        }
        for (char& c : item.body) {
            if (c == '\n') c = '\x1f';  // les paragraphes tiennent sur la ligne
        }
        char date[24];
        snprintf(date, sizeof(date), "%lld\t", static_cast<long long>(item.date));
        const std::string line = date + item.title + '\t' + item.link + '\t' + item.body + '\n';
        written = out.write(reinterpret_cast<const uint8_t*>(line.data()), line.size()) == line.size();
        return written && ++count < MAX_ITEMS;
    });
    char piece[512];
    int got;
    while (!parser.done() && (got = in.read(reinterpret_cast<uint8_t*>(piece), sizeof(piece))) > 0) {
        parser.feed(piece, got);
    }
    in.close();
    out.close();
    feedTitle = parser.feedTitle.c_str();
    return written ? count : 0;
}

// Telecharge et analyse. Le resultat reste dans PARSED_PATH ; 0 : rien d'utilisable
int fetchFeed(const String& url, String& feedTitle) {
    const bool received = download(url);
    const int count = received ? parse(feedTitle) : 0;
    SD.remove(DOWNLOAD_PATH);
    return count;
}

// L'ancien cache n'est remplace que par un flux bien lu
bool keep(const Feed& feed) {
    SD.remove(cachePath(feed));
    return SD.rename(PARSED_PATH, cachePath(feed));
}

bool refresh(const Feed& feed) {
    String title;
    const bool ok = fetchFeed(feed.url, title) > 0 && keep(feed);
    SD.remove(PARSED_PATH);
    return ok;
}

// ---------------------------------------------------------------- articles

// Les champs d'une ligne du cache
struct Article {
    int64_t date = 0;
    String title, link, body;
};

Article articleFrom(const String& line) {
    Article article;
    const int a = line.indexOf('\t'), b = line.indexOf('\t', a + 1), c = line.indexOf('\t', b + 1);
    if (a < 0 || b < 0 || c < 0) return article;
    article.date = atoll(line.substring(0, a).c_str());
    article.title = line.substring(a + 1, b);
    article.link = line.substring(b + 1, c);
    article.body = line.substring(c + 1);
    article.body.replace('\x1f', '\n');
    return article;
}

// Du plus recent au plus ancien ; les articles sans date restent a la fin, dans l'ordre du flux
std::vector<Entry> loadEntries(const Feed& feed) {
    std::vector<Entry> entries;
    File file = SD.open(cachePath(feed), FILE_READ);
    while (file && file.available() && int(entries.size()) < MAX_ITEMS) {
        const uint32_t offset = file.position();
        const Article article = articleFrom(file.readStringUntil('\n'));
        if (article.title.length()) entries.push_back({offset, article.date, article.title});
    }
    if (file) file.close();
    std::stable_sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) { return a.date > b.date; });
    return entries;
}

Article readArticle(const Feed& feed, const Entry& entry) {
    Article article;
    File file = SD.open(cachePath(feed), FILE_READ);
    if (file && file.seek(entry.offset)) article = articleFrom(file.readStringUntil('\n'));
    if (file) file.close();
    return article;
}

// « 14:05 » pour aujourd'hui, « 31/12 » sinon ; "full" : les deux
String dateText(int64_t date, bool full) {
    if (!date) return "";
    const time_t at = time_t(date), now = time(nullptr);
    tm then, today;
    localtime_r(&at, &then);
    localtime_r(&now, &today);
    const bool same = then.tm_year == today.tm_year && then.tm_yday == today.tm_yday;
    char clock[8], day[8];
    snprintf(clock, sizeof(clock), "%02d:%02d", then.tm_hour, then.tm_min);
    snprintf(day, sizeof(day), "%02d/%02d", then.tm_mday, then.tm_mon + 1);
    if (!full) return same ? clock : day;
    return String(same ? tr("Today") : day) + "  " + clock;
}

String articleRequest(const Article& article) {
    return "article\n" + article.link + "\n" + article.title + "\n" + article.body;
}

// ---------------------------------------------------------------- aide

int drawNewsHelp(int first) {
    static const char* const LINES[] = {
        "N : New feed",
        "D : Delete the feed",
        "Enter : Open",
        "; and . : Up, down",
        "R : Refresh",
        "L : Pixel reads, Del : stop",
        "Reading : PC server needed",
        ", and / : Volume",
        "Fn + Up / Down, - / + : Volume",
        "- / = : Brightness",
        "Feeds : /zab/news",
    };
    return drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), first);
}

Next help() {
    int line = drawNewsHelp(0);
    while (true) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.esc) return Next::Menu;
        if (keys.del) return Next::Back;
        for (char c : keys.word) {
            if (c == CardputerWifi::HELP_KEY) return Next::Back;
            if (c == ';') line = drawNewsHelp(line - 1);
            if (c == '.') line = drawNewsHelp(line + 1);
        }
        delay(10);
    }
}

// Volume et luminosite, communs aux ecrans de lecture
void commonKey(char c) {
    if (c == ',' || c == '/') volume = constrain(volume + (c == '/' ? 5 : -5), 0, 100);
    else if (c == '-' || c == '=') stepBrightness(c == '=');
    applySettings();
}

// ---------------------------------------------------------------- un article

void drawArticle(const Feed& feed, const String& number, const std::vector<String>& lines, int titleLines, int first) {
    const bool reading = speaking();
    CardputerWifi::bufferedScreen([&]() {
        auto& lcd = CardputerWifi::gfx();
        const int x = CardputerWifi::dx(), y = CardputerWifi::dy();
        lcd.fillScreen(BLACK);
        header(fit(feed.name, 132), reading ? String() : number);
        for (int row = 0; row < LINES_SHOWN && first + row < int(lines.size()); row++) {
            const int index = first + row;
            lcd.setTextColor(index < titleLines ? color() : index == titleLines ? SOFT : WHITE);
            lcd.drawString(lines[index], 8 + x, 23 + row * 16 + y);
        }
        scrollbar(first, LINES_SHOWN, lines.size());
    });
}

Next showArticle(const Feed& feed, const Entry& entry, const String& number) {
    const Article article = readArticle(feed, entry);
    // Le titre, la date, puis le texte : des lignes pretes, que le defilement parcourt
    std::vector<String> lines;
    wrap(article.title, 222, lines);
    const int titleLines = lines.size();
    lines.push_back(dateText(article.date, true));
    wrap(article.body, 222, lines);
    const int last = max(0, int(lines.size()) - LINES_SHOWN);

    int first = 0;
    bool redraw = true;
    NewsVoice::State shown = NewsVoice::State::Idle;
    uint32_t nextIcon = 0;
    while (true) {
        if (redraw) {
            drawArticle(feed, number, lines, titleLines, first);
            redraw = false;
            nextIcon = millis();
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.esc) return Next::Menu;
        if (keys.del) {
            if (!speaking()) return Next::Back;
            NewsVoice::stop();
            redraw = true;
        }
        for (char c : keys.word) {
            if (c == CardputerWifi::HELP_KEY) {
                if (help() == Next::Menu) return Next::Menu;
                redraw = true;
            } else if (c == ';' && first > 0) {
                first--;
                redraw = true;
            } else if (c == '.' && first < last) {
                first++;
                redraw = true;
            } else if (c == 'l' || c == 'L') {
                if (speaking()) NewsVoice::stop();
                else speakRequest(articleRequest(article));
                redraw = true;
            } else {
                commonKey(c);
            }
        }
        if (followVoice(shown, nextIcon)) redraw = true;
        delay(10);
    }
}

// ---------------------------------------------------------------- les articles d'un flux

void drawEntries(const Feed& feed, const std::vector<Entry>& entries, int selected, int first) {
    // Le titre entier de l'article choisi, sur deux lignes au plus
    std::vector<String> title;
    wrap(entries[selected].title, 218, title);
    if (title.size() > 2) title[1] = fit(title[1] + " " + title[2], 218);
    const bool reading = speaking();
    CardputerWifi::bufferedScreen([&]() {
        auto& lcd = CardputerWifi::gfx();
        const int x = CardputerWifi::dx(), y = CardputerWifi::dy();
        const int count = entries.size();
        lcd.fillScreen(BLACK);
        header(fit(feed.name, 132), reading ? String() : String(selected + 1) + "/" + String(count));
        int top = 23 + y;
        for (int index = first; index < count && index < first + 4; index++) {
            const Entry& entry = entries[index];
            if (index == selected) {
                lcd.fillRect(4 + x, top, 226, 51, color());
                lcd.setTextColor(BLACK);
                for (int i = 0; i < 2 && i < int(title.size()); i++) lcd.drawString(title[i], 10 + x, top + 1 + i * 16);
                lcd.setTextColor(0x2945);
                lcd.drawString(dateText(entry.date, true), 10 + x, top + 34);
                top += 54;
            } else {
                lcd.setTextColor(SOFT);
                lcd.drawString(dateText(entry.date, false), 8 + x, top);
                lcd.setTextColor(WHITE);
                lcd.drawString(fit(entry.title, 174), 56 + x, top);
                top += 19;
            }
        }
        scrollbar(first, 4, count);
    });
}

Next showFeed(const Feed& feed) {
    // Nouveau telechargement a chaque ouverture. Sans reseau, ce que la carte a garde : on ne cherche a se
    // connecter que si elle n'a rien (R le fait aussi)
    const bool cached = SD.exists(cachePath(feed));
    if (WiFi.status() == WL_CONNECTED || (!cached && ensureWifi())) {
        note(fit(feed.name, 132), N_("Loading..."));
        refresh(feed);
    }
    CardputerWifi::clearEscape();
    std::vector<Entry> entries = loadEntries(feed);
    if (entries.empty()) {
        message(N_("Cannot read the feed"));
        return Next::Back;
    }
    int selected = 0, first = 0;
    bool redraw = true;
    NewsVoice::State shown = NewsVoice::State::Idle;
    uint32_t nextIcon = 0;
    while (true) {
        const int count = entries.size();
        if (redraw) {
            first = max(0, max(min(first, selected), selected - 3));
            drawEntries(feed, entries, selected, first);
            redraw = false;
            nextIcon = millis();
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.esc) return Next::Menu;
        if (keys.del) {
            if (!speaking()) return Next::Back;
            NewsVoice::stop();
            redraw = true;
        }
        const String number = String(selected + 1) + "/" + String(count);
        if (keys.enter) {
            if (showArticle(feed, entries[selected], number) == Next::Menu) return Next::Menu;
            redraw = true;
        }
        for (char c : keys.word) {
            if (c == CardputerWifi::HELP_KEY) {
                if (help() == Next::Menu) return Next::Menu;
                redraw = true;
            } else if (c == ';') {
                selected = (selected + count - 1) % count;
                redraw = true;
            } else if (c == '.') {
                selected = (selected + 1) % count;
                redraw = true;
            } else if (c == 'l' || c == 'L') {
                if (speaking()) NewsVoice::stop();
                else speakRequest(articleRequest(readArticle(feed, entries[selected])));
                redraw = true;
            } else if ((c == 'r' || c == 'R') && ensureWifi()) {
                NewsVoice::stop();
                note(fit(feed.name, 132), N_("Loading..."));
                if (refresh(feed)) {
                    entries = loadEntries(feed);
                    selected = first = 0;
                } else {
                    message(N_("Cannot read the feed"));
                }
                redraw = true;
                break;
            } else {
                commonKey(c);
            }
        }
        if (entries.empty()) return Next::Back;
        if (followVoice(shown, nextIcon)) redraw = true;
        delay(10);
    }
}

// ---------------------------------------------------------------- nouveau flux

// Saisie d'une ligne. Vrai pour Entree, faux pour Esc. Les ; . / sont du texte ici
bool input(const char* step, const char* label, String& value, size_t limit, const String& below, bool spaces) {
    bool redraw = true;
    while (true) {
        if (redraw) {
            redraw = false;
            // La fin d'une longue adresse reste visible
            String tail = value;
            while (M5Cardputer.Display.textWidth(tail + "_") > 212) {
                int from = 1;
                while (from < int(tail.length()) && (tail[from] & 0xC0) == 0x80) from++;
                tail.remove(0, from);
            }
            CardputerWifi::bufferedScreen([&]() {
                auto& lcd = CardputerWifi::gfx();
                const int x = CardputerWifi::dx(), y = CardputerWifi::dy();
                lcd.fillScreen(BLACK);
                header(tr("NEW FEED"), step);
                lcd.setTextColor(SOFT);
                lcd.drawString(tr(label), 12 + x, 34 + y);
                lcd.drawRoundRect(8 + x, 54 + y, 224, 24, 4, color());
                lcd.setTextColor(WHITE);
                lcd.drawString(tail + "_", 14 + x, 58 + y);
                lcd.setTextColor(color());
                lcd.drawCentreString(below, 120 + x, 92 + y);
            });
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.esc) return false;
        if (keys.enter) return true;
        if (keys.del && value.length()) {
            int end = value.length() - 1;
            while (end > 0 && (value[end] & 0xC0) == 0x80) end--;
            value.remove(end);
            redraw = true;
        }
        for (char c : keys.word) {
            if ((c > ' ' || (spaces && c == ' ')) && value.length() < limit) {
                value += c;
                redraw = true;
            }
        }
        delay(10);
    }
}

// L'adresse, verifiee en lisant le flux, puis le nom, propose d'apres son titre
void addFeed(std::vector<Feed>& feeds, int& selected) {
    if (int(feeds.size()) >= MAX_FEEDS) return message(N_("Too many feeds"));
    String url = "https://", problem, title;
    int count = 0;
    while (!count) {
        if (!input("1/2", N_("Feed address"), url, MAX_URL, problem, false)) return;
        const bool plausible = (url.startsWith("https://") || url.startsWith("http://")) && url.length() > 11;
        if (!plausible) {
            problem = tr("Invalid address");
            continue;
        }
        if (!ensureWifi()) return;
        note(tr("NEW FEED"), N_("Loading..."));
        count = fetchFeed(url, title);
        if (!count) problem = tr("Cannot read the feed");
    }
    while (title.length() > MAX_NAME) {
        int end = title.length() - 1;
        while (end > 0 && (title[end] & 0xC0) == 0x80) end--;
        title.remove(end);
    }
    char found[64];
    snprintf(found, sizeof(found), tr("Feed found : %d articles"), count);
    do {
        if (!input("2/2", N_("Feed name"), title, MAX_NAME, found, true)) {
            SD.remove(PARSED_PATH);
            return;
        }
        title.trim();
    } while (!title.length());

    const Feed feed = {String(esp_random(), HEX), title, url};
    feeds.push_back(feed);
    if (keep(feed) && saveFeeds(feeds)) {
        selected = feeds.size() - 1;
    } else {
        feeds.pop_back();
        message(N_("Cannot write on the card"));
    }
}

// ---------------------------------------------------------------- liste des flux

bool confirmDelete(const Feed& feed) {
    CardputerWifi::bufferedScreen([&]() {
        auto& lcd = CardputerWifi::gfx();
        const int x = CardputerWifi::dx(), y = CardputerWifi::dy();
        lcd.fillScreen(BLACK);
        header(tr("NEWS"), "");
        lcd.setTextColor(WHITE);
        lcd.drawCentreString(tr("Delete this feed ?"), 120 + x, 50 + y);
        lcd.setTextColor(color());
        lcd.drawCentreString(feed.name, 120 + x, 74 + y);
    });
    while (true) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.enter) return true;
        if (keys.del || keys.esc) return false;
        delay(10);
    }
}

void drawFeeds(const std::vector<Feed>& feeds, int selected, int first) {
    const bool reading = speaking();
    CardputerWifi::bufferedScreen([&]() {
        auto& lcd = CardputerWifi::gfx();
        const int x = CardputerWifi::dx(), y = CardputerWifi::dy();
        const int count = feeds.size();
        lcd.fillScreen(BLACK);
        header(String(tr("NEWS")) + (reading ? String() : "  " + String(count ? selected + 1 : 0) + "/" + String(count)), "");
        if (!count) {
            lcd.setTextColor(SOFT);
            lcd.drawCentreString(tr("No feed"), 120 + x, 68 + y);
        }
        for (int row = 0; row < ROWS && first + row < count; row++) {
            const int index = first + row;
            const int top = 24 + row * ROW + y;
            if (index == selected) lcd.fillRect(4 + x, top, 232, 17, color());
            lcd.setTextColor(index == selected ? BLACK : WHITE);
            lcd.drawString(feeds[index].name, 10 + x, top + 1);
        }
    });
}

// « lis mes actualites », demande a l'assistant : les titres les plus recents de chaque flux
void readHeadlines(const std::vector<Feed>& feeds) {
    if (feeds.empty() || !ensureWifi()) return;
    note(tr("NEWS"), N_("Loading..."));
    String request = "headlines\n";
    for (int i = 0; i < int(feeds.size()) && i < 4; i++) {
        refresh(feeds[i]);
        const std::vector<Entry> entries = loadEntries(feeds[i]);
        if (entries.empty()) continue;
        request += feeds[i].name + "\n";
        for (int k = 0; k < 3 && k < int(entries.size()); k++) request += "- " + entries[k].title + "\n";
    }
    speakRequest(request);
}

void listFeeds() {
    std::vector<Feed> feeds = loadFeeds();
    if (appArgs == "read") readHeadlines(feeds);
    appArgs = "";
    CardputerWifi::clearEscape();
    int selected = 0, first = 0;
    bool redraw = true;
    NewsVoice::State shown = NewsVoice::State::Idle;
    uint32_t nextIcon = 0;
    while (true) {
        const int count = feeds.size();
        if (redraw) {
            selected = max(0, min(selected, count - 1));
            first = max(0, max(min(first, selected), selected - ROWS + 1));
            drawFeeds(feeds, selected, first);
            redraw = false;
            nextIcon = millis();
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.esc) return;
        if (keys.del) {
            if (!speaking()) return;
            NewsVoice::stop();
            redraw = true;
        }
        if (keys.enter && count) {
            NewsVoice::stop();
            if (showFeed(feeds[selected]) == Next::Menu) return;
            redraw = true;
        }
        for (char c : keys.word) {
            if (c == CardputerWifi::HELP_KEY) {
                if (help() == Next::Menu) return;
                redraw = true;
            } else if (c == 'n' || c == 'N') {
                NewsVoice::stop();
                addFeed(feeds, selected);
                CardputerWifi::clearEscape();
                redraw = true;
            } else if (!count) {
                commonKey(c);
                continue;
            } else if (c == ';') {
                selected = (selected + count - 1) % count;
                redraw = true;
            } else if (c == '.') {
                selected = (selected + 1) % count;
                redraw = true;
            } else if (c == 'd' || c == 'D') {
                NewsVoice::stop();
                if (confirmDelete(feeds[selected])) {
                    const Feed gone = feeds[selected];
                    feeds.erase(feeds.begin() + selected);
                    if (saveFeeds(feeds)) SD.remove(cachePath(gone));  // le flux et son cache
                    else message(N_("Cannot write on the card"));
                }
                redraw = true;
            } else {
                commonKey(c);
                continue;
            }
            break;
        }
        if (followVoice(shown, nextIcon)) redraw = true;
        delay(10);
    }
}

}  // namespace

void runNews() {
    Widgets::openApp();
    M5Cardputer.Display.setFont(&Fonts::small);  // les largeurs de texte sont mesurees avec elle
    if (!CardputerWifi::beginSD()) {
        CardputerWifi::showAndWait("No SD card", "Insert a card");
        return;
    }
    SD.mkdir(ZAB_ROOT);
    SD.mkdir(ZAB_NEWS);
    // Les dates des articles sont montrees a l'heure d'ici. Sans reseau, on n'en cherche pas un ici
    if (WiFi.status() == WL_CONNECTED) Dates::readClock("News");
    const String zone = Config::getString("timezone", "CET-1CEST,M3.5.0,M10.5.0/3");
    setenv("TZ", zone.c_str(), 1);
    tzset();
    CardputerWifi::clearEscape();
    listFeeds();
    if (NewsVoice::busy()) note(tr("NEWS"), N_("Loading..."));  // une demande au PC n'est pas encore finie
    NewsVoice::wait();
    SD.remove(ZAB_NEWS "/_say_a.wav");
    SD.remove(ZAB_NEWS "/_say_b.wav");
}
