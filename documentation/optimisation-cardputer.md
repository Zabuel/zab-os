# Optimiser une application sur le Cardputer ADV

Notes tirées du développement de zab-os. Le Cardputer ADV a un ESP32-S3 à deux cœurs, **sans PSRAM**, un écran de
240 × 135 et un petit haut-parleur. La mémoire vive est la première limite, le temps de calcul la seconde.

## 1. Méthode

- **Mesurer avant de retirer quelque chose.** Chronométrer avec `micros()` en séparant la simulation, le dessin et
  l'envoi à l'écran. Sinon on enlève des effets qui ne coûtaient presque rien.
- **Un banc dans l'application** (touche `B` de Fireworks) : la même scène chargée sous plusieurs réglages, sans
  attente entre les images, résultat à l'écran et sur la carte SD. Une seule installation donne toutes les mesures.
- **D'abord ce qui ne change pas le rendu** (calcul, répartition entre les cœurs), ensuite les concessions visibles
  (moins de particules, moins d'effets, pixels plus gros).
- **Écouter et regarder sur le PC** : refaire le même calcul en Python donne un WAV et une image avant d'installer.
  Cela ne dit rien de la fluidité ni du rendu du petit haut-parleur : à vérifier sur l'appareil.

## 2. Mémoire

- Allouer les gros objets à l'ouverture de l'application avec `new (std::nothrow)` dans un `std::unique_ptr`, et
  afficher un message si cela échoue. La mémoire est rendue en sortant.
- Ce qui compte pour un tampon est le **plus grand bloc libre** (`heap_caps_get_largest_free_block`), pas la
  mémoire libre totale.
- Le Bluetooth rend sa mémoire avec `esp_bt_mem_release` quand l'application n'en a pas besoin (définitif jusqu'au
  redémarrage).
- Le Wi-Fi connecté occupe une part importante de la mémoire : une application qui tient sans Wi-Fi peut ne plus
  tenir avec.
- Les tableaux constants (dessins, textes, sons courts) se déclarent `const` : ils restent en flash.

## 3. Écran

### Éviter le scintillement

Composer l'image dans un `M5Canvas` puis l'envoyer d'un coup (double tampon). Coût d'un plein écran :

| Profondeur | Mémoire | Usage |
|---|---|---|
| 16 bits | 64 800 octets d'un seul bloc | dégradés ; rarement libre avec le Wi-Fi |
| 4 bits (16 couleurs) | 16 200 octets | jeux, pixel art |

- `CardputerWifi::buffered` dessine **directement à l'écran** si le bloc demandé (plus 30 000 octets de marge)
  n'est pas libre : l'image scintille alors.
- **Double tampon par bandes** : un tampon de 240 × 68, 45, 27 ou 17 lignes, et la scène dessinée une fois par
  tranche (voir `fullScreen` dans `cartravel.cpp`, `Picture::compose` dans `fireworks.cpp`). Cela coûte du calcul à
  chaque tranche : préférer le tampon entier quand il tient.
- Avec des bandes, chaque élément doit respecter le décalage (`dx()`, `dy()`), icônes d'en-tête comprises, et le
  hasard du dessin doit être le même d'une tranche à l'autre (graine remise à chaque image).
- Ne pas utiliser les traits anticrénelés (`drawWideLine`) sur une image à palette.

### Dessiner vite

- Pour des centaines de petits points, **écrire directement dans le tampon** (`getBuffer()`) au lieu d'appeler
  `fillRect` ou `drawLine`. En 4 bits : 2 points par octet, le point d'abscisse paire dans les 4 bits de poids fort,
  120 octets par ligne.
- Halo à bas coût : une petite croix dans une version sombre de la couleur, tous les halos d'abord, les points vifs
  ensuite. Pas de mélange de couleurs à calculer.
- Ne redessiner que ce qui change quand le fond est fixe.

## 4. Son

- **Une tâche audio sur l'autre cœur** (`xTaskCreatePinnedToCore(..., PRO_CPU_NUM)`) : le dessin ne la fait pas
  attendre. Lui passer les ordres par une file (`xQueueSend`), l'arrêter par un drapeau et attendre sa fin avant de
  libérer la mémoire.
- Jouer par blocs avec `Speaker.playRaw` et **faire tourner 3 tampons** ; avant de libérer, `Speaker.stop` puis
  attendre `isPlaying`.
- Pas d'`expf`, `sinf` ou `tanhf` à chaque échantillon : recalculer les enveloppes tous les 32 échantillons, lire le
  sinus dans une table, remplacer `tanh` par `x (27 + x²) / (27 + 9x²)`.
- Pour le bruit, un générateur `xorshift` au lieu d'`esp_random()`.
- Le haut-parleur restitue mal les graves : un son réglé sur PC doit être revérifié sur l'appareil.

## 5. Énergie et réseau

- `WiFi.setSleep(false)` pendant les flux : la mise en veille du Wi-Fi les hache.
- `setCpuFrequencyMhz(80)` quand il n'y a rien à calculer (mode `Charge`).
- `esp_light_sleep_start()` pour attendre longtemps (réveil).

## 6. Flash

- La partition de zab-os fait 2 621 440 octets (`0x280000`) et le firmware en occupe environ 2,6 millions : vérifier
  la taille annoncée à chaque compilation.
- Le pixel art décrit en texte (`bomb.h`, `marble.h`, `rope.h`) et les sons calculés coûtent bien moins que des
  images ou des fichiers audio embarqués. Les vrais fichiers vont sur la carte SD.

## État des mesures

Sur l’appareil, Fireworks ramait et est devenu fluide une fois le son déplacé sur l’autre cœur et le dessin écrit
directement dans le tampon : la cause principale était très probablement le son et l’image sur le même cœur. Les
deux changements ont été installés ensemble, sans chiffres avant et après.
