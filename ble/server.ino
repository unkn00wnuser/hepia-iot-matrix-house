// SERVEUR BLE - Envoi de température uniquement
#include <bluefruit.h>
#include <Adafruit_CircuitPlayground.h>

// Changer ce nom pour chaque serveur : "Sensor 1", "Sensor 2", etc.
#define SYSTEM_NAME "MyHouse Sensor 3"
#define SERVICE_UUID 0x1001 
#define TEMP_CHAR_UUID 0x2001

BLEService tempService(SERVICE_UUID);
BLECharacteristic tempChar(TEMP_CHAR_UUID);

void connectCallback(uint16_t conn_handle) {
  Serial.println("[SERVER] Client connecté !");
}

void disconnectCallback(uint16_t conn_handle, uint8_t reason) {
  Serial.println("[SERVER] Client déconnecté");
}

void setup() {
  CircuitPlayground.begin();
  Serial.begin(115200);
  delay(2000);
  
  Serial.println("[SERVER] Démarrage du capteur de température...");
  
  // Configuration BLE en mode Peripheral (Serveur)
  Bluefruit.begin();
  Bluefruit.setName(SYSTEM_NAME);
  Bluefruit.setTxPower(8);
  
  // Callbacks de connexion
  Bluefruit.Periph.setConnectCallback(connectCallback);
  Bluefruit.Periph.setDisconnectCallback(disconnectCallback);
  
  // ORDRE IMPORTANT : Service -> Caractéristique -> Advertising
  
  // 1. Démarrer le service
  tempService.begin();
  Serial.println("[SERVER] Service 0x1001 créé");
  
  // 2. Configurer la caractéristique
  tempChar.setProperties(CHR_PROPS_READ | CHR_PROPS_NOTIFY);
  tempChar.setPermission(SECMODE_OPEN, SECMODE_NO_ACCESS);
  tempChar.setFixedLen(2);
  tempChar.begin();
  Serial.println("[SERVER] Caractéristique 0x2001 créée");
  
  // 3. Configuration de l'advertising
  Bluefruit.Advertising.addFlags(BLE_GAP_ADV_FLAGS_LE_ONLY_GENERAL_DISC_MODE);
  Bluefruit.Advertising.addTxPower();
  Bluefruit.Advertising.addService(tempService);
  Bluefruit.Advertising.addName();
  Bluefruit.Advertising.restartOnDisconnect(true);
  Bluefruit.Advertising.setInterval(32, 244);  // en unités de 0.625 ms
  Bluefruit.Advertising.setFastTimeout(30);
  Bluefruit.Advertising.start(0);
  
  Serial.println("[SERVER] Advertising démarré - En attente de connexion...");
}

void loop() {
  // Lecture de la température
  float temp = CircuitPlayground.temperature();
  
  // Encodage en int16 (température * 100)
  int16_t temp_enc = (int16_t)(temp * 100);
  uint8_t temp_data[2];
  temp_data[0] = (uint8_t)(temp_enc & 0xFF);
  temp_data[1] = (uint8_t)((temp_enc >> 8) & 0xFF);
  
  // Envoi si client connecté ET notifications activées
  if (Bluefruit.connected()) {
    if (tempChar.notifyEnabled()) {
      if (tempChar.notify(temp_data, sizeof(temp_data))) {
        Serial.print("[OK] Temp envoyée : ");
        Serial.print(temp);
        Serial.println(" °C");
      } else {
        Serial.println("[ERROR] Échec notify");
      }
    } else {
      Serial.println("[ATTENTE] Notifications non activées");
    }
  }
  
  delay(1000);
}
