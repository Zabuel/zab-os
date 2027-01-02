// Liaison avec le serveur du PC : voir pclink.h.
#include "pclink.h"

#include <WiFiUdp.h>
#include <mbedtls/md.h>

#include "storage.h"

namespace PcLink {

String token;
IPAddress server;

namespace {

String hex(const uint8_t* bytes, int count) {
    String out;
    char two[3];
    for (int i = 0; i < count; i++) {
        snprintf(two, sizeof(two), "%02x", bytes[i]);
        out += two;
    }
    return out;
}

}  // namespace

bool loadToken() {
    File secret = SD.open(ZAB_ASSISTANT "/token.txt", FILE_READ);
    token = secret ? secret.readStringUntil('\n') : String();
    if (secret) secret.close();
    token.trim();
    return token.length() >= 16;
}

// HMAC-SHA256 d'un texte, ou d'un fichier si "file" est donne
String sign(const String& text, File* file) {
    mbedtls_md_context_t context;
    mbedtls_md_init(&context);
    mbedtls_md_setup(&context, mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), 1);
    mbedtls_md_hmac_starts(&context, reinterpret_cast<const uint8_t*>(token.c_str()), token.length());
    if (file) {
        uint8_t piece[512];
        int got;
        while ((got = file->read(piece, sizeof(piece))) > 0) mbedtls_md_hmac_update(&context, piece, got);
        file->seek(0);
    } else {
        mbedtls_md_hmac_update(&context, reinterpret_cast<const uint8_t*>(text.c_str()), text.length());
    }
    uint8_t digest[32];
    mbedtls_md_hmac_finish(&context, digest);
    mbedtls_md_free(&context);
    return hex(digest, sizeof(digest));
}

// Cherche le PC par une diffusion, et verifie qu'il connait le code
bool findServer() {
    WiFiUDP udp;
    if (!udp.begin(PORT)) return false;
    const String nonce = String(esp_random(), HEX) + String(esp_random(), HEX);
    const String expected = "ZABAI! " + sign(nonce);
    for (int attempt = 0; attempt < 3; attempt++) {
        udp.beginPacket(WiFi.broadcastIP(), PORT);
        udp.print("ZABAI? " + nonce);
        udp.endPacket();
        const uint32_t start = millis();
        while (millis() - start < 700) {
            if (udp.parsePacket()) {
                char reply[96] = {};
                udp.read(reply, sizeof(reply) - 1);
                if (expected == reply) {
                    server = udp.remoteIP();
                    udp.stop();
                    return true;
                }
            }
            delay(10);
        }
    }
    udp.stop();
    return false;
}

// La carte peut perdre la fin d'un fichier sans le dire : on compare avec la taille annoncee
bool saved(const char* path, int expected) {
    File file = SD.open(path, FILE_READ);
    const bool whole = file && (expected <= 0 || file.size() == size_t(expected));
    if (file) file.close();
    return whole;
}

}  // namespace PcLink
