#if __has_include("project_config.h")
#include "project_config.h"
#else
#include "project_config.example.h"
#endif

#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <Firebase_ESP_Client.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

FirebaseData fbdo;
FirebaseAuth auth;
FirebaseConfig config;
LiquidCrystal_I2C lcd(0x27, 20, 4);

// ================= Zone B Pins =================
const int NUM_SENSORS = 5;
const int thresholdDistance = 5; 

// Tumhari nai updated pins (I2C excluded)
const int trigPins[NUM_SENSORS] = {13, 27, 33, 18, 5};  
const int echoPins[NUM_SENSORS] = {12, 26, 32, 23, 17}; 
const int ledPins[NUM_SENSORS]  = {14, 25, 19, 4,  2};  

// ================= Network Timers & Variables =================
unsigned long lastNetworkUpdate = 0;
const long updateInterval = 3000; 

bool firestoreVehicle[NUM_SENSORS] = {false, false, false, false, false};

int zoneA_Occupied = 0; // ESP-NOW say receive hoga

typedef struct struct_message {
  int zoneA_count;
} struct_message;
struct_message incomingData;

// ESP-NOW Receive Callback
void OnDataRecv(const uint8_t * mac, const uint8_t *incomingDataPtr, int len) {
  memcpy(&incomingData, incomingDataPtr, sizeof(incomingData));
  zoneA_Occupied = incomingData.zoneA_count;
}

// ================= Functions =================
long getDistance(int trigPin, int echoPin);
void tokenStatusCallback(TokenInfo info) { Serial.printf("Token Status: %d\n", info.status); }

void readAdvanceBooking() {
  if (Firebase.Firestore.getDocument(&fbdo, FIREBASE_PROJECT_ID, "", "parkify/realtime_data")) {
    String json = fbdo.payload();
    firestoreVehicle[0] = (json.indexOf("spot6_vehicle") >= 0);
    firestoreVehicle[1] = (json.indexOf("spot7_vehicle") >= 0);
    firestoreVehicle[2] = (json.indexOf("spot8_vehicle") >= 0);
    firestoreVehicle[3] = (json.indexOf("spot9_vehicle") >= 0);
    firestoreVehicle[4] = (json.indexOf("spot10_vehicle") >= 0);
  }
}

void deleteVehicleField(String fieldName) {
  String payload = "{ \"fields\": {} }";
  Firebase.Firestore.patchDocument(&fbdo, FIREBASE_PROJECT_ID, "", "parkify/realtime_data", payload.c_str(), fieldName.c_str());
}

void updateFirebase(bool s6, bool s7, bool s8, bool s9, bool s10) {
  String payload = "{ \"fields\": {";
  payload += "\"spot6\": {\"booleanValue\":" + String(s6 ? "true" : "false") + "},";
  payload += "\"spot7\": {\"booleanValue\":" + String(s7 ? "true" : "false") + "},";
  payload += "\"spot8\": {\"booleanValue\":" + String(s8 ? "true" : "false") + "},";
  payload += "\"spot9\": {\"booleanValue\":" + String(s9 ? "true" : "false") + "},";
  payload += "\"spot10\": {\"booleanValue\":" + String(s10 ? "true" : "false") + "}";
  payload += "}}";
  Firebase.Firestore.patchDocument(&fbdo, FIREBASE_PROJECT_ID, "", "parkify/realtime_data", payload.c_str(), "spot6,spot7,spot8,spot9,spot10");
}

void updateLCDDisplay(int zoneB_OccupiedCount) {
    int totalOccupied = zoneA_Occupied + zoneB_OccupiedCount; 
    int availableSpots = 10 - totalOccupied; 

    lcd.setCursor(0, 0); lcd.print("=== SMART PARKING ==");
    lcd.setCursor(0, 1); lcd.print("Total Spots: 10     ");
    
    lcd.setCursor(0, 2); 
    lcd.print("Filled: "); lcd.print(totalOccupied); 
    lcd.print("  Free: "); lcd.print(availableSpots); 
    lcd.print("   ");

    lcd.setCursor(0, 3);
    if (availableSpots == 0) {
        lcd.print(">> STATUS: FULL!  <<");
    } else {
        lcd.print(">> WELCOME IN!    <<");
    }
}

long getDistance(int trigPin, int echoPin) {
    digitalWrite(trigPin, LOW); delayMicroseconds(2);
    digitalWrite(trigPin, HIGH); delayMicroseconds(10);
    digitalWrite(trigPin, LOW);
    return (pulseIn(echoPin, HIGH, 30000) * 0.034 / 2);
}

// ================= Setup =================
void setup() {
    Serial.begin(115200);
    
    Wire.begin(21, 22);
    Wire.setClock(100000);
    lcd.init(); lcd.backlight();
    lcd.setCursor(0, 0); lcd.print("SYSTEM BOOTING...");

    for(int i = 0; i < NUM_SENSORS; i++) {
        pinMode(trigPins[i], OUTPUT); pinMode(echoPins[i], INPUT);
        pinMode(ledPins[i], OUTPUT); digitalWrite(ledPins[i], LOW); 
    }
    
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    lcd.setCursor(0, 1); lcd.print("Connecting WiFi...");
    while (WiFi.status() != WL_CONNECTED) { delay(500); }

    if (esp_now_init() == ESP_OK) {
        esp_now_register_recv_cb(OnDataRecv); 
    }

    config.api_key = API_KEY;
    config.token_status_callback = tokenStatusCallback;
    Firebase.signUp(&config, &auth, "", "");
    Firebase.begin(&config, &auth);
    Firebase.reconnectWiFi(true);
    
    lcd.clear();
}

// ================= Loop =================
void loop() {
    unsigned long currentMillis = millis();

    if (currentMillis - lastNetworkUpdate >= updateInterval) {
        lastNetworkUpdate = currentMillis;
        
        readAdvanceBooking(); // Check App Data for spots 6-10
        
        bool occupied[NUM_SENSORS];
        int zoneB_OccupiedCount = 0;

        for (int i = 0; i < NUM_SENSORS; i++) {
            long distance = getDistance(trigPins[i], echoPins[i]);
            bool physicallyOccupied = (distance > 0 && distance <= thresholdDistance);

            if (firestoreVehicle[i] && !physicallyOccupied) {
                occupied[i] = true; // Booked via App
            } else {
                occupied[i] = physicallyOccupied;
                if (firestoreVehicle[i] && physicallyOccupied) {
                    deleteVehicleField("spot" + String(i + 6) + "_vehicle"); // Clear booking (Spots 6-10)
                }
            }

            if (occupied[i]) {
                digitalWrite(ledPins[i], HIGH); 
                zoneB_OccupiedCount++;
            } else {
                digitalWrite(ledPins[i], LOW);  
            }
            delay(30); 
        }

        updateLCDDisplay(zoneB_OccupiedCount);
        updateFirebase(occupied[0], occupied[1], occupied[2], occupied[3], occupied[4]);
    }
}