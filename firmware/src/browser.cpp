#include "browser.h"
#include "i18n.h"

#include <M5Cardputer.h>
#include <CardputerWifiUI.h>
#include <SD.h>
#include <algorithm>

#include "player.h"

namespace {

constexpr size_t MAX_ENTRIES = 500;
constexpr int VISIBLE = 5, ROW = 18;

bool before(const String& a, const String& b) {
    return strcasecmp(a.c_str(), b.c_str()) < 0;
}

// "extensions" est une liste separee par des espaces : ".mp3 .flac"
bool hasExtension(const String& name, const char* extensions) {
    String list = extensions;
    int start = 0;
    while (start < (int)list.length()) {
        int end = list.indexOf(' ', start);
        if (end < 0) end = list.length();
        if (name.endsWith(list.substring(start, end))) return true;
        start = end + 1;
    }
    return false;
}

// Sous-dossiers (folders = true) ou fichiers de ces extensions, sans les caches
std::vector<String> scan(const String& folder, bool folders, const char* extension) {
    std::vector<String> names;
    File dir = SD.open(folder);
    if (!dir) return names;
    for (File entry = dir.openNextFile(); entry; entry = dir.openNextFile()) {
        const String name = entry.name();
        String lower = name;
        lower.toLowerCase();
        const bool wanted = folders
                                ? entry.isDirectory() && name != "System Volume Information"
                                : !entry.isDirectory() && hasExtension(lower, extension);
        if (wanted && !name.startsWith(".") && names.size() < MAX_ENTRIES) {
            names.push_back(name);
        }
        entry.close();
    }
    std::sort(names.begin(), names.end(), before);
    return names;
}

String parentOf(const String& folder) {
    const int slash = folder.lastIndexOf('/');
    return slash <= 0 ? String("/") : folder.substring(0, slash);
}

}  // namespace

String joinPath(const String& folder, const String& name) {
    return folder.endsWith("/") ? folder + name : folder + "/" + name;
}

std::vector<String> listFiles(const String& folder, const char* extension) {
    return scan(folder, false, extension);
}

namespace {

// pickDir : choix d'un dossier, sinon d'un fichier. "from" : nom a preselectionner.
Pick browse(String& target, String here, String from, const char* extension, bool pickDir) {
    auto& lcd = M5Cardputer.Display;
    if (!SD.exists(here)) here = "/";

    while (true) {
        lcd.fillScreen(BLACK);
        lcd.setTextColor(DARKGREY);
        lcd.drawString(tr("Reading..."), 8, 60);
        const std::vector<String> folders = scan(here, true, extension);
        const std::vector<String> found = scan(here, false, extension);
        const int files = found.size();

        std::vector<String> rows;
        if (pickDir) {
            rows.push_back(files ? String(tr("Play this folder")) + " (" + String(files) + ")" : String(tr("No file here")));
        }
        if (here != "/") rows.push_back("..");
        const int firstFolder = rows.size();
        for (const String& name : folders) rows.push_back(Player::plainText(name) + "/");
        const int firstFile = rows.size();
        if (!pickDir) {
            for (const String& name : found) rows.push_back(Player::plainText(name));
        }
        if (rows.empty()) rows.push_back(tr("No file here"));

        const int count = rows.size();
        int selected = !pickDir || files || count == 1 ? 0 : 1;
        for (int i = 0; !pickDir && i < files; i++) {
            if (found[i] == from) selected = firstFile + i;
        }
        for (size_t i = 0; i < folders.size(); i++) {
            if (folders[i] == from) selected = firstFolder + i;
        }

        String next;  // dossier a ouvrir
        int first = 0;
        bool redraw = true;
        while (next.isEmpty()) {
            if (redraw) {
                redraw = false;
                first = std::max(std::min(first, selected), selected - VISIBLE + 1);
                CardputerWifi::buffered(0, 0, 240, 135, [&]() {
                    auto& lcd = CardputerWifi::gfx();
                    lcd.fillScreen(BLACK);
                    lcd.setTextColor(Player::AMBER);
                    // La fin du chemin est la partie utile
                    String title = Player::plainText(here);
                    while (lcd.textWidth(title) > 224) title.remove(0, 1);
                    lcd.drawString(title, 8, 2);
                    lcd.drawFastHLine(0, 20, 240, Player::DIM);
                    for (int row = 0; row < VISIBLE && first + row < count; row++) {
                        const int index = first + row;
                        const int y = 24 + row * ROW;
                        if (index == selected) lcd.fillRect(4, y, 232, 17, Player::AMBER);
                        lcd.setTextColor(index == selected ? BLACK : WHITE);
                        lcd.drawString(cut(rows[index], 32), 10, y + 1);
                    }
                    lcd.setTextColor(DARKGREY);
                    lcd.drawString(tr("Enter : OK  Del : back  Esc : menu"), 8, 119);
                });
            }

            CardputerWifi::Keys keys = CardputerWifi::readKeys();
            if (keys.del) return Pick::Back;
            bool enter = keys.enter;
            for (char c : keys.word) {
                if (Player::isEscape(c)) return Pick::Menu;
                if (c == ';') selected = (selected + count - 1) % count;
                if (c == '.') selected = (selected + 1) % count;
                if (c == '/' && selected >= firstFolder && selected < firstFile) enter = true;
                if (c == ',' && here != "/") next = parentOf(here);
                redraw = true;
            }
            if (enter) {
                if (selected >= firstFile && selected - firstFile < files && !pickDir) {
                    target = joinPath(here, found[selected - firstFile]);
                    return Pick::File;
                }
                if (pickDir && selected == 0) {
                    if (files) {
                        target = here;
                        return Pick::Folder;
                    }
                } else if (selected >= firstFolder && selected < firstFile) {
                    next = joinPath(here, folders[selected - firstFolder]);
                } else if (selected < firstFolder && here != "/") {
                    next = parentOf(here);
                }
            }
            delay(10);
        }
        from = next == parentOf(here) ? here.substring(here.lastIndexOf('/') + 1) : String();
        here = next;
    }
}

}  // namespace

Pick pickFolder(String& folder, const char* extension) {
    return browse(folder, folder, "", extension, true);
}

Pick pickFile(String& path, const char* extension) {
    return browse(path, parentOf(path), path.substring(path.lastIndexOf('/') + 1), extension, false);
}
