#include "synth.h"

#include <SD.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#define TSF_NO_STDIO
#define TSF_IMPLEMENTATION
#include "tsf.h"

#include "browser.h"
#include "midi.h"
#include "storage.h"

namespace {

constexpr size_t MAX_MIDI = 200 * 1024;
constexpr size_t KEEP_FREE = 32 * 1024;  // memoire laissee a l'interface
constexpr int MIN_BLOCKS = 8;

// La soundfont, lue sans tampon de stdio. Les reglages des instruments se lisent
// par tres petits morceaux : quelques blocs en memoire evitent d'aller sans cesse
// sur la carte. Les echantillons (grandes lectures) vont directement au but.
struct Font {
    static constexpr int BLOCK = 1024, BLOCKS = 6;
    int fd = -1;
    uint32_t size = 0, pos = 0, clock = 0;
    uint32_t at[BLOCKS], used[BLOCKS];
    uint8_t* memory = nullptr;

    void dropBlocks() {
        free(memory);
        memory = nullptr;
    }

    bool direct(uint32_t where, void* out, uint32_t count) {
        return lseek(fd, where, SEEK_SET) >= 0 && ::read(fd, out, count) > 0;
    }

    static int read(void* self, void* out, unsigned int count) {
        Font& f = *static_cast<Font*>(self);
        if (f.pos >= f.size) return 0;
        if (!f.memory || count >= BLOCK) {
            const bool ok = f.direct(f.pos, out, count);
            f.pos += count;
            return ok;
        }
        uint8_t* to = static_cast<uint8_t*>(out);
        while (count) {
            const uint32_t start = f.pos - f.pos % BLOCK;
            int slot = 0;
            for (int i = 0; i < BLOCKS; i++) {
                if (f.at[i] == start) {
                    slot = i;
                    break;
                }
                if (f.used[i] < f.used[slot]) slot = i;
            }
            if (f.at[slot] != start) {
                if (!f.direct(start, f.memory + slot * BLOCK, BLOCK)) return 0;
                f.at[slot] = start;
            }
            f.used[slot] = ++f.clock;
            const uint32_t n = min(count, BLOCK - f.pos % BLOCK);
            memcpy(to, f.memory + slot * BLOCK + f.pos % BLOCK, n);
            to += n;
            f.pos += n;
            count -= n;
        }
        return 1;
    }
    static int tell(void* self) { return static_cast<Font*>(self)->pos; }
    static int length(void* self) { return static_cast<Font*>(self)->size; }
    static int skip(void* self, unsigned int count) {
        static_cast<Font*>(self)->pos += count;
        return 1;
    }
    static int seek(void* self, unsigned int pos) {
        static_cast<Font*>(self)->pos = pos;
        return 1;
    }
    static int close(void*) { return 1; }  // ferme par ~Data
};

}  // namespace

struct MidiSynth::Data {
    Font font;
    tsf* synth = nullptr;
    uint8_t* midi = nullptr;
    MidiPlayer player;
    int blocks = 0;

    ~Data() {
        if (synth) tsf_close(synth);
        if (font.fd >= 0) ::close(font.fd);
        font.dropBlocks();
        free(midi);
    }
};

MidiSynth::MidiSynth() : d(new (std::nothrow) Data()) {}
MidiSynth::~MidiSynth() { delete d; }

String MidiSynth::soundfont(const String& wanted) {
    if (wanted.length() && SD.exists(wanted)) return wanted;
    const std::vector<String> fonts = listFiles(ZAB_SOUNDFONT, ".sf2");
    return fonts.empty() ? String() : joinPath(ZAB_SOUNDFONT, fonts[0]);
}

const char* MidiSynth::open(const String& path, const String& font) {
    if (!d) return "Not enough memory";
    File file = SD.open(path, FILE_READ);
    if (!file) return "Cannot read this file";
    const size_t size = file.size();
    if (!size || size > MAX_MIDI) return "MIDI file too large";
    d->midi = static_cast<uint8_t*>(malloc(size));
    if (!d->midi) return "Not enough memory";
    if (file.read(d->midi, size) != size) return "Cannot read this file";
    file.close();

    const String fontPath = soundfont(font);
    if (fontPath.isEmpty()) return "No soundfont";
    d->font.fd = ::open((String("/sd") + fontPath).c_str(), O_RDONLY);
    struct stat info;
    if (d->font.fd < 0 || fstat(d->font.fd, &info)) return "Cannot read the soundfont";
    d->font.size = info.st_size;
    d->font.memory = static_cast<uint8_t*>(malloc(Font::BLOCK * Font::BLOCKS));
    memset(d->font.at, 0xFF, sizeof(d->font.at));
    memset(d->font.used, 0, sizeof(d->font.used));

    tsf_stream stream = {&d->font,   Font::read, Font::tell,  Font::skip,
                         Font::seek, Font::close, Font::length};
    d->synth = tsf_load(&stream);
    if (!d->synth) return "Bad soundfont";
    tsf_set_output(d->synth, TSF_MONO, RATE, -8);
    if (!d->player.open(d->midi, size, d->synth, RATE)) return "Not a MIDI file";
    d->font.dropBlocks();  // les instruments du morceau sont charges

    // Le reste de la memoire sert de cache aux echantillons
    const size_t free = ESP.getFreeHeap();
    const int wanted = free > KEEP_FREE ? (free - KEEP_FREE) / (TSF_BUFFSIZE * sizeof(short) + 16) : 0;
    d->blocks = tsf_alloc_cache(d->synth, wanted);
    if (d->blocks < MIN_BLOCKS) return "Not enough memory";
    return nullptr;
}

bool MidiSynth::render(int16_t* out, int count) { return d->player.render(out, count); }
void MidiSynth::seek(double seconds) { d->player.seek(seconds); }
double MidiSynth::position() const { return d->player.position(); }
double MidiSynth::duration() const { return d->player.duration(); }
int MidiSynth::cacheBlocks() const { return d->blocks; }
