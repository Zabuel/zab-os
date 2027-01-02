#include "lora.h"

#include <M5Cardputer.h>
#include <SPI.h>
#include <math.h>
#include <utility/PI4IOE5V6408_Class.hpp>

#ifndef ZAB_CAPTURE
#define ZAB_CAPTURE 0
#endif

namespace Lora {
namespace {

constexpr int NSS = 5, RST = 3, BUSY = 6, SCK_PIN = 40, MISO_PIN = 39, MOSI_PIN = 14;

// L'expanseur du Cap : sa sortie P0 relie l'antenne a la radio
m5::PI4IOE5V6408_Class antenna(0x43, 400000, &m5::In_I2C);

// La puce leve BUSY tant qu'elle travaille
bool ready() {
    const uint32_t from = millis();
    while (digitalRead(BUSY)) {
        if (millis() - from > 30) return false;
    }
    return true;
}

// Une commande du SX1262 ; "in" recoit un octet pour chaque octet envoye
void command(const uint8_t* out, size_t size, uint8_t* in = nullptr) {
    ready();
    SPI.beginTransaction(SPISettings(16000000, MSBFIRST, SPI_MODE0));
    digitalWrite(NSS, LOW);
    for (size_t i = 0; i < size; i++) {
        const uint8_t got = SPI.transfer(out[i]);
        if (in) in[i] = got;
    }
    digitalWrite(NSS, HIGH);
    SPI.endTransaction();
}

void send(std::initializer_list<uint8_t> out) { command(out.begin(), out.size()); }

}  // namespace

bool begin() {
#if ZAB_CAPTURE
    return true;  // capture : le module n'a pas besoin d'etre branche (voir measure() plus bas)
#endif
    // Sur le Cardputer d'origine, ces broches sont celles du clavier
    if (M5.getBoard() != m5::board_t::board_M5CardputerADV) return false;
    pinMode(NSS, OUTPUT);
    digitalWrite(NSS, HIGH);
    pinMode(BUSY, INPUT);
    pinMode(RST, OUTPUT);
    SPI.begin(SCK_PIN, MISO_PIN, MOSI_PIN);  // sans effet si la carte SD l'a deja ouvert
    antenna.begin();
    antenna.setDirection(0, true);
    antenna.setHighImpedance(0, false);
    antenna.digitalWrite(0, true);

    digitalWrite(RST, LOW);
    delay(2);
    digitalWrite(RST, HIGH);
    delay(5);
    if (!ready()) return false;
    send({0x80, 0x00});  // veille sur l'oscillateur interne
    // Le registre du mot de synchronisation vaut 0x14 apres un reset : la puce repond
    const uint8_t ask[] = {0x1D, 0x07, 0x40, 0x00, 0x00};
    uint8_t got[sizeof(ask)] = {};
    command(ask, sizeof(ask), got);
    if (got[4] != 0x14) return false;

    send({0x96, 0x00});                    // regulateur lineaire
    send({0x97, 0x06, 0x00, 0x01, 0x40});  // quartz compense en 3,0 V, 5 ms pour demarrer
    send({0x07, 0x00, 0x00});              // efface les erreurs d'avant le quartz
    send({0x89, 0x7F});                    // etalonnage complet
    delay(5);
    send({0x98, 0xD7, 0xDB});              // rejection d'image entre 863 et 870 MHz
    send({0x9D, 0x01});                    // DIO2 pilote le commutateur d'antenne
    send({0x8A, 0x00});                    // mode FSK : sa largeur d'ecoute se choisit librement
    // 50 kbit/s, sans filtre, ecoute sur 58,6 kHz (le pas du balayage), deviation 12,5 kHz
    send({0x8B, 0x00, 0x50, 0x00, 0x00, 0x0C, 0x00, 0x33, 0x33});
    send({0x0D, 0x08, 0xAC, 0x96});        // gain de reception renforce
    return true;
}

uint8_t measure(float mhz) {
#if ZAB_CAPTURE
    // Une courbe factice mais vivante : un pic autour de 868 MHz, du bruit ailleurs
    return uint8_t(constrain(70 - 40 * expf(-powf(mhz - 868, 2) / 8) + (int(mhz * 37) % 5), 5, 99));
#endif
    const uint32_t word = uint32_t(double(mhz) * 1e6 * (1 << 25) / 32e6);
    send({0x80, 0x01});  // veille sur le quartz : on change de frequence hors reception
    send({0x86, uint8_t(word >> 24), uint8_t(word >> 16), uint8_t(word >> 8), uint8_t(word)});
    send({0x82, 0xFF, 0xFF, 0xFF});  // ecoute
    ready();
    delayMicroseconds(250);  // le temps que la mesure se pose
    const uint8_t ask[] = {0x15, 0x00, 0x00};
    uint8_t got[sizeof(ask)] = {};
    command(ask, sizeof(ask), got);
    return got[2] / 2;
}

void end() {
#if ZAB_CAPTURE
    return;  // rien n'a ete vraiment demarre par begin()
#endif
    send({0x80, 0x00});
    send({0x84, 0x00});  // sommeil
    antenna.digitalWrite(0, false);
}

}  // namespace Lora
