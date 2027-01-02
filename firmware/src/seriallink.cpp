// Commandes, une par ligne ; toute reponse commence par "ZAB>" :
//   ZAB PING              version en cours (empreinte du firmware)
//   ZAB CAR <s>           enregistre s secondes de Car Travel dans /zab/car-test.wav
//   ZAB LS <dossier>      contenu d'un dossier
//   ZAB GET <fichier>     "SIZE n crc" puis les n octets
//   ZAB PUT <n> <fichier> "GO", puis n octets par blocs, chacun suivi de "ACK"
#include "seriallink.h"
#include "carsound.h"
#include "pilot.h"

#include <Arduino.h>
#include <CardputerWifi.h>
#include <SD.h>
#include <esp_ota_ops.h>
#include <esp_rom_crc.h>
#include <memory>

namespace {

constexpr size_t BLOCK = 1024;

bool safe(const String& path) { return path.startsWith("/") && path.indexOf("..") < 0; }

void reply(const String& text) { Serial.println("ZAB> " + text); }

void list(const String& path) {
    File dir = SD.open(path);
    if (!dir || !dir.isDirectory()) return reply("ERR no such folder");
    for (File file = dir.openNextFile(); file; file = dir.openNextFile()) {
        reply((file.isDirectory() ? "D " : "F ") + String(uint32_t(file.size())) + " " + file.name());
        file.close();
    }
    reply("OK");
}

void get(const String& path) {
    File file = SD.open(path);
    if (!file || file.isDirectory()) return reply("ERR no such file");
    static uint8_t block[BLOCK];
    const uint32_t size = file.size();
    uint32_t crc = 0;
    for (int n; (n = file.read(block, BLOCK)) > 0;) crc = esp_rom_crc32_le(crc, block, n);
    file.seek(0);
    reply("SIZE " + String(size) + " " + String(crc));
    for (int n; (n = file.read(block, BLOCK)) > 0;) {
        for (int sent = 0; sent < n;) {
            const size_t done = Serial.write(block + sent, n - sent);
            if (!done) return;  // le PC n'ecoute plus
            sent += done;
        }
    }
    reply("OK");
}

// Ecrit a cote puis renomme : une coupure ne detruit pas le fichier en place
void put(const String& path, uint32_t size) {
    const String part = path + ".part";
    for (int i = 1; i < int(path.length()); i++) {
        if (path[i] == '/') SD.mkdir(path.substring(0, i));
    }
    File file = SD.open(part, FILE_WRITE);
    if (!file) return reply("ERR cannot write");
    reply("GO");
    static uint8_t block[BLOCK];
    uint32_t done = 0, crc = 0;
    while (done < size) {
        const size_t wanted = min<uint32_t>(BLOCK, size - done);
        if (Serial.readBytes(block, wanted) != wanted || file.write(block, wanted) != wanted) break;
        crc = esp_rom_crc32_le(crc, block, wanted);
        done += wanted;
        reply("ACK");
    }
    file.close();
    if (done != size) {
        SD.remove(part);
        return reply("ERR transfer stopped");
    }
    SD.remove(path);
    if (!SD.rename(part, path)) return reply("ERR cannot rename");
    reply("OK " + String(crc));
}

// Le son calcule par le Cardputer lui-meme, et le pire temps pour 256 mesures
void carTest(int seconds) {
    std::unique_ptr<car::Drive> drive(new (std::nothrow) car::Drive());
    SD.mkdir("/zab");
    File file = SD.open("/zab/car-test.wav", FILE_WRITE);
    if (!drive || !file) return reply("ERR cannot test");
    drive->begin(7);
    drive->demo();
    const uint32_t bytes = seconds * car::RATE * 2;
    const uint32_t header[11] = {0x46464952, 36 + bytes, 0x45564157, 0x20746d66, 16, 0x00010001,
                                 car::RATE,  car::RATE * 2, 0x00100002, 0x61746164, bytes};
    file.write(reinterpret_cast<const uint8_t*>(header), sizeof(header));
    static int16_t block[256];
    uint32_t worst = 0;
    for (uint32_t done = 0; done < bytes / 2; done += 256) {
        const uint32_t start = micros();
        for (int i = 0; i < 256; i++) {
            const int value = int(drive->render() * 26000);  // constrain() est une macro
            block[i] = constrain(value, -32000, 32000);
        }
        worst = max(worst, uint32_t(micros() - start));
        file.write(reinterpret_cast<const uint8_t*>(block), min<uint32_t>(sizeof(block), bytes - done * 2));
        delay(0);
    }
    file.close();
    reply("OK " + String(worst));
}

}  // namespace

namespace SerialLink {

void begin() {
    Serial.setRxBufferSize(4096);
    Serial.begin(115200);
    Serial.setTimeout(3000);
    Serial.setTxTimeoutMs(100);  // sans PC, rien ne doit attendre
}

void poll() {
    if (!Serial.available()) return;
    String line = Serial.readStringUntil('\n');
    line.trim();
    if (!line.startsWith("ZAB ")) return;
    line = line.substring(4);
#if ZAB_CAPTURE
    if (Pilot::handle(line)) return;
#endif
    if (line == "PING") {
        char sha[17];
        esp_ota_get_app_elf_sha256(sha, sizeof(sha));
        return reply(String("PONG ") + sha);
    }
    if (!CardputerWifi::beginSD()) return reply("ERR no SD card");
    if (line.startsWith("CAR ")) return carTest(constrain(line.substring(4).toInt(), 1, 60));
    if (line.startsWith("LS ") && safe(line.substring(3))) return list(line.substring(3));
    if (line.startsWith("GET ") && safe(line.substring(4))) return get(line.substring(4));
    if (line.startsWith("PUT ")) {
        const int space = line.indexOf(' ', 4);
        const long size = line.substring(4, space).toInt();
        const String path = line.substring(space + 1);
        if (space > 0 && size >= 0 && safe(path)) return put(path, size);
    }
    reply("ERR unknown command");
}

}  // namespace SerialLink
