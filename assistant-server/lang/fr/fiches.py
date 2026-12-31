import re

ABOUT = 'Mode d\'emploi : comment fonctionne la boîte à sons, comment ajouter des histoires.'
ASKS = re.compile(
    r"(?:comment (?:est-ce que )?(?:fonctionne(?:nt)?|marche(?:nt)?|(?:on |je |puis-je )?(?:utiliser?|utilise-t-on|se sert(?:-on)? (?=d)|"
    r"me sers(?:-je)? (?=d))|(?:on |je |puis-je )?(?:personnaliser?|ajouter?|ajoute|changer?|change|modifier?|modifie))"
    r"|à quoi sert|explique[sz]?(?:[- ]moi)?|de quoi a besoin|(?:de )?quels fichiers (?:a besoin |faut-il (?:pour )?|pour ))"
    r"\s*(.+?)(?: (?:fonctionne|marche))?\W*$")
BEFORE, AFTER = r"(?<![\w-])", r"(?=\s*$)"
APP = re.compile(r"\b(appli|application|app|jeu)\b")
GENERIC = re.compile(r"voiture|souris|niveau|écho|musique|météo|clavier|dés|transfert|charge|réflexes|bombe|notes|fond")
MORE = [('Language', r'choix de la langue|changement de langue'),
        ('Wallpaper', r"fonds? d'écran|wallpaper|papier peint"),
        ('Assistant', r"assistant|pixel"),
        ('Stories', r'histoires?(?: du soir)?')]
CARDS = {
    'Web Radio': "La web radio joue des radios sur internet. Ses listes sont les fichiers zab-radio-nom.json du dossier /zab/radio de la carte. Pour en ajouter une, copie un fichier et mets pour chaque station son nom et son adresse en http, 64 kilobits au maximum.",
    'Music Player': "Le lecteur de musique lit les MP3, FLAC et MIDI du dossier de la carte que tu choisis avec L. Copie simplement tes morceaux sur la carte. Pour les MIDI, ajoute une banque de sons sf2 d'environ 3 mégas dans /zab/soundfont.",
    'Voice Memo': "Le dictaphone enregistre avec R, et L ouvre la liste pour écouter ou supprimer. Aucun fichier à préparer : les mémos sont des WAV rangés dans /zab/notes.",
    'Sound Meter': "Le sonomètre montre le niveau sonore du micro, avec le minimum et le maximum. Les flèches haut et bas règlent le gain, gauche et droite l'étalonnage. Aucun fichier à préparer.",
    'Morse': "Tape un message puis Entrée : il est joué en morse, avec le son, la LED et l'écran. Gauche et droite règlent la vitesse. Aucun fichier à préparer.",
    'Sound Box': "La boîte à sons joue un son par touche. Elle lit les WAV 16 bits du dossier /zab/soundbox. Le début du nom donne la touche : « a - Sirène.wav » pour la touche A, ou « space - Klaxon.wav » pour la barre d'espace. Remplace ou ajoute les tiens.",
    'Moo Box': "La boîte à meuh crie quand tu la pivotes d'un quart de tour. Elle lit cow.wav, duck.wav et pig.wav dans /zab/moobox. Remplace-les par tes sons, en WAV 16 bits, mono de préférence, avec les mêmes noms.",
    'Guitar Tuner': "L'accordeur écoute le micro et affiche la note jouée, trop basse, juste ou trop haute. Joue une corde à la fois. Aucun fichier à préparer.",
    'Metronome': "Le métronome bat de 30 à 260 battements par minute : gauche et droite règlent le tempo, P met en pause. Aucun fichier à préparer.",
    'Relax': "Relax calcule des sons calmes : pluie, orage, vagues, vent, feu de camp et bruits blancs. Gauche et droite changent de son, T règle l'arrêt automatique. Aucun fichier à préparer.",
    'Car Travel': "C'est un trajet en voiture à écouter, tiré au hasard. Les sons d'ambiance sont les WAV du dossier /zab/car : sans eux, ils manquent simplement. Tu peux les remplacer en gardant les mêmes noms. Tes trajets enregistrés vont dans /zab/car/trips.",
    'Fireworks': "Un feu d'artifice au-dessus de la ville, calculé par le Cardputer. Espace lance une fusée et J les jets. Aucun fichier à préparer.",
    'Spirit Level': "Le niveau à bulle : la bulle monte du côté le plus haut. Entrée prend la position actuelle comme référence. Aucun fichier à préparer.",
    'TV Remote': "La télécommande pilote la télé en infrarouge. Chaque télé est un fichier json dans /zab/remote, deux modèles TCL sont créés tout seuls. Pour la tienne, copie un fichier et change le nom, le protocole rca ou nec, l'adresse et les codes des touches.",
    'Keyboard': "Le Cardputer devient le clavier d'un PC ou d'un téléphone, en USB ou en Bluetooth sous le nom ZAB Input. Fn et L changent la disposition. Aucun fichier à préparer.",
    'Air Mouse': "La souris fonctionne en USB ou en Bluetooth : on penche le Cardputer pour déplacer le pointeur, ou elle bouge seule pour garder le PC actif. M change de mode. Aucun fichier à préparer.",
    'ShortCut': "Des raccourcis pour le PC, en USB ou en Bluetooth : lecture, volume, micro, verrouillage, capture et diapos. Aucun fichier à préparer.",
    'Gamepad': "Le Cardputer devient une manette, en USB ou en Bluetooth, et l'incliner bouge le stick. Certains jeux demandent une correspondance, avec Steam par exemple. Aucun fichier à préparer.",
    'QR Code': "Il affiche un QR code pour un texte, un lien ou un wifi enregistré, après le code PIN. Aucun fichier à préparer : les derniers textes sont gardés dans /zab/config.",
    'Notepad': "Le bloc-notes garde des notes en texte dans /zab/notepad. N en crée une. Tu peux aussi les écrire sur le PC et les copier dans ce dossier, en fichiers txt.",
    'Calculator': "La calculatrice résout le calcul tapé, avec parenthèses, puissances et racines. Aucun fichier à préparer.",
    'Converter': "Le convertisseur traite longueurs, masses, températures, monnaies et plus. Les taux de change sont pris sur internet par le wifi, R les actualise. Aucun fichier à préparer.",
    'Dice': "De 1 à 6 dés : haut et bas pour le nombre, Entrée ou Espace pour lancer. Aucun fichier à préparer.",
    'PassBomb': "Une mèche de durée secrète brûle : on se passe le Cardputer, celui qui le tient à l'explosion a perdu. Fn et Opt règlent la durée. Pour l'explosion, elle utilise les sons de /zab/soundbox s'ils y sont.",
    'Marble Maze': "Incline le Cardputer pour mener la bille à la case en damier sans tomber dans les trous. Si la Sound Box a le son « Magic » dans /zab/soundbox, il sonne à l'arrivée.",
    'Tightrope': "Incline à gauche ou à droite pour garder le funambule debout malgré le vent. Si le son « Sad trombone » est dans /zab/soundbox, il accompagne la chute.",
    'Brick Breaker': "Casse-briques en dix niveaux : flèches, Ctrl, Espace ou inclinaison pour la raquette, avec des bonus qui tombent. Aucun fichier à préparer.",
    'Echo': "Répète la suite de couleurs ou de lettres qui s'allonge. Aucun fichier à préparer.",
    'Vocalize': "Écoute des notes puis chante-les : tu reçois une note sur 20. Aucun fichier à préparer.",
    'Reflex Duel': "Deux joueurs, sur Ctrl et Espace : le premier au signal marque, un départ trop tôt donne le point à l'autre. Aucun fichier à préparer.",
    'Word Rain': "Des mots tombent : tape-les avant qu'ils touchent le sol. Trois vitesses, aucun fichier à préparer.",
    'Alarm': "Règle l'heure puis Entrée arme le réveil. Laisse le Cardputer allumé dans cette application. Il prend l'heure sur internet. Aucun fichier à préparer.",
    'Countdown': "Le minuteur : les flèches règlent la durée, Entrée démarre et l'alarme sonne à la fin. Aucun fichier à préparer.",
    'Stopwatch': "Le chronomètre : Entrée démarre et arrête, Espace note un temps, L les affiche. Aucun fichier à préparer.",
    'Pomodoro': "Des séances de travail de 50, 25, 10 ou 5 minutes avec les touches 1 à 4, puis Entrée. Aucun fichier à préparer.",
    'World Clock': "L'heure dans le monde : gauche et droite changent de pays, haut et bas de continent. Il lui faut le wifi. Aucun fichier à préparer.",
    'Days Left': "Le compte des jours avant tes événements : L ouvre la liste, N en ajoute un. Ils sont gardés dans /zab/config/zab-days.json.",
    'Calendar': "Le calendrier montre le mois et les évènements, gardés dans /zab/config/zab-calendar.json. Tu peux me les dicter, ou synchroniser Google Agenda.",
    'Language': "Language, dans le menu System, choisit la langue de zab-os et la mienne : français, anglais, espagnol, allemand ou japonais.",
    'Wallpaper': "Wallpaper, dans le menu System, choisit le fond derrière les tuiles : gauche et droite pour voir, Entrée pour garder. Les fonds sont intégrés, il n'y a pas de fichier à ajouter.",
    'Wi-Fi Setup': "Wi-Fi Setup enregistre tes réseaux, protégés par un code PIN. Il range tout dans /zab/config : ne modifie pas ce fichier à la main.",
    'Wi-Fi Transfer': "Le transfert affiche une adresse et un code : ouvre-la dans un navigateur du même réseau, identifiant zab, pour envoyer ou récupérer les fichiers de la carte.",
    'USB Drive': "USB Drive montre la carte SD au PC comme une clé USB, pour copier tes fichiers. Éjecte le lecteur avant de quitter.",
    'Charge': "Le mode charge coupe le wifi et éteint l'écran pour recharger plus vite. Branche le câble, interrupteur sur ON.",
    'Weather': "La météo montre le temps d'aujourd'hui et des trois jours suivants. Il lui faut le wifi. S ajoute une ville, gardée dans /zab/config.",
    'Assistant': "Je fonctionne avec le serveur sur ton PC : lance start.bat dans assistant-server, sur le même réseau. Maintiens R pour me parler. Sur la carte, il me faut le dossier /zab/assistant, avec le code écrit par l'installation.",
    'Stories': "Mes histoires sont sur le PC, pas sur la carte : un fichier texte par histoire dans assistant-server/stories, le titre sur la première ligne. Pour les autres langues, un sous-dossier, par exemple stories/en. Sans fichier, j'en invente une.",
}
