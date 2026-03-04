"""
INTERFACE UNIFIÉE - MATRIX HOUSE
================================
- Monitoring température (BLE - Adafruit Circuit Playground)
- Surveillance personnes âgées (UWB - Portenta + Stella)

"""

import tkinter as tk
from tkinter import messagebox, ttk
import serial
import threading
import time
from collections import deque
from datetime import datetime

# ═══════════════════════════════════════════════════════════════
# CONFIGURATION
# ═══════════════════════════════════════════════════════════════

# Ports série (adapter selon système)
# Configuration des ports série
SERIAL_PORT_UWB = "/dev/ttyACM2"   # Portenta C33
SERIAL_PORT_BLE = "/dev/ttyACM1"   # Adafruit Client 

BAUD_RATE_BLE = 9600
BAUD_RATE_UWB = 115200

TAILLE_MOYENNE = 20

# Liste des pièces pour les capteurs de température
PIECES = ["salon", "salle de bain", "cuisine"]

# Association capteur BLE -> pièce
CAPTEURS = {
    "[Capteur 1]": "salon",
    "[Capteur 2]": "salle de bain",
    "[Capteur 3]": "cuisine"
}

# ═══════════════════════════════════════════════════════════════
# STOCKAGE DES DONNÉES
# ═══════════════════════════════════════════════════════════════

# Températures
temperatures = {piece: deque(maxlen=TAILLE_MOYENNE) for piece in PIECES}
widgets_temp = {}

# UWB Surveillance
uwb_data = {
    "etat": "ATTENTE",
    "zone": "---",
    "distance": "---",
    "temps": 0,
    "seuil": 0,
    "connecte": False
}
widgets_uwb = {}

# Historique des alertes
historique_alertes = []
MAX_HISTORIQUE = 50

# Connexions série
ser_ble = None
ser_uwb = None

# ═══════════════════════════════════════════════════════════════
# LECTURE PORT SÉRIE BLE (Températures)
# ═══════════════════════════════════════════════════════════════

def lire_donnees_ble():
    global ser_ble
    while True:
        if ser_ble is None:
            time.sleep(1)
            continue
        try:
            ligne = ser_ble.readline().decode("utf-8").strip()
            if ligne:
                for prefixe, piece in CAPTEURS.items():
                    if prefixe in ligne:
                        try:
                            valeur = float(ligne.split(":")[1].split("°")[0])
                            maj_temperature(piece, valeur)
                        except (IndexError, ValueError):
                            pass
        except Exception as e:
            print(f"Erreur lecture BLE : {e}")
        time.sleep(0.1)

# ═══════════════════════════════════════════════════════════════
# LECTURE PORT SÉRIE UWB (Surveillance)
# ═══════════════════════════════════════════════════════════════

def lire_donnees_uwb():
    global ser_uwb, uwb_data
    while True:
        if ser_uwb is None:
            time.sleep(1)
            continue
        try:
            ligne = ser_uwb.readline().decode("utf-8").strip()
            if ligne.startswith("[UWB]"):
                parser_ligne_uwb(ligne)
        except Exception as e:
            print(f"Erreur lecture UWB : {e}")
        time.sleep(0.05)

def parser_ligne_uwb(ligne):
    global uwb_data
    
    try:
        # Retirer le préfixe [UWB]
        contenu = ligne[6:].strip()
        
        if ":" in contenu:
            parts = contenu.split(":", 1)
            cle = parts[0].strip()
            valeur = parts[1].strip() if len(parts) > 1 else ""
            
            if cle == "ETAT":
                uwb_data["etat"] = valeur
                uwb_data["connecte"] = True
                root.after(0, maj_affichage_uwb)
                
            elif cle == "ZONE":
                uwb_data["zone"] = valeur
                
            elif cle == "DISTANCE":
                uwb_data["distance"] = valeur
                
            elif cle == "TEMPS":
                try:
                    uwb_data["temps"] = int(valeur)
                except ValueError:
                    uwb_data["temps"] = 0
                    
            elif cle == "SEUIL":
                try:
                    uwb_data["seuil"] = int(valeur)
                except ValueError:
                    uwb_data["seuil"] = 0
                    
            elif cle == "EVENT":
                traiter_evenement_uwb(valeur)
                
    except Exception as e:
        print(f"Erreur parsing UWB: {e}")

def traiter_evenement_uwb(evenement):
    """Traite les événements UWB et met à jour l'historique"""
    global historique_alertes
    
    timestamp = datetime.now().strftime("%H:%M:%S")
    
    if evenement.startswith("ALERTE"):
        zone = evenement.split(":")[1] if ":" in evenement else uwb_data["zone"]
        entry = f"🚨 {timestamp} - ALERTE {zone}"
        historique_alertes.insert(0, entry)
        root.after(0, lambda: afficher_popup_alerte(zone))
        
    elif evenement.startswith("DEBUT_PRESENCE"):
        zone = evenement.split(":")[1] if ":" in evenement else uwb_data["zone"]
        entry = f"🔔 {timestamp} - Présence détectée ({zone})"
        historique_alertes.insert(0, entry)
        
    elif evenement.startswith("FIN_PRESENCE"):
        duree = evenement.split(":")[1] if ":" in evenement else "?"
        entry = f"✅ {timestamp} - Fin présence ({duree}s)"
        historique_alertes.insert(0, entry)
        
    elif evenement.startswith("FIN_ALERTE"):
        duree = evenement.split(":")[1] if ":" in evenement else "?"
        entry = f"🔕 {timestamp} - Alerte terminée ({duree}s)"
        historique_alertes.insert(0, entry)
        
    elif evenement.startswith("SIGNAL:LOST"):
        entry = f"⚠️ {timestamp} - Signal UWB perdu"
        historique_alertes.insert(0, entry)
    
    # Limiter la taille de l'historique
    if len(historique_alertes) > MAX_HISTORIQUE:
        historique_alertes = historique_alertes[:MAX_HISTORIQUE]
    
    root.after(0, maj_historique)

def afficher_popup_alerte(zone):
    """Affiche une popup d'alerte"""
    messagebox.showwarning(
        "⚠️ ALERTE SURVEILLANCE",
        f"Attention !\n\nLa personne est restée trop longtemps\ndans la zone : {zone}\n\nVérifiez son état !"
    )

# ═══════════════════════════════════════════════════════════════
# MISE À JOUR INTERFACE - TEMPÉRATURES
# ═══════════════════════════════════════════════════════════════

def maj_temperature(piece, valeur):
    temperatures[piece].append(valeur)
    moyenne = sum(temperatures[piece]) / len(temperatures[piece])
    
    def update():
        if piece in widgets_temp:
            w = widgets_temp[piece]
            w["valeur"].config(text=f"{valeur:.2f} °C")
            w["moyenne"].config(text=f"Moyenne: {moyenne:.2f} °C")
        verifier_etat_maison()
    
    root.after(0, update)

def verifier_etat_maison():
    if any(len(t) == 0 for t in temperatures.values()):
        return

    moyennes = {p: sum(vals) / len(vals) for p, vals in temperatures.items()}
    moyenne_maison = sum(moyennes.values()) / len(moyennes)

    for piece, temp in moyennes.items():
        ecart = abs(temp - moyenne_maison)
        vmc = "ON" if ecart >= 2 else "OFF"

        if temp < 20:
            chauffage = "ON"
        elif temp > 25:
            chauffage = "OFF"
        else:
            chauffage = "STABLE"

        if piece in widgets_temp:
            w = widgets_temp[piece]
            w["vmc"].config(text=f"VMC: {vmc}", fg="#00ff00" if vmc == "ON" else "#ff5555")
            w["chauffage"].config(
                text=f"Chauffage: {chauffage}",
                fg=("#00ff00" if chauffage == "ON" else "#ff5555" if chauffage == "OFF" else "white")
            )

    label_maison_moyenne.config(text=f"Moyenne maison: {moyenne_maison:.2f} °C")

# ═══════════════════════════════════════════════════════════════
# MISE À JOUR INTERFACE - UWB
# ═══════════════════════════════════════════════════════════════

def maj_affichage_uwb():
    """Met à jour l'affichage UWB"""
    if not widgets_uwb:
        return
    
    etat = uwb_data["etat"]
    zone = uwb_data["zone"]
    distance = uwb_data["distance"]
    temps = uwb_data["temps"]
    seuil = uwb_data["seuil"]
    
    # Couleur selon l'état
    if etat == "ALERTE":
        couleur_etat = "#ff0000"
        bg_etat = "#ffcccc"
    elif etat == "PRESENCE":
        couleur_etat = "#ffaa00"
        bg_etat = "#fff3cd"
    else:
        couleur_etat = "#00aa00"
        bg_etat = "#d4edda"
    
    widgets_uwb["etat"].config(text=etat, fg=couleur_etat, bg=bg_etat)
    widgets_uwb["zone"].config(text=zone)
    
    if distance != "NAN" and distance != "---":
        widgets_uwb["distance"].config(text=f"{distance} m")
    else:
        widgets_uwb["distance"].config(text="---")
    
    # Barre de progression du temps
    if seuil > 0 and etat != "ATTENTE":
        progression = min(100, (temps / seuil) * 100)
        widgets_uwb["progress"]["value"] = progression
        widgets_uwb["temps"].config(text=f"{temps}s / {seuil}s")
        
        # Couleur de la barre
        if progression >= 100:
            style.configure("uwb.Horizontal.TProgressbar", troughcolor='#3c3f41', background='#ff0000')
        elif progression >= 70:
            style.configure("uwb.Horizontal.TProgressbar", troughcolor='#3c3f41', background='#ffaa00')
        else:
            style.configure("uwb.Horizontal.TProgressbar", troughcolor='#3c3f41', background='#00aa00')
    else:
        widgets_uwb["progress"]["value"] = 0
        widgets_uwb["temps"].config(text="0s")

def maj_historique():
    """Met à jour la liste de l'historique"""
    if "historique" in widgets_uwb:
        listbox = widgets_uwb["historique"]
        listbox.delete(0, tk.END)
        for entry in historique_alertes[:10]:  # Afficher les 10 dernières
            listbox.insert(tk.END, entry)

# ═══════════════════════════════════════════════════════════════
# CRÉATION DE L'INTERFACE
# ═══════════════════════════════════════════════════════════════

root = tk.Tk()
root.title("Matrix House - Surveillance & Température")
root.configure(bg="#1e1e1e")
root.geometry("900x700")

style = ttk.Style()
style.theme_use('clam')

# Fonts
font_titre = ("Arial", 14, "bold")
font_valeur = ("Arial", 20, "bold")
font_info = ("Arial", 11)
font_section = ("Arial", 16, "bold")

# ═══════════════════════════════════════════════════════════════
# SECTION UWB - SURVEILLANCE
# ═══════════════════════════════════════════════════════════════

frame_uwb_main = tk.Frame(root, bg="#1e1e1e")
frame_uwb_main.pack(fill="x", padx=10, pady=10)

# Titre section
tk.Label(frame_uwb_main, text="🔍 SURVEILLANCE PERSONNE ÂGÉE (UWB)", 
         font=font_section, fg="#00aaff", bg="#1e1e1e").pack(anchor="w")

frame_uwb = tk.Frame(frame_uwb_main, bg="#2d2d2d", padx=15, pady=15)
frame_uwb.pack(fill="x", pady=5)

# Ligne 1 : État et Zone
frame_row1 = tk.Frame(frame_uwb, bg="#2d2d2d")
frame_row1.pack(fill="x", pady=5)

tk.Label(frame_row1, text="État:", font=font_info, fg="white", bg="#2d2d2d").pack(side="left")
lbl_etat = tk.Label(frame_row1, text="ATTENTE", font=("Arial", 14, "bold"), 
                    fg="#00aa00", bg="#d4edda", padx=10, pady=2)
lbl_etat.pack(side="left", padx=10)

tk.Label(frame_row1, text="Zone:", font=font_info, fg="white", bg="#2d2d2d").pack(side="left", padx=(20,0))
lbl_zone = tk.Label(frame_row1, text="---", font=("Arial", 14, "bold"), fg="#ffaa00", bg="#2d2d2d")
lbl_zone.pack(side="left", padx=10)

tk.Label(frame_row1, text="Distance:", font=font_info, fg="white", bg="#2d2d2d").pack(side="left", padx=(20,0))
lbl_distance = tk.Label(frame_row1, text="---", font=("Arial", 14, "bold"), fg="#00ffaa", bg="#2d2d2d")
lbl_distance.pack(side="left", padx=10)

# Ligne 2 : Barre de progression du temps
frame_row2 = tk.Frame(frame_uwb, bg="#2d2d2d")
frame_row2.pack(fill="x", pady=10)

tk.Label(frame_row2, text="Temps de présence:", font=font_info, fg="white", bg="#2d2d2d").pack(side="left")

style.configure("uwb.Horizontal.TProgressbar", troughcolor='#3c3f41', background='#00aa00')
progress_bar = ttk.Progressbar(frame_row2, style="uwb.Horizontal.TProgressbar", 
                                length=300, mode='determinate')
progress_bar.pack(side="left", padx=10)

lbl_temps = tk.Label(frame_row2, text="0s", font=font_info, fg="white", bg="#2d2d2d")
lbl_temps.pack(side="left", padx=5)

widgets_uwb["etat"] = lbl_etat
widgets_uwb["zone"] = lbl_zone
widgets_uwb["distance"] = lbl_distance
widgets_uwb["progress"] = progress_bar
widgets_uwb["temps"] = lbl_temps

# Historique des événements
frame_historique = tk.Frame(frame_uwb_main, bg="#2d2d2d", padx=15, pady=10)
frame_historique.pack(fill="x", pady=5)

tk.Label(frame_historique, text="📋 Historique des événements", 
         font=font_titre, fg="white", bg="#2d2d2d").pack(anchor="w")

listbox_historique = tk.Listbox(frame_historique, height=5, font=("Consolas", 10),
                                 bg="#1e1e1e", fg="white", selectbackground="#3c3f41",
                                 borderwidth=0, highlightthickness=0)
listbox_historique.pack(fill="x", pady=5)
widgets_uwb["historique"] = listbox_historique

# ═══════════════════════════════════════════════════════════════
# SECTION TEMPÉRATURE
# ═══════════════════════════════════════════════════════════════

frame_temp_main = tk.Frame(root, bg="#1e1e1e")
frame_temp_main.pack(fill="both", expand=True, padx=10, pady=10)

tk.Label(frame_temp_main, text="🌡️ MONITORING TEMPÉRATURE (BLE)", 
         font=font_section, fg="#ff6600", bg="#1e1e1e").pack(anchor="w")

# Container pour les pièces (en ligne)
frame_pieces = tk.Frame(frame_temp_main, bg="#1e1e1e")
frame_pieces.pack(fill="both", expand=True, pady=5)

for i, piece in enumerate(PIECES):
    frame = tk.Frame(frame_pieces, bg="#3c3f41", padx=15, pady=15)
    frame.pack(side="left", padx=5, pady=5, fill="both", expand=True)

    label_titre = tk.Label(frame, text=piece.capitalize(), font=font_titre, fg="white", bg="#3c3f41")
    label_titre.pack()
    
    label_valeur = tk.Label(frame, text="-- °C", font=font_valeur, fg="#00ff00", bg="#3c3f41")
    label_valeur.pack(pady=5)
    
    label_moyenne = tk.Label(frame, text="Moyenne: -- °C", font=font_info, fg="#aaaaaa", bg="#3c3f41")
    label_moyenne.pack()
    
    label_vmc = tk.Label(frame, text="VMC: --", font=font_info, bg="#3c3f41", fg="white")
    label_vmc.pack()
    
    label_chauffage = tk.Label(frame, text="Chauffage: --", font=font_info, bg="#3c3f41", fg="white")
    label_chauffage.pack()

    widgets_temp[piece] = {
        "valeur": label_valeur,
        "moyenne": label_moyenne,
        "vmc": label_vmc,
        "chauffage": label_chauffage
    }

# Moyenne maison
label_maison_moyenne = tk.Label(frame_temp_main, text="Moyenne maison: -- °C", 
                                 font=("Arial", 12, "bold"), fg="white", bg="#1e1e1e")
label_maison_moyenne.pack(pady=10)

# ═══════════════════════════════════════════════════════════════
# BARRE DE STATUT
# ═══════════════════════════════════════════════════════════════

frame_status = tk.Frame(root, bg="#0d0d0d", height=30)
frame_status.pack(fill="x", side="bottom")

lbl_status_ble = tk.Label(frame_status, text="● BLE: Déconnecté", font=("Arial", 9), 
                           fg="#ff5555", bg="#0d0d0d")
lbl_status_ble.pack(side="left", padx=10)

lbl_status_uwb = tk.Label(frame_status, text="● UWB: Déconnecté", font=("Arial", 9), 
                           fg="#ff5555", bg="#0d0d0d")
lbl_status_uwb.pack(side="left", padx=10)

# ═══════════════════════════════════════════════════════════════
# CONNEXIONS SÉRIE
# ═══════════════════════════════════════════════════════════════

def connecter_ports():
    global ser_ble, ser_uwb
    
    # Connexion BLE
    try:
        ser_ble = serial.Serial(SERIAL_PORT_BLE, BAUD_RATE_BLE, timeout=1)
        lbl_status_ble.config(text=f"● BLE: {SERIAL_PORT_BLE}", fg="#00ff00")
        print(f"[OK] Port BLE connecté: {SERIAL_PORT_BLE}")
    except Exception as e:
        print(f"[ERREUR] Port BLE ({SERIAL_PORT_BLE}): {e}")
        lbl_status_ble.config(text=f"● BLE: Erreur", fg="#ff5555")
    
    # Connexion UWB
    try:
        ser_uwb = serial.Serial(SERIAL_PORT_UWB, BAUD_RATE_UWB, timeout=1)
        lbl_status_uwb.config(text=f"● UWB: {SERIAL_PORT_UWB}", fg="#00ff00")
        print(f"[OK] Port UWB connecté: {SERIAL_PORT_UWB}")
    except Exception as e:
        print(f"[ERREUR] Port UWB ({SERIAL_PORT_UWB}): {e}")
        lbl_status_uwb.config(text=f"● UWB: Erreur", fg="#ff5555")

# ═══════════════════════════════════════════════════════════════
# DÉMARRAGE
# ═══════════════════════════════════════════════════════════════

# Connexion aux ports
connecter_ports()

# Lancement des threads de lecture
thread_ble = threading.Thread(target=lire_donnees_ble, daemon=True)
thread_ble.start()

thread_uwb = threading.Thread(target=lire_donnees_uwb, daemon=True)
thread_uwb.start()

# Lancement de l'interface
root.mainloop()
