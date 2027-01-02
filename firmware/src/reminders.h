// Les alarmes des evenements du calendrier. Les prochaines sont lues sur la carte au menu (jamais pendant une
// application), puis surveillees en memoire par Background, qui sonne par-dessus l'ecran en cours.
#pragma once

#include <Arduino.h>
#include <time.h>

namespace Reminders {

struct Due {
    time_t when;
    char title[44];  // le nom de l'evenement
    char at[6];      // son heure de debut, vide pour un evenement de la journee
};

void invalidate();          // l'agenda a change : relire au prochain tick()
void tick();                // au menu : relit quand il le faut (agenda change, nouveau jour)
bool take(Due& due);        // l'alarme dont l'heure est venue, une seule fois
uint32_t nextDue();         // secondes avant la prochaine (UINT32_MAX : aucune)

}  // namespace Reminders
