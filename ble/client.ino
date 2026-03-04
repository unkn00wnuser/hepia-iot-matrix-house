// CLIENT BLE - Réception de 2 capteurs de température simultanément
#include <bluefruit.h>
#include <Adafruit_CircuitPlayground.h>

#define SYSTEM_NAME "MyHouse"
#define SERVICE_UUID 0x1001
#define TEMP_CHAR_UUID 0x2001
#define MAX_SENSORS 3

// Structure pour gérer chaque capteur
typedef struct {
  uint16_t conn_handle;
  BLEClientService service;
  BLEClientCharacteristic characteristic;
  bool connected;
  char name[32];
} Sensor_t;

Sensor_t sensors[MAX_SENSORS] = {
  {BLE_CONN_HANDLE_INVALID, BLEClientService(SERVICE_UUID), BLEClientCharacteristic(TEMP_CHAR_UUID), false, "Capteur 1"},
  {BLE_CONN_HANDLE_INVALID, BLEClientService(SERVICE_UUID), BLEClientCharacteristic(TEMP_CHAR_UUID), false, "Capteur 2"},
  {BLE_CONN_HANDLE_INVALID, BLEClientService(SERVICE_UUID), BLEClientCharacteristic(TEMP_CHAR_UUID), false, "Capteur 3"},
};

int connectedCount = 0;

// Trouve un slot libre pour un nouveau capteur
int findFreeSlot() {
  for (int i = 0; i < MAX_SENSORS; i++) {
    if (!sensors[i].connected) {
      return i;
    }
  }
  return -1;
}

// Trouve le capteur par son conn_handle
int findSensorByHandle(uint16_t conn_handle) {
  for (int i = 0; i < MAX_SENSORS; i++) {
    if (sensors[i].connected && sensors[i].conn_handle == conn_handle) {
      return i;
    }
  }
  return -1;
}

// Callback quand on reçoit une température
void tempNotifyCallback(BLEClientCharacteristic* chr, uint8_t* data, uint16_t len) {
  if (len == 2) {
    // Trouver quel capteur a envoyé cette donnée
    uint16_t conn_handle = chr->connHandle();
    int sensorIndex = findSensorByHandle(conn_handle);
    
    if (sensorIndex >= 0) {
      int16_t raw = data[0] | (data[1] << 8);
      float temp = raw / 100.0;
      Serial.print("[");
      Serial.print(sensors[sensorIndex].name);
      Serial.print("] Température : ");
      Serial.print(temp);
      Serial.println(" °C");
    }
  }
}

// Callback de connexion
void connectCallback(uint16_t conn_handle) {
  int slot = findFreeSlot();
  if (slot < 0) {
    Serial.println("[CLIENT] ERREUR: Tous les slots sont occupés");
    Bluefruit.disconnect(conn_handle);
    return;
  }
  
  sensors[slot].conn_handle = conn_handle;
  
  Serial.print("[CLIENT] Connexion à ");
  Serial.print(sensors[slot].name);
  Serial.println("...");
  
  delay(200);
  
  // Découverte du service
  if (!sensors[slot].service.discover(conn_handle)) {
    Serial.println("[CLIENT] ERREUR: Service non trouvé");
    Bluefruit.disconnect(conn_handle);
    return;
  }
  Serial.println("[CLIENT] Service trouvé");
  
  delay(200);
  
  // Découverte de la caractéristique
  if (!sensors[slot].characteristic.discover()) {
    Serial.println("[CLIENT] ERREUR: Caractéristique non trouvée");
    Bluefruit.disconnect(conn_handle);
    return;
  }
  Serial.println("[CLIENT] Caractéristique trouvée");
  
  delay(100);
  
  // Activer les notifications
  sensors[slot].characteristic.setNotifyCallback(tempNotifyCallback);
  
  if (!sensors[slot].characteristic.enableNotify()) {
    Serial.println("[CLIENT] ERREUR: Notifications non activées");
    Bluefruit.disconnect(conn_handle);
    return;
  }
  
  sensors[slot].connected = true;
  connectedCount++;
  
  Serial.print("[CLIENT] ✓ ");
  Serial.print(sensors[slot].name);
  Serial.print(" connecté (");
  Serial.print(connectedCount);
  Serial.print("/");
  Serial.print(MAX_SENSORS);
  Serial.println(")");
  
  // Continuer le scan si on n'a pas tous les capteurs
  if (connectedCount < MAX_SENSORS) {
    Serial.println("[CLIENT] Recherche d'autres capteurs...");
    delay(500);
    Bluefruit.Scanner.start(0);
  } else {
    Serial.println("[CLIENT] ✓ Tous les capteurs connectés !");
    Bluefruit.Scanner.stop();
  }
}

// Callback de déconnexion
void disconnectCallback(uint16_t conn_handle, uint8_t reason) {
  int slot = findSensorByHandle(conn_handle);
  
  if (slot >= 0) {
    Serial.print("[CLIENT] ");
    Serial.print(sensors[slot].name);
    Serial.println(" déconnecté");
    
    sensors[slot].connected = false;
    sensors[slot].conn_handle = BLE_CONN_HANDLE_INVALID;
    connectedCount--;
  }
  
  // Relancer le scan
  delay(500);
  Bluefruit.Scanner.start(0);
}

// Callback du scan
void scanCallback(ble_gap_evt_adv_report_t* report) {
  // Ne se connecte que si on a encore des slots libres
  if (connectedCount < MAX_SENSORS) {
    Serial.println("[SCAN] Serveur trouvé, connexion...");
    Bluefruit.Scanner.stop();
    Bluefruit.Central.connect(report);
  }
}

void setup() {
  CircuitPlayground.begin();
  Serial.begin(115200);
  delay(2000);
  
  Serial.println("[CLIENT] Démarrage multi-capteurs...");
  
  // Configuration BLE - 0 périphérique, MAX_SENSORS connexions centrales
  Bluefruit.begin(0, MAX_SENSORS);
  Bluefruit.setName(SYSTEM_NAME);
  Bluefruit.setTxPower(8);
  
  // Initialiser tous les services et caractéristiques
  for (int i = 0; i < MAX_SENSORS; i++) {
    sensors[i].service.begin();
    sensors[i].characteristic.begin();
  }
  
  // Callbacks
  Bluefruit.Central.setConnectCallback(connectCallback);
  Bluefruit.Central.setDisconnectCallback(disconnectCallback);
  
  // Scanner
  Bluefruit.Scanner.setRxCallback(scanCallback);
  Bluefruit.Scanner.filterUuid(BLEUuid(SERVICE_UUID));
  Bluefruit.Scanner.useActiveScan(true);
  Bluefruit.Scanner.setInterval(160, 80);
  
  Serial.print("[CLIENT] Recherche de ");
  Serial.print(MAX_SENSORS);
  Serial.println(" capteurs...");
  Bluefruit.Scanner.start(0);
}

void loop() {
  delay(100);
}