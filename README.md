# Matrix House - Systeme de Surveillance IoT pour Personnes Agees

Systeme de surveillance domestique combinant le positionnement UWB (Ultra-Wideband) et des capteurs de temperature BLE (Bluetooth Low Energy). Concu pour detecter les situations a risque chez les personnes agees vivant seules (immobilite prolongee dans une piece critique).

**Contexte** : Projet realise dans le cadre du cours OC (Option Complementaire) a HEPIA Geneve, filiere Informatique et Systemes de Communication, decembre 2025.

---

## Technologies utilisees

![Arduino](https://img.shields.io/badge/Arduino-00979D?style=flat&logo=arduino&logoColor=white)
![Python](https://img.shields.io/badge/Python-3776AB?style=flat&logo=python&logoColor=white)
![C++](https://img.shields.io/badge/C++-00599C?style=flat&logo=cplusplus&logoColor=white)
![Bluetooth](https://img.shields.io/badge/BLE-0082FC?style=flat&logo=bluetooth&logoColor=white)

- **UWB (Ultra-Wideband)** : Positionnement interieur haute precision via Arduino Portenta C33 + Stella
- **BLE (Bluetooth Low Energy)** : Chaine de capteurs de temperature via Adafruit Circuit Playground Bluefruit
- **Python (tkinter + pyserial)** : Interface de supervision temps reel

## Architecture du systeme

| Composant | Materiel | Role |
|-----------|----------|------|
| Ancre UWB | Arduino Portenta C33 + UWB Shield | Point fixe de reference, detection de presence |
| Tag UWB | Arduino Stella | Montre portable pour la personne surveillee |
| Capteur temperature (serveur) | Adafruit Circuit Playground Bluefruit | Mesure et transmission BLE |
| Capteur temperature (client) | Adafruit Circuit Playground Bluefruit | Reception et relais vers le PC |
| Supervision | PC + Python | Interface graphique temps reel |

## Fonctionnement

1. **Detection de presence** : L'ancre UWB mesure en continu la distance avec le tag (montre). Si la personne entre dans une zone (< 50 cm), un chronometre demarre.
2. **Alerte temporisee** : Si la personne reste immobile trop longtemps (30s en mode Toilettes, 50s en mode Chambre), une alerte est declenchee.
3. **Monitoring temperature** : Les capteurs BLE transmettent la temperature ambiante en continu.
4. **Interface** : Un dashboard Python affiche l'etat (ATTENTE / PRESENCE / ALERTE), la distance, la temperature et l'historique.

## Competences demontrees

- Programmation embarquee (Arduino C++)
- Protocoles sans fil (UWB, BLE)
- Integration hardware/software
- Developpement d'interface graphique (Python tkinter)
- Communication serie (pyserial)
- Conception d'un systeme IoT complet de bout en bout

## Structure du repo

```
hepia-iot-matrix-house/
├── ble/
│   ├── client.ino                        # Client BLE (recepteur temperature)
│   └── server.ino                        # Serveur BLE (capteur temperature)
├── uwb/
│   ├── portenta_surveillance_v2.ino      # Ancre UWB + logique alertes
│   └── stella_montre.ino                 # Tag UWB (montre portable)
├── interface_matrix_house.py             # Interface Python de supervision
└── docs/
    └── rapport-les3mousquetaires.pdf     # Rapport de projet
```

## Lancement

```bash
# Installer les dependances Python
pip install pyserial
sudo apt install python3-tk

# Adapter les ports serie dans interface_matrix_house.py (lignes 18-19)
# puis lancer :
python3 interface_matrix_house.py
```

Voir le rapport PDF pour les instructions detaillees de televersement des codes Arduino.

## Auteurs

- Yassin El Hakouni
- **Riad Hyseni**
- Radhwan Hassine

Cours OC - HEPIA ISC, decembre 2025.
