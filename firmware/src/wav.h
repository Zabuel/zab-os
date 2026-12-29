// Lecture de l'en-tete d'un fichier WAV (memos et boite a sons).
#pragma once

#include <Arduino.h>
#include <SD.h>

struct Wave {
    uint32_t rate = 0;
    bool stereo = false;
    uint32_t start = 0, size = 0;  // les echantillons dans le fichier
    uint32_t missing = 0;          // octets annonces mais absents : fichier coupe
};

// Seul le PCM 16 bits est lu
bool readWave(File& file, Wave& wave);
