/*
 * SYSTÈME DE SURVEILLANCE POUR PERSONNES ÂGÉES
 * Carte : Arduino Stella UWB (TAG / MONTRE)
 * 
 * Ce code est porté par la personne âgée (bracelet/montre).
 * Il communique avec l'ancre (Portenta) pour permettre la localisation.
 */

#include "StellaUWB.h"

// ============================================================
// CONFIGURATION UWB
// ============================================================
const uint8_t TAG_ADDR[]    = {0x10, 0x01};  // Adresse de cette montre
const uint8_t ANCHOR_ADDR[] = {0x21, 0x01};  // Adresse de l'ancre
const uint32_t SESSION_ID   = 0x100101;
const uint8_t PREAMBLE      = 11;

// ============================================================
// CONFIGURATION LED
// ============================================================
const int LED_PIN = LED_BUILTIN;
const unsigned long LED_BLINK_INTERVAL = 1000;  // Clignotement toutes les secondes

// ============================================================
// VARIABLES GLOBALES
// ============================================================
volatile float lastDistanceMeters = NAN;
volatile unsigned long lastMeasureTime = 0;

unsigned long dernierAffichage = 0;
unsigned long dernierClignotement = 0;
bool ledState = false;

// ============================================================
// CALLBACK UWB
// ============================================================
void rangingHandler(UWBRangingData &rangingData) {
  if (rangingData.measureType() == (uint8_t)uwb::MeasurementType::TWO_WAY) {
    RangingMeasures twr = rangingData.twoWayRangingMeasure();

    for (int j = 0; j < rangingData.available(); j++) {
      if (twr[j].status == 0 && twr[j].distance != 0xFFFF) {
        // Distance en cm -> mètres
        lastDistanceMeters = twr[j].distance / 100.0f;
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

  // Configuration LED
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  // Affichage de l'en-tête
  Serial.println();
  Serial.println("╔════════════════════════════════════════════════════╗");
  Serial.println("║   MONTRE UWB - SYSTÈME DE SURVEILLANCE             ║");
  Serial.println("║   Carte : Arduino Stella (TAG)                     ║");
  Serial.println("╠════════════════════════════════════════════════════╣");
  Serial.println("║   Adresse tag   : 0x10 0x01                        ║");
  Serial.println("║   Adresse ancre : 0x21 0x01                        ║");
  Serial.println("║   Session ID    : 0x100101                         ║");
  Serial.println("╚════════════════════════════════════════════════════╝");
  Serial.println();

  // Initialisation UWB
  Serial.print("[INIT] Démarrage du module UWB... ");

  UWBMacAddress srcAddr(UWBMacAddress::Size::SHORT, (uint8_t*)TAG_ADDR);
  UWBMacAddress dstAddr(UWBMacAddress::Size::SHORT, (uint8_t*)ANCHOR_ADDR);

  // Enregistrer le callback
  UWB.registerRangingCallback(rangingHandler);

  // Démarrer la stack UWB
  UWB.begin();

  unsigned long t0 = millis();
  while (UWB.state() != 0 && (millis() - t0) < 5000) {
    delay(10);
  }

  if (UWB.state() != 0) {
    Serial.println("ATTENTION : UWB pas prêt !");
  } else {
    Serial.println("OK");
  }

  // Créer la session TWR (Tag)
  Serial.print("[INIT] Création de la session TWR... ");
  
  UWBMultiSessionTag tagSession(SESSION_ID, srcAddr, dstAddr, PREAMBLE);

  UWBSessionManager.addSession(tagSession);
  tagSession.init();
  tagSession.start();

  Serial.println("OK");
  Serial.println();
  Serial.println("[MONTRE] Système actif - Recherche de l'ancre...");
  Serial.println("─────────────────────────────────────────────────────");
  Serial.println();
}

// ============================================================
// LOOP
// ============================================================
void loop() {
  unsigned long maintenant = millis();
  
  // ========== CLIGNOTEMENT LED ==========
  // La LED clignote pour montrer que la montre est active
  if (maintenant - dernierClignotement >= LED_BLINK_INTERVAL) {
    ledState = !ledState;
    digitalWrite(LED_PIN, ledState ? HIGH : LOW);
    dernierClignotement = maintenant;
  }
  
  // ========== AFFICHAGE DISTANCE ==========
  // Afficher la distance toutes les 500ms si disponible
  if (maintenant - dernierAffichage >= 500) {
    float distance = lastDistanceMeters;
    
    if (!isnan(distance)) {
      // Vérifier si la mesure est récente (moins de 2 secondes)
      if ((maintenant - lastMeasureTime) < 2000) {
        Serial.print("[UWB] Distance à l'ancre: ");
        Serial.print(distance, 2);
        Serial.print(" m");
        
        // Indicateur visuel de proximité
        if (distance < 0.50) {
          Serial.print("  ◀◀◀ PROCHE (< 0.5m)");
        } else if (distance < 1.00) {
          Serial.print("  ◀◀ MOYEN (< 1m)");
        } else if (distance < 2.00) {
          Serial.print("  ◀ LOIN (< 2m)");
        }
        
        Serial.println();
      } else {
        // Mesure trop ancienne
        Serial.println("[UWB] Signal faible - Dernière mesure > 2s");
      }
    } else {
      // Pas encore de mesure
      Serial.println("[UWB] Recherche de l'ancre...");
    }
    
    dernierAffichage = maintenant;
  }
  
  // Vérifier la perte de signal prolongée
  if (!isnan(lastDistanceMeters) && (maintenant - lastMeasureTime) > 5000) {
    Serial.println();
    Serial.println("⚠️  PERTE DE CONNEXION avec l'ancre");
    Serial.println("    Vérifier que l'ancre est allumée et à portée");
    Serial.println();
    
    // Réinitialiser la distance
    lastDistanceMeters = NAN;
    
    // Clignotement rapide pour indiquer le problème
    for (int i = 0; i < 6; i++) {
      digitalWrite(LED_PIN, HIGH);
      delay(100);
      digitalWrite(LED_PIN, LOW);
      delay(100);
    }
  }
  
  delay(50);  // Petit délai
}
