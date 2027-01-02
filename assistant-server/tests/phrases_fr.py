"""Phrases françaises de référence. Une liste = une conversation : les phrases s'enchaînent."""

ALONE = [
    # minuteur
    'Minuteur 5 minutes', 'Lance un minuteur de vingt minutes', 'Préviens-moi dans 1 heure et demie', 'Minuteur 2 min 30',
    'Un quart d\'heure de minuterie', 'Minuteur', 'Annule le minuteur', 'Combien de temps reste-t-il au minuteur ?', 'Minuteur 2 secondes',
    # applis
    'Ouvre le métronome', 'Mets la radio', 'Lance la calculatrice', 'Ouvre les dés', 'Lance les dés', 'Ouvre l\'appli pomodoro',
    'Lance un pomodoro', 'Ouvre le bloc-notes s\'il te plaît', 'Va dans la météo', 'Affiche le QR code',
    'Lis mes actualités', 'Ouvre les actualités',
    # reglages
    'Parle moins fort', 'Parle plus fort', 'Volume à 40', 'Luminosité à 80', 'Baisse la luminosité', 'Monte le son', 'Plus fort !',
    # voix
    'Parle comme un robot', 'Prends la voix d\'un ogre', 'Voix normale', 'Parle plus vite', 'Parle plus lentement',
    'Vitesse normale', 'Garde cette voix', 'Fais la voix de la souris',
    # animations
    'Fais tes animations', 'Fais un clin d\'oeil', 'Danse', 'Dors', 'Bonne nuit Pixel', 'Je suis triste', 'Fais une grimace',
    # bruits, blague, clash
    'Fais un rot', 'Fais un gros pet', 'Raconte une blague', 'Fais-moi un compliment', 'Vanne-moi',
    # calculs
    '15 pour cent de 80', 'Combien font 12 plus 30 fois 2 ?', '100 divisé par 0', '5 kilomètres en miles',
    'Combien de grammes dans 2 livres ?', '20 degrés celsius en fahrenheit', '3 litres en mètres', '1 000 plus 2,5',
    # jeux sans partie
    'Pile ou face', 'Lance un dé', 'Boule magique', 'Est-ce que je devrais dormir ?',
    # courses
    'Ajoute du lait et des oeufs à la liste', 'Enlève le pain de la liste', 'Enlève le beurre de la liste', 'Vide la liste',
    'Qu\'est-ce qu\'il y a sur ma liste de courses ?',
    # notes, memoire
    'Note que la réunion est jeudi', 'Lis mes notes', 'Retiens que la voiture est au niveau 2', 'Où est la tour Eiffel ?',
    # rappels, reveil
    'Rappelle-moi à 19 heures de sortir le chien', 'Rappelle-moi demain à 8h30 d\'appeler Paul', 'Rappelle-moi à midi et demie',
    'Quels sont mes rappels ?', 'Supprime mes rappels', 'Réveille-moi à 7 heures', 'Mets un réveil', 'Réveille-moi dans 20 minutes',
    'Réveille-moi lundi à 7 h', 'Mets une alarme le 30 mars à 6 h 15', 'Réveille-moi après-demain à 9 h', 'Réveille-moi à six heures et quart du soir',
    # agenda
    'Qu\'est-ce que j\'ai demain ?', 'Qu\'est-ce que j\'ai cette semaine ?', 'Mon planning', 'Le planning de mai', 'Mon agenda du mois prochain',
    'Mon planning du 12 mars', 'Qu\'ai-je le 20 ?', 'Quand est l\'anniversaire de Marie ?', 'C\'est quand le dentiste ?',
    'Quels sont mes anniversaires ?', 'Mon calendrier', 'Retiens l\'anniversaire de Paul le 3 mars', 'Ajoute dentiste le douze avril à 8 heures et quart',
    'L\'anniversaire de Marie est le 3 avril', 'Supprime le dentiste du calendrier', 'Supprime la piscine du calendrier',
    'Ajoute un rendez-vous chez le coiffeur', 'Note dans l\'agenda plombier le 31 à 8 h 15', 'Rappelle-moi le 2 juin de payer',
    'Rien de prévu lundi ?', 'Qu\'est-ce que j\'ai aujourd\'hui ?',
    # ambiance, respiration, aide, synchro
    'Mets la pluie pendant 20 minutes', 'Mets le bruit blanc', 'Lance les vagues', 'Exercice de respiration', 'Que sais-tu faire ?',
    'Synchronise le calendrier Google', 'Note de synchroniser l\'agenda',
    # tele
    'Qu\'y a-t-il à la télé ce soir ?', 'Il y a quoi sur TF1 en ce moment ?', 'Le programme télé sur Zorglub', 'Demain soir sur Arte',
    # briefing, horoscope, traducteur, interprete, histoire
    'Fais le briefing', 'Mon horoscope du bélier', 'Comment dit-on merci en japonais ?', 'Traduis bonne journée en anglais',
    'Interprète', 'Fais l\'interprète en klingon', 'Raconte une histoire', 'Raconte une histoire du soir',
    # rien : le modele repond
    'Pourquoi le ciel est bleu ?', 'Bonjour', 'Quelle heure est-il ?',
]

TALKS = [
    ['Jouons à pierre feuille ciseaux', 'pierre'], ['Chifoumi', 'les ciseaux', 'feuille'],
    ['Devine le nombre', 'cinquante', 'quatre-vingt-dix', '12', 'je ne sais pas trop quoi dire', 'hmm', 'stop'],
    ['Est-ce que je devrais', 'oui'], ['Mon horoscope', 'Lion'], ['Fais le briefing', 'Zzzz', 'à Marseille'],
    ['Qu\'est-ce que tu peux mettre pour dormir ?', 'la pluie'], ['Quels sons ?', 'le vent'],
    ['Lance un pomodoro', 'Combien reste-t-il au pomodoro ?', 'Arrête le pomodoro', 'Arrête le pomodoro'],
    ['Retiens que les clés sont sur la table', 'Retiens que la voiture est au niveau 2', 'Retiens que la voiture est au niveau 3',
     'Où est la voiture ?', 'Où sont mes clés ?', 'Qu\'est-ce que tu as retenu ?', 'Oublie la voiture', 'Oublie tout',
     'Qu\'est-ce que tu as retenu ?'],
    ['Rappelle-moi à 19 heures de sortir', 'Quels sont mes rappels ?'],
    ['Parle plus vite', 'Parle plus vite', 'Parle plus vite', 'Parle plus lentement'],
    ['Raconte une blague', 'Encore une blague'],
]

SAY = ['tard', '300:0', '600:300', '600:60', '600:120', 'notes\n12/03 10:00 : acheter du pain\n', 'notes\n', 'sync address x',
       'sync error card', 'sync import 3', 'sync done 4 2', 'rien']

OPTIONS = ['options', 'options voix=robot', 'options vitesse=5', 'options voix=zzz']
