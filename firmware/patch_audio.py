# Deux corrections appliquees a la bibliotheque ESP8266Audio avant compilation.
import os

Import("env")  # noqa: F821 (fourni par PlatformIO)

SRC = os.path.join(env.subst("$PROJECT_LIBDEPS_DIR"), env.subst("$PIOENV"),  # noqa: F821
                   "ESP8266Audio", "src")


def patch(name, old, new):
    path = os.path.join(SRC, name)
    with open(path, encoding="utf-8", errors="surrogateescape", newline="") as f:
        text = f.read()
    if "patch_audio.py" in text:
        return
    if old not in text:
        raise SystemExit("patch_audio.py : texte introuvable dans " + path)
    with open(path, "w", encoding="utf-8", errors="surrogateescape", newline="") as f:
        f.write(text.replace(old, new, 1))


# 1. Pas de reconstruction des aigus (SBR) : elle double la frequence (24 -> 48 kHz)
#    et coute beaucoup de calcul et de memoire.
patch(os.path.join("libhelix-aac", "aaccommon.h"),
      "  #define AAC_ENABLE_SBR 1 ",
      "  // SBR desactive par patch_audio.py")

# 2. HTTP 1.0 : en 1.1, Radio France envoie le flux decoupe ("chunked") et la
#    bibliotheque laisse les marqueurs de decoupage au milieu du son.
patch("AudioFileSourceICYStream.cpp",
      "  http.begin(client, url);",
      "  http.useHTTP10(true);  // patch_audio.py\n  http.begin(client, url);")
