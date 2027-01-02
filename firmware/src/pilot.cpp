#include "pilot.h"

#if ZAB_CAPTURE
#include <CardputerWifiUI.h>
#include <M5Cardputer.h>

#include "player.h"
#include "screenshot.h"

namespace Pilot {
namespace {

String asked;
bool whereAsked = false;

void reply(const String& text) { Serial.println("ZAB> " + text); }

void shot() {
    if (!Screenshot::enabled()) return reply("ERR screen is private");  // le coffre, la carte pretee au PC
    static lgfx::rgb888_t line[240];
    reply("SHOT " + String(240 * 135 * 3));
    Serial.setTxTimeoutMs(1000);
    for (int y = 0; y < 135; y++) {
        M5Cardputer.Display.readRect(0, y, 240, 1, line);
        const uint8_t* bytes = reinterpret_cast<const uint8_t*>(line);
        for (size_t sent = 0; sent < sizeof(line);) {
            const size_t done = Serial.write(bytes + sent, sizeof(line) - sent);
            if (!done) break;
            sent += done;
        }
    }
    Serial.setTxTimeoutMs(100);
}

bool key(const String& name) {
    CardputerWifi::Keys keys;
    if (name == "enter") keys.enter = true;
    else if (name == "del") keys.del = true;
    else if (name == "tab") keys.tab = true;
    else if (name == "esc") keys.esc = true, keys.word.push_back('`');
    else if (name == "help") keys.word.push_back(CardputerWifi::HELP_KEY);
    else if (name == "options") keys.word.push_back(CardputerWifi::OPTIONS_KEY);
    else if (name == "space") keys.word.push_back(' ');
    else if (name.length() == 1) keys.word.push_back(name[0]);
    else return false;
    CardputerWifi::inject(keys);
    return true;
}

}  // namespace

bool handle(const String& command) {
    if (command == "SHOT") shot();
    else if (command == "REBOOT") {
        reply("OK");
        delay(100);
        ESP.restart();
    } else if (command.startsWith("RUN ")) {
        asked = command.substring(4);
        reply("OK");
    } else if (command.startsWith("KEY ")) {
        reply(key(command.substring(4)) ? "OK" : "ERR unknown key");
    } else if (command.startsWith("HOLD ")) {
        const String held = command.substring(5);
        const bool known = held == "ctrl" || held == "space" || held == "none";
        if (known) CardputerWifi::injectHold(held == "ctrl", held == "space");
        reply(known ? "OK" : "ERR unknown key");
    } else if (command.startsWith("VOLUME ")) {
        Player::volume = constrain(command.substring(7).toInt(), 0, 100);
        M5Cardputer.Speaker.setVolume(Player::volume * 255 / 100);
        reply("OK");
    } else if (command == "WHERE") {
        whereAsked = true;  // reponse donnee par answerWhere(), depuis main.cpp qui seul connait le menu
    } else {
        return false;
    }
    return true;
}

String wanted() {
    const String name = asked;
    asked = "";
    return name;
}

bool whereRequested() {
    const bool asked = whereAsked;
    whereAsked = false;
    return asked;
}

void answerWhere(const String& path) { reply("WHERE " + path); }

}  // namespace Pilot
#endif
