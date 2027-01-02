#include "vaultfile.h"

#include <SD.h>
#include <mbedtls/gcm.h>
#include <mbedtls/md.h>
#include <mbedtls/pkcs5.h>

namespace Vault {
namespace {

constexpr size_t HEADER = 25, IV = 12, TAG = 16, MOST_INDEX = 48000, MOST_ENTRY = 1200;

struct Ref {
    uint32_t name, offset, length;
};

uint8_t header[HEADER], key[32];
uint8_t* names = nullptr;  // l'index dechiffre : les noms y restent
size_t namesSize = 0;
uint32_t bodyStart = 0;
String file;
std::vector<Ref> refs;

void clear(void* data, size_t size) {
    volatile uint8_t* at = static_cast<uint8_t*>(data);
    while (size--) *at++ = 0;
}

uint32_t u32(const uint8_t* at) { return at[0] | at[1] << 8 | at[2] << 16 | uint32_t(at[3]) << 24; }

// Dechiffre sur place un bloc « iv + texte + sceau » ; rend la taille du texte, -1 s'il a ete touche
int unseal(uint8_t* block, size_t size, const uint8_t* aad, size_t aadSize, uint8_t*& plain) {
    if (size < IV + TAG) return -1;
    const size_t length = size - IV - TAG;
    plain = block + IV;
    mbedtls_gcm_context gcm;
    mbedtls_gcm_init(&gcm);
    const bool ok = mbedtls_gcm_setkey(&gcm, MBEDTLS_CIPHER_ID_AES, key, 256) == 0 &&
                    mbedtls_gcm_auth_decrypt(&gcm, length, block, IV, aad, aadSize, block + IV + length, TAG, plain,
                                             plain) == 0;
    mbedtls_gcm_free(&gcm);
    return ok ? int(length) : -1;
}

}  // namespace

void wipe(String& text) {
    if (text.length()) clear(const_cast<char*>(text.c_str()), text.length());
    text = "";
}

void Entry::wipe() {
    Vault::wipe(user);
    Vault::wipe(password);
    Vault::wipe(totp);
    Vault::wipe(url);
}

void close() {
    clear(key, sizeof(key));
    if (names) {
        clear(names, namesSize);
        free(names);
        names = nullptr;
    }
    refs.clear();
}

State open(const char* path, const String& passphrase) {
    close();
    File in = SD.open(path, FILE_READ);
    if (!in) return State::Missing;
    uint8_t sizeBytes[4];
    if (in.read(header, HEADER) != int(HEADER) || memcmp(header, "ZVLT\1", 5) || in.read(sizeBytes, 4) != 4) return State::Damaged;
    const uint32_t iterations = u32(header + 5), size = u32(sizeBytes);
    if (size > MOST_INDEX) return State::TooBig;
    if (size < IV + TAG || iterations < 1000 || iterations > 2000000) return State::Damaged;
    namesSize = size;
    names = static_cast<uint8_t*>(malloc(size));
    if (!names) return State::TooBig;
    if (in.read(names, size) != int(size)) {
        close();
        return State::Damaged;
    }
    in.close();

    mbedtls_md_context_t md;
    mbedtls_md_init(&md);
    const bool derived =
        mbedtls_md_setup(&md, mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), 1) == 0 &&
        mbedtls_pkcs5_pbkdf2_hmac(&md, reinterpret_cast<const uint8_t*>(passphrase.c_str()), passphrase.length(),
                                  header + 9, 16, iterations, 32, key) == 0;
    mbedtls_md_free(&md);
    uint8_t* plain;
    const int length = derived ? unseal(names, size, header, HEADER, plain) : -1;
    if (length < 0) {
        close();
        return State::WrongPassphrase;
    }
    for (int at = 0; at < length;) {
        const uint8_t* end = static_cast<const uint8_t*>(memchr(plain + at, 0, length - at));
        if (!end || end + 9 > plain + length) {
            close();
            return State::Damaged;
        }
        refs.push_back({uint32_t(plain + at - names), u32(end + 1), u32(end + 5)});
        at = end + 9 - plain;
    }
    bodyStart = HEADER + 4 + size;
    file = path;
    return State::Open;
}

int count() { return refs.size(); }

const char* name(int index) { return reinterpret_cast<const char*>(names + refs[index].name); }

bool read(int index, Entry& entry) {
    entry.wipe();
    const Ref& ref = refs[index];
    if (ref.length > MOST_ENTRY) return false;
    File in = SD.open(file, FILE_READ);
    uint8_t block[MOST_ENTRY];
    if (!in || !in.seek(bodyStart + ref.offset) || in.read(block, ref.length) != int(ref.length)) return false;
    uint8_t aad[HEADER + 4];
    memcpy(aad, header, HEADER);
    for (int i = 0; i < 4; i++) aad[HEADER + i] = uint32_t(index) >> (8 * i);
    uint8_t* plain;
    const int length = unseal(block, ref.length, aad, sizeof(aad), plain);
    String* const fields[] = {&entry.user, &entry.password, &entry.totp, &entry.url};
    int at = 0, found = 0;
    for (; found < 4 && at < length; found++) {
        const uint8_t* end = static_cast<const uint8_t*>(memchr(plain + at, 0, length - at));
        if (!end) break;
        *fields[found] = reinterpret_cast<const char*>(plain + at);
        at = end + 1 - plain;
    }
    clear(block, sizeof(block));
    return found == 4;
}

String totp(const String& secret, time_t now, int& left) {
    // Un secret seul, ou une adresse otpauth://totp/...?secret=...&digits=...&period=...&algorithm=...
    String base32 = secret;
    int digits = 6, period = 30;
    mbedtls_md_type_t kind = MBEDTLS_MD_SHA1;
    if (secret.startsWith("otpauth://")) {
        auto value = [&](const char* name) {
            int at = secret.indexOf(String("?") + name + "=");
            if (at < 0) at = secret.indexOf(String("&") + name + "=");
            if (at < 0) return String();
            at += strlen(name) + 2;
            const int end = secret.indexOf('&', at);
            return secret.substring(at, end < 0 ? secret.length() : end);
        };
        base32 = value("secret");
        if (value("digits").length()) digits = constrain(value("digits").toInt(), 6, 8);
        if (value("period").length()) period = constrain(value("period").toInt(), 10, 300);
        String algorithm = value("algorithm");
        algorithm.toUpperCase();
        if (algorithm == "SHA256") kind = MBEDTLS_MD_SHA256;
        if (algorithm == "SHA512") kind = MBEDTLS_MD_SHA512;
    } else if (secret.indexOf("://") >= 0) {
        return String();  // steam:// et autres : non pris en charge
    }
    uint8_t bytes[128];
    size_t size = 0;
    uint32_t bits = 0;
    int held = 0;
    for (char c : base32) {
        if (c == ' ' || c == '-' || c == '=' || c == '%') continue;
        const int v = c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' : c >= '2' && c <= '7' ? c - '2' + 26 : -1;
        if (v < 0) return String();
        bits = bits << 5 | v;
        held += 5;
        if (held >= 8 && size < sizeof(bytes)) bytes[size++] = bits >> (held -= 8);
    }
    if (!size) return String();
    uint64_t step = uint64_t(now) / period;
    left = period - uint64_t(now) % period;
    uint8_t message[8], mac[64];
    for (int i = 7; i >= 0; i--, step >>= 8) message[i] = step;
    const mbedtls_md_info_t* info = mbedtls_md_info_from_type(kind);
    const bool ok = mbedtls_md_hmac(info, bytes, size, message, 8, mac) == 0;
    clear(bytes, sizeof(bytes));
    if (!ok) return String();
    const int at = mac[mbedtls_md_get_size(info) - 1] & 15;
    uint32_t number = (mac[at] & 0x7F) << 24 | mac[at + 1] << 16 | mac[at + 2] << 8 | mac[at + 3];
    uint32_t modulo = 1;
    for (int i = 0; i < digits; i++) modulo *= 10;
    String code = String(number % modulo);
    while (int(code.length()) < digits) code = "0" + code;
    return code;
}

}  // namespace Vault
