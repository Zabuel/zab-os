import re

ABOUT = 'Interpreter: be my interpreter in French.'
LANGUAGES = {'french': 'fr', 'spanish': 'es', 'german': 'de', 'italian': 'it', 'portuguese': 'pt', 'dutch': 'nl',
             'chinese': 'zh', 'japanese': 'ja'}
ASKS = re.compile(r"\b(?:be|act as|act like|start|become|launch)(?: (?:an|my|the))?\b.{0,20}\binterpreter\b|"
                  r"\b(?:interpreter|translation|translator) mode\b|^\W*(?:(?:ok|okay|pixel)\W+)*interpret(?:er)?\b|"
                  r"\bmy interpreter\b|"
                  r"^\W*(?:(?:ok|okay|pixel)\W+)*(?:french|spanish|german|italian|portuguese|dutch|chinese|japanese) interpreter\b", re.I)
STOP = re.compile(r"^\W*(?:(?:ok|okay|pixel)\W+)*(?:stop|stop it|quit|end|that's all|that's it|enough|we're done)"
                  r"(?:\W+(?:the interpreter|the translation|interpreting|translating|pixel|thanks|thank you))*\W*$|"
                  r"^\W*(?:arrête|ストップ|やめて|終わり)\W*$", re.I)
WHICH = 'Tell me the language, for example: French interpreter.'


def missing(name):
    return f"I don't have the voice to speak {name} yet: on the PC, run install dot bat again and answer yes for that language."


def starting(name):
    return f"Okay, I'll translate between English and {name.capitalize()}."
