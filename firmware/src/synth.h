// Joue un fichier MIDI de la carte SD avec une soundfont.
#pragma once

#include <Arduino.h>

class MidiSynth {
  public:
    static constexpr int RATE = 22050;  // mono

    MidiSynth();
    ~MidiSynth();

    // La soundfont demandee si elle existe, sinon la premiere de /zab/soundfont
    // (chaine vide s'il n'y en a pas)
    static String soundfont(const String& wanted);

    // Renvoie nullptr, ou le message d'erreur a afficher. La soundfont est liberee
    // avec l'objet.
    const char* open(const String& path, const String& font);

    bool render(int16_t* out, int count);  // false a la fin du morceau
    void seek(double seconds);
    double position() const;
    double duration() const;
    int cacheBlocks() const;

  private:
    struct Data;
    Data* d;
};
