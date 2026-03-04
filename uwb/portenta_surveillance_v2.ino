/*
 * SYSTÈME DE SURVEILLANCE POUR PERSONNES ÂGÉES
 * Carte : Arduino Portenta H7 + UWB Shield (ANCRE)
 * 
 * Version avec sortie série structurée pour interface Python
 */

#include <PortentaUWBShield.h>

// ============================================================
// CONFIGURATION DU MODE - MODIFIER ICI AVANT TÉLÉVERSEMENT
// ============================================================
enum ZoneMode {
  MODE_TOILETTES,  // Timer: 30 secondes
  MODE_CHAMBRE     // Timer: 50 secondes
};

// >>> CHOISIR LE MODE ACTIF ICI <<<
const ZoneMode MODE_ACTIF = MODE_TOILETTES;

// ============================================================
// PARAMÈTRES DU SYSTÈME
// ============================================================
const float SEUIL_PRESENCE_M = 0.50;        // Distance de détection (50 cm)
const unsigned long TIMEOUT_SIGNAL_MS = 5000; // Perte de signal après 5s

// Timeouts selon le mode (en millisecondes)
const unsigned long TIMEOUT_TOILETTES_MS = 30000;  // 30 secondes
const unsigned long TIMEOUT_CHAMBRE_MS   = 50000;  // 50 secondes

// ============================================================
// CONFIGURATION UWB
// ============================================================
const uint8_t ANCHOR_ADDR[] = {0x21, 0x01};
const uint8_t TAG_ADDR[]    = {0x10, 0x01};
const uint32_t SESSION_ID   = 0x100101;
const uint8_t PREAMBLE      = 11;

// ============================================================
// VARIABLES GLOBALES
// ============================================================
volatile float uwbDistanceMeters = NAN;
volatile unsigned long lastMeasureTime = 0;

// États du système
enum SystemState {
  STATE_ATTENTE,      // Pas de présence détectée
  STATE_PRESENCE,     // Présence détectée, chrono actif
  STATE_ALERTE        // Timeout dépassé, alerte active
};

SystemState etatActuel = STATE_ATTENTE;
unsigned long debutPresence = 0;
unsigned long dernierAffichage = 0;
unsigned long dernierEnvoiData = 0;

// ============================================================
// FONCTIONS UTILITAIRES
// ============================================================

const char* getNomMode() {
  switch (MODE_ACTIF) {
    case MODE_TOILETTES: return "TOILETTES";
    case MODE_CHAMBRE:   return "CHAMBRE";
    default:             return "INCONNU";
  }
}

unsigned long getTimeoutMs() {
  switch (MODE_ACTIF) {
    case MODE_TOILETTES: return TIMEOUT_TOILETTES_MS;
    case MODE_CHAMBRE:   return TIMEOUT_CHAMBRE_MS;
    default:             return TIMEOUT_TOILETTES_MS;
  }
}

unsigned long getTimeoutSec() {
  return getTimeoutMs() / 1000;
}

const char* getNomEtat() {
  switch (etatActuel) {
    case STATE_ATTENTE:  return "ATTENTE";
    case STATE_PRESENCE: return "PRESENCE";
    case STATE_ALERTE:   return "ALERTE";
    default:             return "INCONNU";
  }
}

// ============================================================
// ENVOI DE DONNÉES STRUCTURÉES POUR PYTHON
// Format: [UWB] KEY:VALUE
// ============================================================

void envoyerDonnees(float distance, unsigned long tempsPresence) {
  // Format structuré pour parsing Python
  Serial.print("[UWB] ETAT:");
  Serial.println(getNomEtat());
  
  Serial.print("[UWB] ZONE:");
  Serial.println(getNomMode());
  
  Serial.print("[UWB] DISTANCE:");
  if (isnan(distance)) {
    Serial.println("NAN");
  } else {
    Serial.println(distance, 2);
  }
  
  Serial.print("[UWB] TEMPS:");
  Serial.println(tempsPresence / 1000);
  
  Serial.print("[UWB] SEUIL:");
  Serial.println(getTimeoutSec());
  
  Serial.println("[UWB] ---");  // Séparateur de trame
}

void envoyerEvenement(const char* evenement, const char* details) {
  Serial.print("[UWB] EVENT:");
  Serial.print(evenement);
  Serial.print(":");
  Serial.println(details);
}

// ============================================================
// AFFICHAGE CONSOLE (pour debug)
// ============================================================

void afficherConfiguration() {
  Serial.println();
  Serial.println("╔════════════════════════════════════════════════════════╗");
  Serial.println("║   SYSTÈME DE SURVEILLANCE - PERSONNES ÂGÉES            ║");
  Serial.println("╠════════════════════════════════════════════════════════╣");
  Serial.print("║  Mode actif    : ");
  Serial.print(getNomMode());
  for (int i = strlen(getNomMode()); i < 38; i++) Serial.print(" ");
  Serial.println("║");
  
  Serial.print("║  Seuil distance: ");
  Serial.print(SEUIL_PRESENCE_M, 2);
  Serial.println(" m                                ║");
  
  Serial.print("║  Timeout alerte: ");
  Serial.print(getTimeoutSec());
  Serial.println(" secondes                           ║");
  
  Serial.println("╚════════════════════════════════════════════════════════╝");
  Serial.println();
  
  // Envoyer config pour Python
  envoyerEvenement("CONFIG", getNomMode());
}

void afficherAlerte(unsigned long tempsEcoule) {
  Serial.println();
  Serial.println("╔══════════════════════════════════════════════════════════════╗");
  Serial.println("║                    !!! ALERTE !!!                            ║");
  Serial.println("╠══════════════════════════════════════════════════════════════╣");
  Serial.print("║   ZONE: ");
  Serial.print(getNomMode());
  Serial.print(" | Temps: ");
  Serial.print(tempsEcoule / 1000);
  Serial.print("s (seuil: ");
  Serial.print(getTimeoutSec());
  Serial.println("s)              ║");
  Serial.println("║   >>> VÉRIFIER L'ÉTAT DE LA PERSONNE <<<                     ║");
  Serial.println("╚══════════════════════════════════════════════════════════════╝");
  Serial.println();
}

// ============================================================
// CALLBACK UWB
// ============================================================
void rangingHandler(UWBRangingData &rangingData) {
  if (rangingData.measureType() == (uint8_t)uwb::MeasurementType::TWO_WAY) {
    RangingMeasures twr = rangingData.twoWayRangingMeasure();

    for (int j = 0; j < rangingData.available(); j++) {
      if (twr[j].status == 0 && twr[j].distance != 0xFFFF) {
        uwbDistanceMeters = twr[j].distance / 100.0f;
        lastMeasureTime = millis();
      }
    }
  }
}

// ============================================================
// SETUP
// ============================================================
void setup() {
  Serial.begin(115200);
  while (!Serial);

  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LOW);

  afficherConfiguration();

  // Initialisation UWB
  Serial.print("[INIT] Initialisation UWB Shield... ");
  
  UWB.registerRangingCallback(rangingHandler);
  UWB.begin();

  unsigned long t0 = millis();
  while (UWB.state() != 0 && (millis() - t0) < 5000) {
    delay(10);
  }

  if (UWB.state() != 0) {
    Serial.println("ATTENTION : UWB pas prêt !");
    envoyerEvenement("ERROR", "UWB_INIT_FAILED");
  } else {
    Serial.println("OK");
    envoyerEvenement("INIT", "UWB_OK");
  }

  // Configuration de la session UWB (Anchor)
  UWBMacAddress anchorMac(UWBMacAddress::Size::SHORT, (uint8_t*)ANCHOR_ADDR);
  UWBMacAddress tagMac(UWBMacAddress::Size::SHORT, (uint8_t*)TAG_ADDR);

  UWBMultiSessionAnchor session(SESSION_ID, anchorMac, tagMac, PREAMBLE);

  UWBSessionManager.addSession(session);
  session.init();
  session.start();

  Serial.println("[UWB] Session TWR démarrée (Anchor)");
  envoyerEvenement("INIT", "SESSION_OK");
}

// ============================================================
// LOOP
// ============================================================
void loop() {
  unsigned long maintenant = millis();
  float distance = uwbDistanceMeters;
  unsigned long tempsPresence = 0;
  
  if (etatActuel != STATE_ATTENTE && debutPresence > 0) {
    tempsPresence = maintenant - debutPresence;
  }
  
  // Vérifier la perte de signal
  if (!isnan(distance) && (maintenant - lastMeasureTime) > TIMEOUT_SIGNAL_MS) {
    Serial.println("⚠️  PERTE SIGNAL UWB");
    envoyerEvenement("SIGNAL", "LOST");
    
    if (etatActuel != STATE_ATTENTE) {
      unsigned long duree = tempsPresence / 1000;
      char details[32];
      snprintf(details, sizeof(details), "%lu", duree);
      envoyerEvenement("FIN_PRESENCE", details);
    }
    
    etatActuel = STATE_ATTENTE;
    debutPresence = 0;
    uwbDistanceMeters = NAN;
    digitalWrite(LED_BUILTIN, LOW);
  }
  
  // Traitement selon l'état actuel
  if (!isnan(distance)) {
    bool presenceDetectee = (distance < SEUIL_PRESENCE_M);
    
    switch (etatActuel) {
      
      case STATE_ATTENTE:
        if (presenceDetectee) {
          etatActuel = STATE_PRESENCE;
          debutPresence = maintenant;
          
          Serial.println("🔔 PRÉSENCE DÉTECTÉE");
          envoyerEvenement("DEBUT_PRESENCE", getNomMode());
          
          digitalWrite(LED_BUILTIN, HIGH);
        }
        break;
      
      case STATE_PRESENCE:
        if (!presenceDetectee) {
          unsigned long duree = tempsPresence / 1000;
          
          Serial.print("✅ FIN PRÉSENCE - Durée: ");
          Serial.print(duree);
          Serial.println("s");
          
          char details[32];
          snprintf(details, sizeof(details), "%lu", duree);
          envoyerEvenement("FIN_PRESENCE", details);
          
          etatActuel = STATE_ATTENTE;
          debutPresence = 0;
          digitalWrite(LED_BUILTIN, LOW);
          
        } else {
          if (tempsPresence >= getTimeoutMs()) {
            etatActuel = STATE_ALERTE;
            afficherAlerte(tempsPresence);
            envoyerEvenement("ALERTE", getNomMode());
          }
        }
        break;
      
      case STATE_ALERTE:
        if (!presenceDetectee) {
          unsigned long duree = tempsPresence / 1000;
          
          Serial.println("🔕 ALERTE TERMINÉE");
          
          char details[32];
          snprintf(details, sizeof(details), "%lu", duree);
          envoyerEvenement("FIN_ALERTE", details);
          
          etatActuel = STATE_ATTENTE;
          debutPresence = 0;
          digitalWrite(LED_BUILTIN, LOW);
          
        } else {
          // Réafficher alerte périodiquement
          if (maintenant - dernierAffichage >= 5000) {
            afficherAlerte(tempsPresence);
            dernierAffichage = maintenant;
          }
          
          // Clignotement LED
          digitalWrite(LED_BUILTIN, (millis() / 200) % 2);
        }
        break;
    }
  }
  
  // Envoi périodique des données pour Python (toutes les 500ms)
  if (maintenant - dernierEnvoiData >= 500) {
    envoyerDonnees(distance, tempsPresence);
    dernierEnvoiData = maintenant;
  }
  
  delay(50);
}
