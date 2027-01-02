// Icones des applis pour le menu : dessinees dans un carre de 48 pixels de cote
// centre sur (x, y). "ink" est la couleur du trait, "paper" celle du fond.
#pragma once

#include <M5Cardputer.h>

using Icon = void (*)(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);

void calendarIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void radioIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void assistantIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void musicIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void tunerIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void metronomeIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void memoIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void stopwatchIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void countdownIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void pomodoroIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void globeIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void weatherIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void newsIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void taskListIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void organizerFolderIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void brainFolderIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void actionFolderIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void partyFolderIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void vaultIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void torchIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void levelIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void meterIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void remoteIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void soundboxIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void alarmIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void transferIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void wifiIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void chargeIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void usbIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void wallpaperIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void languageIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void carIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void relaxIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void relaxFolderIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void fireworksIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void daysIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void shortcutIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void pcFolderIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void gamepadIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void diceIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void gameFolderIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void qrIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void mouseIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void keyboardIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void notepadIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void calculatorIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void converterIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void morseIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);

// Dossiers du menu
void audioFolderIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void playerFolderIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void audioToolsFolderIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void funFolderIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void guitarFolderIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void toolsFolderIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void clockFolderIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void settingsFolderIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void serviceFolderIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void mooIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void bombIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void mazeIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void ropeIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void bricksIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void echoIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void vocalizeIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void duelIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void rainIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
// Modules et Cap LoRa
void gpsIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void speedometerIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void trackIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void findIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void treasureIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void zoneIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void sunIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void modulesFolderIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void loraFolderIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void analyzerIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void meshChatIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void mineIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void hangmanIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void mysteryIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void lettersIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
// Modules > BLE
void bleFolderIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void bleScanIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
void bleRadarIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper);
