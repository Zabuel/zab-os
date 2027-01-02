#include "gps.h"

#include <math.h>

#ifndef ZAB_CAPTURE
#define ZAB_CAPTURE 0
#endif

namespace Gps {
namespace {

// Cardputer ADV : la sortie du module arrive sur G15, son entree est sur G13
constexpr int RX_PIN = 15, TX_PIN = 13;
constexpr uint32_t BAUD = 115200;
constexpr size_t BUFFER = 2048;  // de quoi absorber un ecran long a dessiner

HardwareSerial port(1);
Fix state;
char line[100];  // une phrase NMEA fait 82 caracteres au plus
int length = 0;
uint32_t heardAt = 0;
bool heard = false;

// Jours depuis le 1er janvier 1970 (calendrier gregorien)
int32_t daysFromCivil(int year, int month, int day) {
    year -= month <= 2;
    const int era = year / 400;
    const int yoe = year - era * 400;
    const int doy = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
    const int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

// "4916.45" et "N" : 49 degres et 16,45 minutes
double coordinate(const char* value, const char* side) {
    const double raw = atof(value);
    const int whole = int(raw / 100);
    const double result = whole + (raw - whole * 100) / 60;
    return *side == 'S' || *side == 'W' ? -result : result;
}

// Position : $xxGGA,heure,lat,N,lon,E,qualite,satellites,hdop,altitude,M,...
void readPosition(char** field, int count) {
    if (count < 10) return;
    state.valid = atoi(field[6]) > 0;
    state.used = atoi(field[7]);
    state.hdop = *field[8] ? atof(field[8]) : 99;
    if (!state.valid) return;
    state.lat = coordinate(field[2], field[3]);
    state.lon = coordinate(field[4], field[5]);
    state.altitude = atof(field[9]);
    state.updates++;
}

// Vitesse et date : $xxRMC,heure,etat,lat,N,lon,E,noeuds,cap,date,...
void readMotion(char** field, int count) {
    if (count < 10) return;
    const bool active = *field[2] == 'A';
    state.speed = active ? atof(field[7]) * 1.852f : 0;
    if (active && *field[8]) state.course = atof(field[8]);
    if (strlen(field[1]) < 6 || strlen(field[9]) != 6) return;
    const long time = atol(field[1]), date = atol(field[9]);  // hhmmss et jjmmaa
    const int year = 2000 + date % 100;
    if (year < 2024 || year > 2079) return;  // le module donne une fausse date avant le premier point
    state.utc = daysFromCivil(year, date / 100 % 100, date / 10000) * 86400UL + time / 10000 * 3600 +
                time / 100 % 100 * 60 + time % 100;
}

// Satellites en vue : $xxGSV,phrases,numero,total, puis (id, elevation, azimut, signal) x 4
void readSats(const char* talker, char** field, int count) {
    if (count < 4) return;
    const char system = talker[0] == 'B' || talker[1] == 'B' ? 'B' : talker[1];  // GB et BD : BeiDou
    if (atoi(field[2]) == 1) {  // premiere phrase : on oublie l'ancienne liste de cette constellation
        int kept = 0;
        for (int i = 0; i < state.inView; i++) {
            if (state.sats[i].system != system) state.sats[kept++] = state.sats[i];
        }
        state.inView = kept;
    }
    for (int i = 4; i + 3 < count && state.inView < MAX_SATS; i += 4) {
        if (!*field[i]) continue;
        const int id = atoi(field[i]);
        bool known = false;  // NMEA 4.1 repete un satellite pour chaque frequence
        for (int k = 0; k < state.inView; k++) known = known || (state.sats[k].system == system && state.sats[k].id == id);
        if (known) continue;
        state.sats[state.inView++] = {system, uint8_t(id), uint8_t(atoi(field[i + 1])), uint16_t(atoi(field[i + 2])),
                                      uint8_t(atoi(field[i + 3]))};
    }
}

// Verifie la somme de controle puis decoupe la phrase en champs, sur place
void readSentence() {
    char* star = strchr(line, '*');
    if (line[0] != '$' || !star) return;
    uint8_t sum = 0;
    for (const char* c = line + 1; c < star; c++) sum ^= *c;
    if (sum != strtol(star + 1, nullptr, 16)) return;
    *star = 0;
    heard = true;
    heardAt = millis();

    char* field[24];
    int count = 0;
    field[count++] = line + 1;
    for (char* c = line + 1; *c && count < 24; c++) {
        if (*c != ',') continue;
        *c = 0;
        field[count++] = c + 1;
    }
    if (strlen(field[0]) != 5) return;
    const char* kind = field[0] + 2;
    if (!strcmp(kind, "GGA")) readPosition(field, count);
    else if (!strcmp(kind, "RMC")) readMotion(field, count);
    else if (!strcmp(kind, "GSV")) readSats(field[0], field, count);
}

#if ZAB_CAPTURE
// Position et ciel factices pour les captures d'ecran (tools/capture_apps.py) : le module n'a pas besoin
// d'etre branche. Paris, en mouvement, six satellites bien repartis
void fake() {
    state.valid = true;
    state.lat = 48.8566;
    state.lon = 2.3522;
    state.altitude = 35;
    state.speed = 42;
    state.course = 90;
    state.hdop = 0.9f;
    state.used = 6;
    state.inView = 6;
    const char systems[] = {'P', 'P', 'P', 'L', 'A', 'B'};
    for (int i = 0; i < 6; i++) {
        state.sats[i] = {systems[i], uint8_t(10 + i), uint8_t(15 + i * 12), uint16_t(i * 60), uint8_t(28 + i * 6)};
    }
    state.utc = 1735689600;  // date arbitraire
    state.updates++;
    heard = true;
    heardAt = millis();
}
#endif

}  // namespace

void begin() {
    state = Fix();
    length = 0;
    heard = false;
    port.setRxBufferSize(BUFFER);
    port.begin(BAUD, SERIAL_8N1, RX_PIN, TX_PIN);
#if ZAB_CAPTURE
    fake();
#endif
}

void update() {
    while (port.available()) {
        const char c = port.read();
        if (c == '$') length = 0;
        if (c == '\r' || c == '\n') {
            line[length] = 0;
            if (length) readSentence();
            length = 0;
        } else if (length < int(sizeof(line)) - 1) {
            line[length++] = c;
        }
    }
#if ZAB_CAPTURE
    if (!alive()) fake();  // garde les donnees factices vivantes si rien de reel n'arrive
#else
    if (!alive()) state.valid = false;  // module retire ou muet
#endif
}

void end() { port.end(); }

bool alive() { return heard && millis() - heardAt < 3000; }

const Fix& fix() { return state; }

double distance(double lat1, double lon1, double lat2, double lon2) {
    constexpr double RADIUS = 6371000, RAD = M_PI / 180;
    const double dLat = (lat2 - lat1) * RAD, dLon = (lon2 - lon1) * RAD;
    const double a = sin(dLat / 2) * sin(dLat / 2) + cos(lat1 * RAD) * cos(lat2 * RAD) * sin(dLon / 2) * sin(dLon / 2);
    return 2 * RADIUS * asin(sqrt(a));
}

double bearing(double lat1, double lon1, double lat2, double lon2) {
    constexpr double RAD = M_PI / 180;
    const double dLon = (lon2 - lon1) * RAD;
    const double y = sin(dLon) * cos(lat2 * RAD);
    const double x = cos(lat1 * RAD) * sin(lat2 * RAD) - sin(lat1 * RAD) * cos(lat2 * RAD) * cos(dLon);
    return fmod(atan2(y, x) / RAD + 360, 360);
}

}  // namespace Gps
