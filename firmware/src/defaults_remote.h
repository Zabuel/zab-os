// Telecommandes ecrites sur la carte quand /zab/remote est vide. Copie des
// fichiers de zab-os/remotes.
#pragma once

static const char REMOTE_TCL[] = R"JSON({
  "name": "TCL",
  "protocol": "rca",
  "address": "0F",
  "keys": {
    "power": "54",
    "mute": "FC",
    "vol_up": "F4",
    "vol_down": "74",
    "ch_next": "B4",
    "ch_prev": "34",
    "play_pause": "A8",
    "ok": "2F",
    "0": "0C",
    "1": "8C",
    "2": "4C",
    "3": "CC",
    "4": "2C",
    "5": "AC",
    "6": "6C",
    "7": "EC",
    "8": "1C",
    "9": "9C"
  }
}
)JSON";

static const char REMOTE_TCL_ROKU[] = R"JSON({
  "name": "TCL Roku",
  "protocol": "nec",
  "address": "EAC7",
  "keys": {
    "power": "17E8",
    "mute": "20DF",
    "vol_up": "0FF0",
    "vol_down": "10EF",
    "ch_next": "19E6",
    "ch_prev": "33CC",
    "play_pause": "4CB3",
    "ok": "2AD5"
  }
}
)JSON";
