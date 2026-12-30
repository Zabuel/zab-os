#include "i18n.h"

#include <string.h>

#include "config.h"
#include "i18n_table.h"

namespace I18n {

const char* const CODES[COUNT] = {"en", "fr", "es", "de", "ja"};
const char* const NAMES[COUNT] = {"English", "Français", "Español", "Deutsch", "日本語"};

namespace {
Lang current = EN;

const char* const MONTHS_SHORT[COUNT][12] = {
    {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"},
    {"janv", "févr", "mars", "avr", "mai", "juin", "juil", "août", "sept", "oct", "nov", "déc"},
    {"ene", "feb", "mar", "abr", "may", "jun", "jul", "ago", "sep", "oct", "nov", "dic"},
    {"Jan", "Feb", "März", "Apr", "Mai", "Juni", "Juli", "Aug", "Sep", "Okt", "Nov", "Dez"},
    {"1月", "2月", "3月", "4月", "5月", "6月", "7月", "8月", "9月", "10月", "11月", "12月"}};
const char* const WEEKDAYS[COUNT][7] = {{"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"},
                                        {"dim", "lun", "mar", "mer", "jeu", "ven", "sam"},
                                        {"dom", "lun", "mar", "mié", "jue", "vie", "sáb"},
                                        {"So", "Mo", "Di", "Mi", "Do", "Fr", "Sa"},
                                        {"日", "月", "火", "水", "木", "金", "土"}};
}

const char* monthShort(int month) { return MONTHS_SHORT[current][month % 12]; }
const char* weekday(int day) { return WEEKDAYS[current][day % 7]; }

// Le japonais ecrit l'annee, puis le mois, puis le jour
String monthYear(int month, int year) {
    if (current == JA) return String(year) + "年" + monthShort(month);
    return String(monthShort(month)) + " " + year;
}

String dateText(int weekDay, int day, int month) {
    if (current == JA) return String(monthShort(month)) + day + "日 (" + weekday(weekDay) + ")";
    char text[32];
    snprintf(text, sizeof(text), "%s %02d %s", weekday(weekDay), day, monthShort(month));
    return text;
}

void load() {
    const String code = Config::getString("lang", CODES[EN]);
    current = EN;
    for (int i = 0; i < COUNT; i++) {
        if (code == CODES[i]) current = Lang(i);
    }
}

void set(Lang lang) {
    current = lang;
    Config::set("lang", String(CODES[lang]));
}

Lang lang() { return current; }

}  // namespace I18n

String cut(const String& text, unsigned size) {
    if (text.length() <= size) return text;
    while (size && (text[size] & 0xC0) == 0x80) size--;
    return text.substring(0, size);
}

void dropLast(String& text) {
    if (text.length()) text = cut(text, text.length() - 1);
}

const char* tr(const char* text) {
    if (I18n::current == I18n::EN || !text || !*text) return text;
    int low = 0, high = I18N_COUNT - 1;  // table triee par le texte anglais
    while (low <= high) {
        const int mid = (low + high) / 2;
        const int order = strcmp(text, I18N_TABLE[mid][0]);
        if (!order) return I18N_TABLE[mid][I18n::current];
        if (order < 0) high = mid - 1;
        else low = mid + 1;
    }
    return text;
}
