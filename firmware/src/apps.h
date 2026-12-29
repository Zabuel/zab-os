// Une appli = une fonction qui rend la main quand on appuie sur Del ou Esc.
// Pour en ajouter une : son fichier .cpp, sa declaration ici, une ligne dans
// un des tableaux du menu dans main.cpp.
#pragma once

void runWebRadio();
void runMusicPlayer();
void runTuner();
void runMetronome();
void runVoiceMemo();
void runStopwatch();
void runCountdown();
void runPomodoro();
void runWorldClock();
void runWeather();
void runSpiritLevel();
void runSoundMeter();
void runRemote();
void runSoundBox();
void runAlarm();
void runTransfer();
void runWifiSetup();
void runCharge();
void runUsbDrive();
void runKeyboard();
void runAirMouse();
void runQrCode();
void runDice();
void runGamepad();
void runShortCut();
void runDaysLeft();
void runRelax();
void runCarTravel();
void runNotepad();
void runCalculator();
void runConverter();
void runMorse();
void runAssistant();

// Pour les applis qui ont besoin du reseau : PIN puis essai des wifi
// enregistres. Renvoie false (apres un message) si la connexion echoue.
bool ensureWifi();

// Touche W : liste des wifi enregistres, connexion au choisi, qui devient le
// prefere. Les serveurs et flux ouverts doivent etre fermes avant.
void chooseWifi();

// Barres de signal en haut a droite, communes a toutes les applis
// "tint" : tout dans cette couleur (-1 : blanc et gris)
void drawWifiIcon(int32_t tint = -1);
