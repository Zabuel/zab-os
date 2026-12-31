import re

ABOUT = 'Einstellungen: sprich leiser.'
SOUND = r"(?:die |deine )?lautstärke"
LIGHT = r"(?:die )?helligkeit"
RULES = [(r"\blautstärke (?:auf )?(\d{1,3})", 'volume'),
         (r"\bhelligkeit (?:auf )?(\d{1,3})", 'brightness'),
         (rf"\b(?:sprich|rede) (?:bitte )?(?:etwas |ein bisschen )?leiser?\b|\b{SOUND} (?:runter|leiser|verringern)\b|"
          rf"\b(?:senke|verringere) {SOUND}|\bmach (?:es |mal )?leiser\b|^\W*leiser\W*$", 'volume=-15'),
         (rf"\b(?:sprich|rede) (?:bitte )?(?:etwas |ein bisschen )?lauter\b|\b{SOUND} (?:hoch|lauter|erhöhen)\b|"
          rf"\b(?:erhöhe) {SOUND}|\bmach (?:es |mal )?lauter\b|^\W*lauter\W*$", 'volume=+15'),
         (rf"\b{LIGHT} (?:runter|verringern)\b|\b(?:senke|verringere|dimme) {LIGHT}|\bbildschirm dunkler\b", 'brightness=-20'),
         (rf"\b{LIGHT} (?:hoch|erhöhen)\b|\berhöhe {LIGHT}|\bbildschirm heller\b", 'brightness=+20')]
DONE = 'Okay.'
