// Les langues de zab-os. Le texte anglais du code sert de cle ; les traductions sont dans
// firmware/i18n/*.txt, rassemblees dans i18n_table.h a la compilation.
//
//   lcd.drawString(tr("Ready"), x, y);
//   static const char* const NAMES[] = {N_("Rain"), N_("Wind")};  // puis tr(NAMES[i]) a l'affichage
#pragma once

#include <Arduino.h>
#include "i18n.h"

#define N_(text) text  // texte a traduire plus tard : repere pour i18n.py

namespace I18n {

String monthYear(int month, int year);             // mois 0 a 11
String dateText(int weekDay, int day, int month);  // jour de la semaine (0 = dimanche), jour, mois

enum Lang { EN, FR, ES, DE, JA, COUNT };
extern const char* const CODES[COUNT];  // "en", "fr"... : ce qui est garde dans la configuration
extern const char* const NAMES[COUNT];  // le nom de chaque langue, dans sa langue

// Abreviations des mois (0 : janvier) et des jours (0 : dimanche) dans la langue choisie
const char* monthShort(int month);
const char* weekday(int day);
void load();  // langue enregistree, anglais sinon (la carte SD doit etre montee)
void set(Lang lang);
Lang lang();

}  // namespace I18n

// Couper un texte accentue sans casser une lettre (UTF-8 : une lettre peut tenir sur plusieurs octets)
void dropLast(String& text);                    // retire la derniere lettre
String cut(const String& text, unsigned size);  // au plus "size" octets, sans lettre entamee

// La traduction, ou le texte lui-meme s'il n'y en a pas : ne pas garder le pointeur au-dela du texte donne
const char* tr(const char* text);
