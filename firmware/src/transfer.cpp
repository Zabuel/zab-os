// Transfert Wi-Fi : une page web pour envoyer des fichiers sur la carte et en
// recuperer, sur toute la carte. Le serveur tourne dans sa propre tache et elle
// seule accede a la carte ; la boucle principale affiche.
#include <M5Cardputer.h>
#include "fonts_latin.h"
#include "i18n.h"
#include <ArduinoJson.h>
#include <CardputerWifi.h>
#include <CardputerWifiUI.h>
#include <SD.h>
#include <WiFi.h>
#include <esp_http_server.h>
#include <mbedtls/base64.h>
#include <memory>
#include <vector>

#include "apps.h"
#include "player.h"
#include "safepath.h"
#include "transfer_page.h"

namespace {

using namespace Player;

constexpr size_t BLOCK = 4096;
constexpr int MAX_FAILURES = 20;  // codes faux avant blocage

char expected[32];  // en-tete Authorization attendu
volatile bool leaving = false;
volatile int failures = 0;
volatile uint32_t sentFiles = 0, takenFiles = 0, done = 0, total = 0;
volatile bool receiving = false;
char current[48] = "";  // fichier en cours, pour l'ecran

esp_err_t fail(httpd_req_t* req, const char* status, const char* text) {
    httpd_resp_set_status(req, status);
    httpd_resp_set_type(req, "text/plain; charset=utf-8");
    httpd_resp_sendstr(req, tr(text));
    return ESP_FAIL;  // ferme la connexion : le corps n'a peut-etre pas ete lu
}

// Identifiant "zab" et code affiche a l'ecran
bool allowedUser(httpd_req_t* req) {
    char given[64] = "";
    httpd_req_get_hdr_value_str(req, "Authorization", given, sizeof(given));
    if (failures < MAX_FAILURES && strcmp(given, expected) == 0) return true;
    if (given[0]) {
        failures++;
        delay(1000);
    }
    httpd_resp_set_hdr(req, "WWW-Authenticate", "Basic realm=\"zab-os\"");
    fail(req, "401 Unauthorized", N_("Wrong code"));
    return false;
}

// Refuse les envois venus d'une autre page web (cet en-tete l'en empeche)
bool fromOurPage(httpd_req_t* req) {
    return httpd_req_get_hdr_value_len(req, "X-Zab") > 0;
}

// Valeur "key" d'une adresse ou d'un formulaire, verifiee comme chemin
bool pathFrom(const char* form, const char* key, String& path) {
    std::unique_ptr<char[]> value(new (std::nothrow) char[780]);
    if (!value || httpd_query_key_value(form, key, value.get(), 780) != ESP_OK) return false;
    const std::string decoded = SafePath::decode(value.get());
    if (!SafePath::allowed(decoded)) return false;
    path = decoded.c_str();
    return true;
}

// Le parametre "path" de l'adresse
bool askedPath(httpd_req_t* req, String& path) {
    std::unique_ptr<char[]> query(new (std::nothrow) char[800]);
    return query && httpd_req_get_url_query_str(req, query.get(), 800) == ESP_OK &&
           pathFrom(query.get(), "path", path);
}

// Les operations recoivent leurs chemins dans le corps : une adresse est
// limitee a 512 caracteres. La racine n'est jamais acceptee.
bool askedForm(httpd_req_t* req, String& path, String* to = nullptr) {
    const size_t length = req->content_len;
    if (!length || length > 1600) return false;
    std::unique_ptr<char[]> form(new (std::nothrow) char[length + 1]);
    if (!form) return false;
    for (size_t at = 0; at < length;) {
        const int got = httpd_req_recv(req, form.get() + at, length - at);
        if (got <= 0) return false;
        at += got;
    }
    form[length] = 0;
    if (!pathFrom(form.get(), "path", path) || path == "/") return false;
    return !to || (pathFrom(form.get(), "to", *to) && *to != "/");
}

// Textes de la page web : traduits ici, puis repris par son script (transfer_page.h)
const char* const WEB_LINES[] = {
    "Wi-Fi Transfer",
    "Send files",
    "New folder",
    "Delete",
    "Cut",
    "Copy",
    "Paste",
    "Drop files here",
    "Select all",
    "Name",
    "Size",
    "{n} selected",
    "{n} to move",
    "{n} to copy",
    "Rename",
    "Cannot read the folder",
    "Destination",
    "Drop files here to send them to {n}",
    "Connection lost",
    "{n} item(s) ready : open a folder, then Paste",
    "{n} items",
    "Folders are deleted with all their content.",
    "Delete {n} from the SD card?",
    "This cannot be undone.",
    "Deleting",
    "New name",
    "Renaming",
    "Moving files",
    "Copying",
    N_("A folder cannot go into itself"),
    "{n} file(s) sent",
    "Folder name",
};

// « {"anglais":"traduction",...} »
String dictionary() {
    String out = "<script>const LANG={";
    for (const char* key : WEB_LINES) {
        String value = tr(key);
        value.replace("\\", "\\\\");
        value.replace("\"", "\\\"");
        out += String("\"") + key + "\":\"" + value + "\",";
    }
    return out + "};</script>\n";
}

esp_err_t getPage(httpd_req_t* req) {
    if (!allowedUser(req)) return ESP_FAIL;
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    const char* script = strstr(TRANSFER_PAGE, "<script>");
    const String words = dictionary();
    httpd_resp_send_chunk(req, TRANSFER_PAGE, script - TRANSFER_PAGE);
    httpd_resp_send_chunk(req, words.c_str(), words.length());
    httpd_resp_send_chunk(req, script, strlen(script));
    return httpd_resp_send_chunk(req, nullptr, 0);
}

esp_err_t getList(httpd_req_t* req) {
    if (!allowedUser(req)) return ESP_FAIL;
    String path;
    if (!askedPath(req, path)) return fail(req, "400 Bad Request", N_("Invalid path"));
    File folder = SD.open(path);
    if (!folder || !folder.isDirectory()) return fail(req, "404 Not Found", N_("No such folder"));
    httpd_resp_set_type(req, "application/json");
    httpd_resp_sendstr_chunk(req, "[");
    bool first = true;
    for (File file = folder.openNextFile(); file && !leaving; file = folder.openNextFile()) {
        const String name = file.name();
        JsonDocument entry;
        entry["name"] = name;
        entry["dir"] = file.isDirectory();
        entry["size"] = file.size();
        String json;
        serializeJson(entry, json);  // remplace le contenu de la chaine
        if (!first && httpd_resp_sendstr_chunk(req, ",") != ESP_OK) return ESP_FAIL;
        first = false;
        if (httpd_resp_sendstr_chunk(req, json.c_str()) != ESP_OK) return ESP_FAIL;
    }
    httpd_resp_sendstr_chunk(req, "]");
    return httpd_resp_sendstr_chunk(req, nullptr);
}

void startProgress(const String& path, uint32_t size) {
    const String name = plainText(path.substring(path.lastIndexOf('/') + 1));
    strlcpy(current, name.c_str(), sizeof(current));
    done = 0;
    total = size;
}

esp_err_t getFile(httpd_req_t* req) {
    if (!allowedUser(req)) return ESP_FAIL;
    String path;
    if (!askedPath(req, path)) return fail(req, "400 Bad Request", N_("Invalid path"));
    File file = SD.open(path, FILE_READ);
    if (!file || file.isDirectory()) return fail(req, "404 Not Found", N_("No such file"));
    std::unique_ptr<uint8_t[]> block(new (std::nothrow) uint8_t[BLOCK]);
    if (!block) return fail(req, "500 Internal Server Error", N_("Not enough memory"));

    // Nom propose par le navigateur, accents compris
    String disposition = "attachment; filename*=UTF-8''";
    for (const char* p = path.c_str() + path.lastIndexOf('/') + 1; *p; p++) {
        if (isalnum((unsigned char)*p) || strchr("-_.", *p)) {
            disposition += *p;
        } else {
            char code[4];
            snprintf(code, sizeof(code), "%%%02X", (unsigned char)*p);
            disposition += code;
        }
    }
    httpd_resp_set_type(req, "application/octet-stream");
    httpd_resp_set_hdr(req, "Content-Disposition", disposition.c_str());

    startProgress(path, file.size());
    receiving = false;
    int got;
    while ((got = file.read(block.get(), BLOCK)) > 0) {
        if (leaving || httpd_resp_send_chunk(req, (const char*)block.get(), got) != ESP_OK) {
            current[0] = 0;
            return ESP_FAIL;
        }
        done += got;
    }
    takenFiles++;
    current[0] = 0;
    return httpd_resp_send_chunk(req, nullptr, 0);
}

// Le corps de la requete est le fichier. Il est ecrit a cote puis renomme : une
// coupure ne laisse ni fichier tronque ni original perdu.
esp_err_t postUpload(httpd_req_t* req) {
    if (!allowedUser(req)) return ESP_FAIL;
    String path;
    if (!fromOurPage(req) || !askedPath(req, path) || path == "/") {
        return fail(req, "400 Bad Request", N_("Invalid name"));
    }
    std::unique_ptr<uint8_t[]> block(new (std::nothrow) uint8_t[BLOCK]);
    if (!block) return fail(req, "500 Internal Server Error", N_("Not enough memory"));
    const String part = path + ".part";
    File file = SD.open(part, FILE_WRITE);
    if (!file) return fail(req, "500 Internal Server Error", N_("Cannot write on the card"));

    startProgress(path, req->content_len);
    receiving = true;
    size_t left = req->content_len;
    int waits = 0;
    const char* error = nullptr;
    while (left && !error) {
        // Remplit un bloc entier avant d'ecrire : la carte est bien plus rapide
        size_t filled = 0;
        while (filled < BLOCK && left && !error) {
            const int got = httpd_req_recv(req, (char*)block.get() + filled,
                                           min(left, BLOCK - filled));
            if (leaving) {
                error = N_("Stopped on the device");
            } else if (got == HTTPD_SOCK_ERR_TIMEOUT && ++waits < 4) {
                continue;
            } else if (got <= 0) {
                error = N_("Connection lost");
            } else {
                waits = 0;
                filled += got;
                left -= got;
                done += got;
            }
        }
        if (!error && file.write(block.get(), filled) != filled) error = N_("Card full");
    }
    file.close();
    if (!error && SD.exists(path) && !SD.remove(path)) error = N_("Cannot replace the file");
    if (!error && !SD.rename(part, path)) error = N_("Cannot save the file");
    current[0] = 0;
    if (error) {
        SD.remove(part);
        return fail(req, "500 Internal Server Error", error);
    }
    sentFiles++;
    return httpd_resp_sendstr(req, "OK");
}

esp_err_t postFolder(httpd_req_t* req) {
    if (!allowedUser(req)) return ESP_FAIL;
    String path;
    if (!fromOurPage(req) || !askedPath(req, path)) {
        return fail(req, "400 Bad Request", N_("Invalid name"));
    }
    if (!SD.mkdir(path)) return fail(req, "500 Internal Server Error", N_("Cannot create the folder"));
    return httpd_resp_sendstr(req, "OK");
}

// La FAT ne distingue pas les majuscules
bool samePath(const String& a, const String& b) { return a.equalsIgnoreCase(b); }

bool isInside(String path, String folder) {
    path.toLowerCase();
    folder.toLowerCase();
    return path.startsWith(folder + "/");
}

// Supprime un fichier, ou un dossier et son contenu. Sans recursion : la pile de
// la tache du serveur est petite.
bool removeTree(const String& path) {
    std::vector<String> todo{path};
    while (!todo.empty()) {
        if (leaving) return false;
        const String here = todo.back();
        File entry = SD.open(here);
        if (!entry) return false;
        if (!entry.isDirectory()) {
            entry.close();
            if (!SD.remove(here)) return false;
            todo.pop_back();
            continue;
        }
        File child = entry.openNextFile();
        if (child) {  // le contenu d'abord
            todo.push_back(here + "/" + child.name());
            child.close();
            entry.close();
        } else {
            entry.close();
            if (!SD.rmdir(here)) return false;
            todo.pop_back();
        }
    }
    return true;
}

bool copyFile(File& in, const String& to, uint8_t* block) {
    File out = SD.open(to, FILE_WRITE);
    if (!out) return false;
    startProgress(to, in.size());
    bool ok = true;
    int got;
    while (ok && (got = in.read(block, BLOCK)) > 0) {
        ok = !leaving && out.write(block, got) == size_t(got);
        done += got;
    }
    ok = ok && done == total;
    out.close();
    current[0] = 0;
    if (!ok) SD.remove(to);  // pas de fichier tronque
    return ok;
}

bool copyTree(const String& from, const String& to) {
    std::unique_ptr<uint8_t[]> block(new (std::nothrow) uint8_t[BLOCK]);
    if (!block) return false;
    std::vector<std::pair<String, String> > todo{{from, to}};
    while (!todo.empty()) {
        if (leaving) return false;
        const std::pair<String, String> item = todo.back();
        todo.pop_back();
        File in = SD.open(item.first);
        if (!in) return false;
        if (!in.isDirectory()) {
            if (!copyFile(in, item.second, block.get())) return false;
            continue;
        }
        if (!SD.mkdir(item.second)) return false;
        for (File child = in.openNextFile(); child; child = in.openNextFile()) {
            todo.push_back({item.first + "/" + child.name(), item.second + "/" + child.name()});
        }
    }
    return true;
}

esp_err_t postDelete(httpd_req_t* req) {
    if (!allowedUser(req)) return ESP_FAIL;
    String path;
    if (!fromOurPage(req) || !askedForm(req, path)) {
        return fail(req, "400 Bad Request", N_("Invalid name"));
    }
    if (!removeTree(path)) return fail(req, "500 Internal Server Error", N_("Cannot delete"));
    return httpd_resp_sendstr(req, "OK");
}

// Deplacer (donc renommer) ou copier. La destination ne doit pas exister.
esp_err_t moveOrCopy(httpd_req_t* req, bool copy) {
    if (!allowedUser(req)) return ESP_FAIL;
    String from, to;
    if (!fromOurPage(req) || !askedForm(req, from, &to)) {
        return fail(req, "400 Bad Request", N_("Invalid name"));
    }
    if (!SD.exists(from)) return fail(req, "404 Not Found", N_("No such item"));
    if (isInside(to, from)) return fail(req, "400 Bad Request", N_("A folder cannot go into itself"));
    const bool caseOnly = !copy && from != to && samePath(from, to);
    if (!caseOnly && SD.exists(to)) return fail(req, "409 Conflict", N_("Name already used"));
    bool ok;
    if (copy) {
        ok = copyTree(from, to);
    } else if (caseOnly) {  // en deux temps, sinon "existe deja"
        const String between = from + ".ren";
        ok = !SD.exists(between) && SD.rename(from, between) && SD.rename(between, to);
    } else {
        ok = SD.rename(from, to);
    }
    if (!ok) {
        return fail(req, "500 Internal Server Error", copy ? N_("Copy incomplete") : N_("Cannot move"));
    }
    return httpd_resp_sendstr(req, "OK");
}

esp_err_t postMove(httpd_req_t* req) { return moveOrCopy(req, false); }
esp_err_t postCopy(httpd_req_t* req) { return moveOrCopy(req, true); }

httpd_handle_t startServer() {
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.stack_size = 8192;
    config.max_uri_handlers = 10;
    config.lru_purge_enable = true;
    httpd_handle_t server = nullptr;
    if (httpd_start(&server, &config) != ESP_OK) return nullptr;
    const httpd_uri_t routes[] = {
        {"/", HTTP_GET, getPage, nullptr},
        {"/api/list", HTTP_GET, getList, nullptr},
        {"/api/file", HTTP_GET, getFile, nullptr},
        {"/api/upload", HTTP_POST, postUpload, nullptr},
        {"/api/mkdir", HTTP_POST, postFolder, nullptr},
        {"/api/delete", HTTP_POST, postDelete, nullptr},
        {"/api/move", HTTP_POST, postMove, nullptr},
        {"/api/copy", HTTP_POST, postCopy, nullptr},
    };
    for (const httpd_uri_t& route : routes) httpd_register_uri_handler(server, &route);
    return server;
}

void drawScreen(const String& code) {
    CardputerWifi::buffered(0, 0, 240, 135, [&]() {
        auto& lcd = CardputerWifi::gfx();
        lcd.fillScreen(BLACK);
        lcd.setTextColor(color());
        lcd.drawString(tr("WI-FI TRANSFER"), 8, 2);
        drawWifiIcon();
        lcd.drawFastHLine(0, 20, 240, color());
        if (failures >= MAX_FAILURES) {
            lcd.setTextColor(RED);
            lcd.drawCentreString(tr("Locked : too many wrong codes"), 120, 50);
        } else {
            lcd.setFont(&Fonts::bold9);
            lcd.setTextColor(WHITE);
            lcd.drawCentreString("http://" + WiFi.localIP().toString(), 120, 36);
            lcd.setFont(&Fonts::small);
            lcd.setTextColor(color());
            lcd.drawCentreString(String(tr("User")) + " : zab    " + tr("Code") + " : " + code, 120, 60);
        }
        if (current[0]) {
            const int percent = total ? uint64_t(done) * 100 / total : 100;
            lcd.setTextColor(WHITE);
            lcd.drawString(String(current).substring(0, 28), 8, 82);
            lcd.fillRect(8, 101, 224, 6, DIM);
            lcd.fillRect(8, 101, percent * 224 / 100, 6, color());
        } else {
            lcd.setTextColor(DARKGREY);
            lcd.drawCentreString(String(tr("Received")) + " : " + String(unsigned(sentFiles)) +
                                     "    " + String(tr("Sent")) + " : " + String(unsigned(takenFiles)), 120, 88);
        }
        lcd.setTextColor(DARKGREY);
        lcd.drawRightString(tr("H : Help"), 232, 119);
    });
}

void drawHelpScreen() {
    static const char* const LINES[] = {
        "Same Wi-Fi on both devices",
        "Type the address in a browser",
        "User zab + code on screen",
        "Drop to send, click to get",
        "W : Select a Wi-Fi",
        "Del : Return to transfer",
        "Esc : Return to menu",
    };
    drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), 0);
}

}  // namespace

void runTransfer() {
    CardputerWifi::beginSD();
    loadColor();

    // Un nouveau code a chaque ouverture
    char code[5];
    snprintf(code, sizeof(code), "%04u", unsigned(esp_random() % 10000));
    const String login = String("zab:") + code;
    size_t length = 0;
    strcpy(expected, "Basic ");
    mbedtls_base64_encode((unsigned char*)expected + 6, sizeof(expected) - 6, &length,
                          (const unsigned char*)login.c_str(), login.length());

    leaving = false;
    failures = 0;
    sentFiles = takenFiles = done = total = 0;
    current[0] = 0;
    httpd_handle_t server = startServer();
    if (!server) {
        CardputerWifi::showAndWait("Wi-Fi Transfer", "Cannot start the server");
        return;
    }

    bool help = false, redraw = true;
    uint32_t drawn = 0;
    while (true) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del) {
            if (!help) break;
            help = false;
            redraw = true;
        }
        bool quit = false, wifi = false;
        for (char c : keys.word) {
            if (isEscape(c)) quit = true;
            if (help) scrollHelp(c);
            if (c == 'h' || c == 'H') {
                help = !help;
                if (help) drawHelpScreen();
                redraw = !help;
            }
            // Pas pendant un transfert, qui serait coupe
            if ((c == 'w' || c == 'W') && !current[0]) wifi = true;
        }
        if (quit) break;
        if (wifi) {
            httpd_stop(server);
            CardputerWifi::clearEscape();
            chooseWifi();
            if (CardputerWifi::escaped()) return;  // Esc : menu principal
            server = startServer();
            if (!server) {
                CardputerWifi::showAndWait("Wi-Fi Transfer", "Cannot start the server");
                return;
            }
            help = false;
            redraw = true;
        }
        // Plus souvent pendant un transfert, pour la barre
        if (!help && (redraw || millis() - drawn > (current[0] ? 300u : 1000u))) {
            redraw = false;
            drawn = millis();
            drawScreen(code);
        }
        delay(10);
    }
    leaving = true;  // interrompt un transfert en cours
    httpd_stop(server);
}
