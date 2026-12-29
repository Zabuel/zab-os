// Listes creees sur la carte SD quand elle n'en contient aucune
#pragma once

struct DefaultList {
    const char* name;
    const char* content;
};

const DefaultList DEFAULT_LISTS[] = {
    {"france", R"json([
  {"name": "Chérie FM (Lyon)", "url": "http://streaming.nrjaudio.fm/ougocfrb92oc", "format": "aac"},
  {"name": "FIP", "url": "http://icecast.radiofrance.fr/fip-lofi.aac", "format": "aac"},
  {"name": "France Culture", "url": "http://icecast.radiofrance.fr/franceculture-lofi.aac", "format": "aac"},
  {"name": "France Info", "url": "http://icecast.radiofrance.fr/franceinfo-lofi.aac", "format": "aac"},
  {"name": "France Inter", "url": "http://icecast.radiofrance.fr/franceinter-lofi.aac", "format": "aac"},
  {"name": "France Musique", "url": "http://icecast.radiofrance.fr/francemusique-lofi.aac", "format": "aac"},
  {"name": "Générations 90", "url": "http://generations-90.ice.infomaniak.ch/generations-90.aac", "format": "aac"},
  {"name": "Jazz Radio", "url": "http://jazzradio.ice.infomaniak.ch/jazzradio-high.aac", "format": "aac"},
  {"name": "M Radio", "url": "http://mfm.ice.infomaniak.ch/mfm-64.aac", "format": "aac"},
  {"name": "Mouv'", "url": "http://icecast.radiofrance.fr/mouv-lofi.aac", "format": "aac"},
  {"name": "Nostalgie (Lyon)", "url": "http://streaming.nrjaudio.fm/oun3vzqn5eyc", "format": "aac"},
  {"name": "NRJ (Lyon)", "url": "http://streaming.nrjaudio.fm/ou8v5agk7oiu", "format": "aac"},
  {"name": "Radio Classique", "url": "http://radioclassique.ice.infomaniak.ch/radioclassique-high.aac", "format": "aac"},
  {"name": "Virgin Radio", "url": "http://virginradio.ice.infomaniak.ch/virgin-radio.aac", "format": "aac"},
  {"name": "Voltage", "url": "http://start-voltage.ice.infomaniak.ch/start-voltage-32.aac", "format": "aac"}
]
)json"},
    {"nova", R"json([
  {"name": "Nouvo Nova", "url": "http://nova-nouvo.ice.infomaniak.ch/nova-nouvo-64.aac", "format": "aac"},
  {"name": "Nova Classics", "url": "http://nova-vnt.ice.infomaniak.ch/nova-vnt-64.aac", "format": "aac"},
  {"name": "Nova Dance", "url": "http://nova-dance.ice.infomaniak.ch/nova-dance-64.aac", "format": "aac"},
  {"name": "Nova Hip-Hop", "url": "http://nova-odn.ice.infomaniak.ch/nova-odn-64.aac", "format": "aac"},
  {"name": "Nova La Nuit", "url": "http://nova-ln.ice.infomaniak.ch/nova-ln-64.aac", "format": "aac"},
  {"name": "Nova Reggae", "url": "http://nova-reggae.ice.infomaniak.ch/nova-reggae-64.aac", "format": "aac"},
  {"name": "Nova Soul", "url": "http://nova-soul.ice.infomaniak.ch/nova-soul-64.aac", "format": "aac"}
]
)json"},
};
