#include "tasks.h"

#include <SD.h>

#include "i18n.h"
#include "storage.h"

namespace Tasks {
namespace {

// Une liste par titre "# Nom", puis ses elements : "- " a faire, "x " coche
const char* const PATH = ZAB_TASKS "/lists.txt";
const char* const TEMP = ZAB_TASKS "/lists.tmp";
const char* const OLD_NOTE = ZAB_NOTEPAD "/courses.txt";  // l'ancienne liste de courses, dans Notepad
const char* const DONE = "\xE2\x9C\x93 ";                  // la coche (U+2713) et une espace

// La liste de courses, quel que soit le nom qu'elle a recu selon la langue ; -1 s'il n'y en a pas
int findShopping(const std::vector<List>& lists) {
    static const char* const NAMES[] = {"Courses", "Shopping", "Compras", "Einkauf", "買い物"};
    for (size_t i = 0; i < lists.size(); i++) {
        for (const char* name : NAMES) {
            if (lists[i].name.equalsIgnoreCase(name)) return i;
        }
    }
    return -1;
}

List& shoppingIn(std::vector<List>& lists) {
    const int found = findShopping(lists);
    if (found >= 0) return lists[found];
    lists.insert(lists.begin(), {tr(N_("Shopping")), {}});
    return lists.front();
}

std::vector<String> linesOf(const String& text) {
    std::vector<String> lines;
    for (int start = 0; start < int(text.length());) {
        int end = text.indexOf('\n', start);
        if (end < 0) end = text.length();
        String line = text.substring(start, end);
        line.trim();
        if (line.length()) lines.push_back(line);
        start = end + 1;
    }
    return lines;
}

String readAll(const char* path) {
    String text;
    File file = SD.open(path, FILE_READ);
    if (!file) return text;
    text.reserve(file.size());
    while (file.available()) {
        uint8_t block[129];
        const int got = file.read(block, 128);
        if (got <= 0) break;
        block[got] = 0;
        text += reinterpret_cast<const char*>(block);
    }
    file.close();
    return text;
}

}  // namespace

bool save(const std::vector<List>& lists) {
    SD.mkdir(ZAB_ROOT);
    SD.mkdir(ZAB_TASKS);
    File file = SD.open(TEMP, FILE_WRITE);
    if (!file) return false;
    bool ok = true;
    for (const List& list : lists) {
        ok = ok && file.print("# " + list.name + "\n");
        for (const Item& item : list.items) ok = ok && file.print(String(item.done ? "x " : "- ") + item.text + "\n");
    }
    file.close();
    if (!ok) return false;  // l'ancien fichier reste entier
    SD.remove(PATH);
    return SD.rename(TEMP, PATH);
}

std::vector<List> load() {
    std::vector<List> lists;
    // Coupure entre l'effacement et le renommage : le fichier temporaire est le bon
    for (const String& line : linesOf(readAll(SD.exists(PATH) ? PATH : TEMP))) {
        if (line.startsWith("# ")) {
            lists.push_back({line.substring(2), {}});
        } else if (lists.size() && line.length() > 2) {
            lists.back().items.push_back({line.substring(2), line[0] == 'x'});
        }
    }
    // La liste de courses tenue dans Notepad est reprise une fois ; le fichier est garde sous un autre nom
    if (SD.exists(OLD_NOTE)) {
        const std::vector<String> old = linesOf(readAll(OLD_NOTE));
        if (old.size()) {
            List& courses = shoppingIn(lists);
            for (const String& line : old) courses.items.push_back({line, false});
        }
        if (!old.size() || save(lists)) {
            SD.remove(ZAB_NOTEPAD "/courses.bak");
            SD.rename(OLD_NOTE, ZAB_NOTEPAD "/courses.bak");
        }
    }
    return lists;
}

String shopping() {
    const std::vector<List> lists = load();
    const int found = findShopping(lists);
    String text;
    if (found < 0) return text;
    for (const Item& item : lists[found].items) text += (item.done ? DONE : "") + item.text + "\n";
    return text;
}

bool setShopping(const String& text) {
    std::vector<List> lists = load();
    const std::vector<String> lines = linesOf(text);
    if (lines.empty() && findShopping(lists) < 0) return true;
    List& courses = shoppingIn(lists);
    courses.items.clear();
    const size_t mark = strlen(DONE);
    for (const String& line : lines) {
        const bool done = line.startsWith(DONE);
        courses.items.push_back({done ? line.substring(mark) : line, done});
    }
    return save(lists);
}

}  // namespace Tasks
