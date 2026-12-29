// Apres l'USB (lecteur ou clavier) : la pile ne sait pas s'arreter, on rend le
// port au controleur d'origine puis on redemarre.
#pragma once

void restartFromUsb();
// Vrai une fois apres ce redemarrage, donc en sortant d'une appli
bool restartedOnExit();
