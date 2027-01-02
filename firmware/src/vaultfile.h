// Le coffre de mots de passe de la carte (/zab/vault/vault.zvault), fabrique sur le PC par tools/vault_import.py
// (le format y est decrit). Seuls les noms restent en memoire une fois ouvert ; un identifiant et son mot de
// passe ne sont dechiffres qu'au moment de s'en servir.
#pragma once
#include <Arduino.h>
#include <vector>

namespace Vault {

struct Entry {
    String user, password, totp, url;
    ~Entry() { wipe(); }
    void wipe();
};

enum class State { Open, Missing, Damaged, TooBig, WrongPassphrase };

// Long (quelques secondes) : la cle est tiree de la phrase secrete
State open(const char* path, const String& passphrase);
void close();  // efface la cle et les noms

int count();
const char* name(int index);
bool read(int index, Entry& entry);

// Code a usage unique du moment ; vide si le secret n'est pas lisible. "left" : secondes restantes
String totp(const String& secret, time_t now, int& left);

// Efface le contenu d'une chaine avant de la rendre
void wipe(String& text);

}  // namespace Vault
