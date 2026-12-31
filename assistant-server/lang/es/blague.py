import re

ABOUT = 'Chistes: el chiste del día.'
ASKS = re.compile(r"\bchistes?\b|\bhazme re[ií]r\b", re.I)
JOKES = [
    "¿Qué le dice un jaguar a otro jaguar? Jaguar you.",
    "¿Cuál es el colmo de un electricista? No estar al corriente.",
    "¿Qué hace una abeja en el gimnasio? Zum-ba.",
    "¿Por qué el libro de matemáticas está triste? Porque tiene muchos problemas.",
    "¿Qué le dice el cero al ocho? ¡Bonito cinturón!",
    "¿Cómo se despiden los químicos? Ácido un placer.",
    "¿Qué le dice una pared a otra? Nos vemos en la esquina.",
    "Van dos y se cae el del medio.",
    "¿Cuál es el animal más antiguo? La cebra, porque está en blanco y negro.",
    "¿Qué le dice un semáforo a otro? No me mires, que me estoy cambiando.",
    "¿Por qué los pájaros vuelan al sur? Porque andando tardarían mucho.",
    "¿Qué hace un pez mago? Nada por aquí, nada por allá.",
    "¿Cómo se llama el campeón de buceo japonés? Tokofondo. ¿Y el segundo? Kasitoko.",
    "Doctor, veo elefantes azules. ¿Ha visto ya a un psicólogo? No, solo elefantes azules.",
    "¿Qué le dice un gusano a otro? Voy a dar una vuelta a la manzana.",
]
