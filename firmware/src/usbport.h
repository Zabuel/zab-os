// Apres le Bluetooth des applis clavier, souris et manette : on redemarre, le port USB rendu au controleur
// d'origine (l'USB, lui, se debranche sans redemarrer : UsbLink::park).
#pragma once

void restartFromUsb();
// Vrai une fois apres ce redemarrage, donc en sortant d'une appli
bool restartedOnExit();
