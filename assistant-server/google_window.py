"""La fenêtre du PC où coller l'adresse secrète de Google Agenda. Lancée par le serveur, dans son
propre processus ; l'adresse est enregistrée chiffrée et ne passe par aucun autre programme."""
import sys
import tkinter as tk
import webbrowser
from pathlib import Path

import google_agenda

STEPS = """1. Clique sur « Ouvrir Google Agenda ».
2. À gauche, sous « Paramètres de mes agendas », clique sur ton agenda, puis « Intégrer l'agenda ».
3. En bas de cette partie, copie « Adresse secrète au format iCal ».
4. Colle-la ci-dessous (Ctrl + V) et clique sur « Enregistrer ».

Plusieurs agendas : une adresse par ligne."""


def build(window, key):
    """Les éléments de la fenêtre ; renvoie le champ, le message et la fonction d'enregistrement."""
    window.title("Pixel : connecter Google Agenda")
    window.resizable(False, False)
    tk.Label(window, text=STEPS, justify='left', wraplength=520, anchor='w').pack(padx=16, pady=(14, 8), fill='x')
    tk.Button(window, text="Ouvrir Google Agenda", command=lambda: webbrowser.open(google_agenda.SETTINGS)) \
        .pack(padx=16, anchor='w')
    field = tk.Text(window, width=70, height=4, wrap='char')
    field.pack(padx=16, pady=10)
    message = tk.Label(window, text="L'adresse est enregistrée chiffrée sur ce PC.", anchor='w')
    message.pack(padx=16, fill='x')

    def save():
        lines = [line.strip() for line in field.get('1.0', 'end').splitlines() if line.strip()]
        if not lines or not all(google_agenda.valid(line) for line in lines):
            message.config(fg='#b00020', text="Il faut l'adresse secrète : elle commence par "
                                              "https://calendar.google.com/calendar/ical/ et finit par .ics")
            return False
        google_agenda.save_addresses(lines, key)
        window.destroy()
        return True

    buttons = tk.Frame(window)
    buttons.pack(padx=16, pady=(8, 14), anchor='e')
    tk.Button(buttons, text="Annuler", command=window.destroy).pack(side='left', padx=6)
    tk.Button(buttons, text="Enregistrer", default='active', command=save).pack(side='left')
    return field, message, save


if __name__ == '__main__':
    root = tk.Tk()
    entry = build(root, Path(sys.argv[1]) if len(sys.argv) > 1 else google_agenda.KEY)[0]
    root.attributes('-topmost', True)
    root.after(200, lambda: (root.lift(), entry.focus_force()))
    root.mainloop()
