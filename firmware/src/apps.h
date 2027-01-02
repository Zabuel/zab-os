// Une appli = une fonction qui rend la main quand on appuie sur Del ou Esc.
// Pour en ajouter une : son fichier .cpp, sa declaration ici, une ligne dans
// un des tableaux du menu dans main.cpp.
#pragma once

#include <Arduino.h>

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
void runNews();
void runSpiritLevel();
void runSoundMeter();
void runRemote();
void runSoundBox();
void runAlarm();
void runTransfer();
void runWifiSetup();
void setupWifiAtStart();  // au lancement, sans connexion
void runCharge();
void runUsbDrive();
void runKeyboard();
void runAirMouse();
void runQrCode();
void runDice();
void runMinesweeper();
void runHangman();
void runMysteryWord();
void runNumbersLetters();
void runPassBomb();
void runMarbleMaze();
void runTightrope();
void runBricks();
void runEcho();
void runVocalize();
void runReflexDuel();
void runWordRain();
void runMooBox();
void runFireworks();
void runGamepad();
void runShortCut();
void runDaysLeft();
void runRelax();
void runCarTravel();
void runNotepad();
void runCalculator();
void runConverter();
void runMorse();
void runTorch();
void runTaskList();
void runVault();
void runCalendar();
// Cap LoRa (gpsapps.cpp)
void runGps();
void runSpeedometer();
void runGpsTrack();
void runFindBack();
void runGeocaching();
void runZoneAlert();
void runSunClock();
void runRadioAnalyzer();
void runMeshChat();
bool meshChatInstalled();  // un programme attend dans une autre partition
// Modules > BLE (ble.cpp)
void runBleScan();
void runBleRadar();
// Renvoie le nom de l'appli du menu qu'on lui a demande d'ouvrir, sinon nullptr
const char* runAssistant();

// Ce que l'assistant demande a l'appli qu'il ouvre (heure du reveil, son et
// duree de Relax). L'appli le lit puis le vide ; vide depuis le menu.
extern String appArgs;

// Pour les applis qui ont besoin du reseau : PIN puis essai des wifi
// enregistres. Renvoie false (apres un message) si la connexion echoue.
bool ensureWifi();

// Touche W : liste des wifi enregistres, connexion au choisi, qui devient le
// prefere. Les serveurs et flux ouverts doivent etre fermes avant.
void chooseWifi();

// Barres de signal en haut a droite, communes a toutes les applis
// "tint" : tout dans cette couleur (-1 : blanc et gris)
void drawWifiIcon(int32_t tint = -1);
