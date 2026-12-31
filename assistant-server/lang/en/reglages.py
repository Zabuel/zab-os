import re

ABOUT = 'Settings: speak more quietly.'
SOUND = r"\b(?:the |your )?(?:sound|volume)\b"
LIGHT = r"\b(?:the )?(?:brightness|screen light|backlight)\b"
RULES = [(r"\b(?:volume|sound) (?:to|at) (\d{1,3})", 'volume'),
         (r"\bbrightness (?:to|at) (\d{1,3})", 'brightness'),
         (rf"\b(?:speak|talk) (?:a (?:bit|little) )?(?:more (?:quietly|softly)|quieter|softer|less loudly|quietly|softly)\b|"
          rf"\b(?:lower|reduce|decrease|turn down) {SOUND}|\bturn {SOUND} down\b|^\W*(?:quieter|not so loud)\W*$", 'volume=-15'),
         (rf"\b(?:speak|talk) (?:a (?:bit|little) )?(?:louder|more loudly)\b|\b(?:raise|increase|turn up) {SOUND}|"
          rf"\bturn {SOUND} up\b|^\W*louder\W*$", 'volume=+15'),
         (rf"\b(?:lower|reduce|decrease|turn down|dim) {LIGHT}|\bturn {LIGHT} down\b|\b(?:dim the screen|darker screen)\b",
          'brightness=-20'),
         (rf"\b(?:raise|increase|turn up) {LIGHT}|\bturn {LIGHT} up\b|\bbrighter screen\b|\bbrighten the screen\b",
          'brightness=+20')]
DONE = 'Okay.'
