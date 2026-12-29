// Lecture d'un fichier MIDI avec le synthetiseur tsf.h. Code sans Arduino : il se
// teste aussi sur PC. A inclure apres tsf.h.
#pragma once

#include <stdint.h>
#include <string.h>

class MidiPlayer {
  public:
    static constexpr int MAX_TRACKS = 32;
    static constexpr int MAX_VOICES = 24;

    // "data" doit rester valide tant qu'on joue
    bool open(const uint8_t* data, uint32_t size, tsf* synth, int rate) {
        _data = data;
        _synth = synth;
        _rate = rate;
        if (size < 14 || memcmp(data, "MThd", 4)) return false;
        const uint32_t headerEnd = 8 + be32(data + 4);
        _division = data[12] << 8 | data[13];
        if (!_division || headerEnd < 14) return false;
        _count = 0;
        for (uint32_t at = headerEnd; at + 8 <= size && _count < MAX_TRACKS;) {
            uint32_t length = be32(data + at + 4);
            if (length > size - at - 8) length = size - at - 8;  // fichier tronque
            if (!memcmp(data + at, "MTrk", 4)) {
                _tracks[_count].start = at + 8;
                _tracks[_count++].end = at + 8 + length;
            }
            at += 8 + length;
        }
        if (!_count) return false;
        preload();
        rewind();
        return true;
    }

    double duration() const { return _duration; }
    double position() const { return double(_samples) / _rate; }

    void rewind() {
        restart();
        _samples = 0;
        tsf_reset(_synth);
        for (int c = 0; c < 16; c++) {
            tsf_channel_set_bank(_synth, c, 0);
            tsf_channel_set_presetnumber(_synth, c, 0, c == 9);
            tsf_channel_midi_control(_synth, c, 121, 0);
            tsf_channel_set_pitchwheel(_synth, c, 8192);
            tsf_channel_set_tuning(_synth, c, 0);
        }
        memset(_pedal, 0, sizeof(_pedal));
        memset(_held, 0, sizeof(_held));
        _pending = next(_event);
    }

    // Avance sans jouer : les reglages sont appliques, les notes ignorees
    void seek(double seconds) {
        if (seconds < 0) seconds = 0;
        rewind();
        while (_pending && _event.time < seconds) {
            apply(_event, false);
            _pending = next(_event);
        }
        _samples = uint64_t(seconds * _rate);
    }

    // Remplit "out" (mono) ; renvoie false a la fin du morceau
    bool render(int16_t* out, int count) {
        while (count > 0) {
            int step = count;
            while (_pending) {
                const int64_t wait = int64_t(_event.time * _rate) - int64_t(_samples);
                if (wait > 0) {
                    if (wait < step) step = int(wait);
                    break;
                }
                apply(_event, true);
                _pending = next(_event);
            }
            tsf_render_short_fast(_synth, out, step, 0);
            out += step;
            count -= step;
            _samples += step;
        }
        // Les dernieres notes ont deux secondes pour s'eteindre
        return _pending ||
               (position() < _duration + 2 && (position() < _duration || tsf_active_voice_count(_synth)));
    }

  private:
    struct Track {
        uint32_t start, end, at, tick;
        uint8_t status;
        bool done;
    };

    struct Event {
        double time;
        uint8_t status, a, b;
    };

    static uint32_t be32(const uint8_t* p) {
        return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3];
    }

    uint8_t byte(Track& t) {
        if (t.at >= t.end) {
            t.done = true;
            return 0;
        }
        return _data[t.at++];
    }

    uint32_t varlen(Track& t) {
        uint32_t value = 0;
        for (int i = 0; i < 4; i++) {
            const uint8_t b = byte(t);
            value = value << 7 | (b & 0x7F);
            if (!(b & 0x80)) break;
        }
        return value;
    }

    void restart() {
        for (int i = 0; i < _count; i++) {
            Track& t = _tracks[i];
            t.at = t.start;
            t.status = 0;
            t.done = false;
            t.tick = varlen(t);
        }
        _tick = 0;
        _time = 0;
        _tempo = 500000;
    }

    double secondsPerTick() const {
        if (_division & 0x8000) {  // base de temps SMPTE
            const int frames = 256 - (_division >> 8);
            return 1.0 / (frames * (_division & 0xFF ? _division & 0xFF : 1));
        }
        return _tempo / 1e6 / _division;
    }

    // Evenement de canal suivant, toutes pistes confondues ; le tempo est suivi ici
    bool next(Event& event) {
        while (true) {
            Track* t = nullptr;
            for (int i = 0; i < _count; i++) {
                if (!_tracks[i].done && (!t || _tracks[i].tick < t->tick)) t = &_tracks[i];
            }
            if (!t) return false;
            _time += (t->tick - _tick) * secondsPerTick();
            _tick = t->tick;

            uint8_t status = byte(*t);
            bool found = false;
            if (status == 0xFF) {
                const uint8_t type = byte(*t);
                const uint32_t length = varlen(*t);
                if (type == 0x51 && length == 3) {
                    const uint32_t high = byte(*t), middle = byte(*t);
                    _tempo = high << 16 | middle << 8 | byte(*t);
                } else {
                    t->at += length;
                    if (type == 0x2F) t->done = true;
                }
            } else if (status == 0xF0 || status == 0xF7) {
                t->at += varlen(*t);
            } else {
                if (status & 0x80) {
                    t->status = status;
                    event.a = byte(*t);
                } else {  // statut repris de l'evenement precedent
                    event.a = status;
                    status = t->status;
                }
                const uint8_t kind = status & 0xF0;
                if (kind < 0x80 || kind == 0xF0) {
                    t->done = true;  // piste illisible
                } else {
                    event.b = kind == 0xC0 || kind == 0xD0 ? 0 : byte(*t);
                    event.status = status;
                    event.time = _time;
                    found = !t->done;
                }
            }
            if (!t->done) {
                if (t->at >= t->end) {
                    t->done = true;
                } else {
                    t->tick += varlen(*t);
                }
            }
            if (found) return true;
        }
    }

    void release(int channel) {
        for (int key = 0; key < 128; key++) {
            if (_held[channel][key / 8] & (1 << key % 8)) tsf_channel_note_off(_synth, channel, key);
        }
        memset(_held[channel], 0, sizeof(_held[channel]));
    }

    void apply(const Event& e, bool notes) {
        const int channel = e.status & 0x0F;
        const int a = e.a & 0x7F, b = e.b & 0x7F;
        switch (e.status & 0xF0) {
            case 0x90:
                if (b) {
                    if (!notes) return;
                    _held[channel][a / 8] &= ~(1 << a % 8);
                    tsf_channel_note_on(_synth, channel, a, b / 127.0f);
                    tsf_limit_voices(_synth, MAX_VOICES);
                    return;
                }
                // fallthrough : velocite nulle, fin de note
            case 0x80:
                if (_pedal[channel]) {
                    _held[channel][a / 8] |= 1 << a % 8;
                } else {
                    tsf_channel_note_off(_synth, channel, a);
                }
                return;
            case 0xB0:
                if (a == 64) {
                    _pedal[channel] = b >= 64;
                    if (!_pedal[channel]) release(channel);
                } else {
                    tsf_channel_midi_control(_synth, channel, a, b);
                }
                return;
            case 0xC0:
                tsf_channel_set_presetnumber(_synth, channel, a, channel == 9);
                return;
            case 0xE0:
                tsf_channel_set_pitchwheel(_synth, channel, b << 7 | a);
                return;
        }
    }

    // Parcourt le morceau pour sa duree, et charge d'avance les instruments joues :
    // les lire en cours de route couperait le son
    void preload() {
        restart();
        int program[16] = {0}, bank[16] = {0};
        Event e;
        while (next(e)) {
            const int c = e.status & 0x0F;
            if ((e.status & 0xF0) == 0xC0) program[c] = e.a & 0x7F;
            if ((e.status & 0xF0) == 0xB0 && e.a == 0) bank[c] = e.b & 0x7F;
            if ((e.status & 0xF0) == 0x90 && e.b) {
                tsf_channel_set_bank(_synth, c, bank[c]);
                if (tsf_channel_set_presetnumber(_synth, c, program[c], c == 9)) {
                    tsf_get_presetname(_synth, tsf_channel_get_preset_index(_synth, c));
                }
            }
        }
        _duration = _time;
    }

    const uint8_t* _data = nullptr;
    tsf* _synth = nullptr;
    int _rate = 22050;
    uint16_t _division = 0;
    Track _tracks[MAX_TRACKS];
    int _count = 0;
    uint32_t _tick = 0, _tempo = 500000;
    double _time = 0, _duration = 0;
    uint64_t _samples = 0;
    Event _event = {};
    bool _pending = false;
    bool _pedal[16] = {false};
    uint8_t _held[16][16] = {{0}};
};
