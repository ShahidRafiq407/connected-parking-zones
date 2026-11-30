#if __has_include("project_config.h")
#include "project_config.h"
#else
#include "project_config.example.h"
#endif

static bool hasZoneBPeer() {
    const unsigned char bytes[] = {ZONE_B_PEER_MAC_BYTES};
    for (unsigned char byte : bytes) {
        if (byte != 0) return true;
    }
    return false;
}

#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <Firebase_ESP_Client.h>
#include <ESP32Servo.h>

FirebaseData fbdo;
FirebaseAuth auth;
FirebaseConfig config;

// ================= Zone A Pins =================
const int NUM_SENSORS = 5;
const int thresholdDistance = 5;

// Tumhari Zone A ki working pins
const int trigPins[NUM_SENSORS] = {13, 27, 33, 18, 21};
const int echoPins[NUM_SENSORS] = {12, 26, 32, 23, 22};
const int ledPins[NUM_SENSORS]  = {14, 25, 19, 4, 2};

const int IR_ENTRY_PIN = 17; 
const int IR_EXIT_PIN = 16;  
const int SERVO_PIN = 15;    

Servo myServo;             
unsigned long gateOpenStartTime = 0; 
const long gateHoldDuration = 3000;   
bool isGateOpen = false;             

// ================= Network Timers & Variables =================
unsigned long lastNetworkUpdate = 0;
const long updateInterval = 3000; // 3 seconds interval to save Firebase Quota

bool firestoreVehicle[NUM_SENSORS] = {false, false, false, false, false};

// ESP-NOW Broadcast Address
uint8_t broadcastAddress[] = {ZONE_B_PEER_MAC_BYTES};
esp_now_peer_info_t peerInfo;

typedef struct struct_message {
  int zoneA_count;
} struct_message;
struct_message myData;

// ================= Functions =================
long getDistance(int trigPin, int echoPin);
void tokenStatusCallback(TokenInfo info) { Serial.printf("Token Status: %d\n", info.status); }

void readAdvanceBooking() {
  if (Firebase.Firestore.getDocument(&fbdo, FIREBASE_PROJECT_ID, "", "parkify/realtime_data")) {
    String json = fbdo.payload();
    firestoreVehicle[0] = (json.indexOf("spot1_vehicle") >= 0);
    firestoreVehicle[1] = (json.indexOf("spot2_vehicle") >= 0);
    firestoreVehicle[2] = (json.indexOf("spot3_vehicle") >= 0);
    firestoreVehicle[3] = (json.indexOf("spot4_vehicle") >= 0);
    firestoreVehicle[4] = (json.indexOf("spot5_vehicle") >= 0);
  }
}

void deleteVehicleField(String fieldName) {
  String payload = "{ \"fields\": {} }";
  Firebase.Firestore.patchDocument(&fbdo, FIREBASE_PROJECT_ID, "", "parkify/realtime_data", payload.c_str(), fieldName.c_str());
}

void updateFirebase(bool s1, bool s2, bool s3, bool s4, bool s5) {
  String payload = "{ \"fields\": {";
  payload += "\"spot1\": {\"booleanValue\":" + String(s1 ? "true" : "false") + "},";
  payload += "\"spot2\": {\"booleanValue\":" + String(s2 ? "true" : "false") + "},";
  payload += "\"spot3\": {\"booleanValue\":" + String(s3 ? "true" : "false") + "},";
  payload += "\"spot4\": {\"booleanValue\":" + String(s4 ? "true" : "false") + "},";
  payload += "\"spot5\": {\"booleanValue\":" + String(s5 ? "true" : "false") + "}";
  payload += "}}";
  Firebase.Firestore.patchDocument(&fbdo, FIREBASE_PROJECT_ID, "", "parkify/realtime_data", payload.c_str(), "spot1,spot2,spot3,spot4,spot5");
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

  pinMode(IR_ENTRY_PIN, INPUT); 
  pinMode(IR_EXIT_PIN, INPUT);
  myServo.attach(SERVO_PIN); 
  myServo.write(90);

  for (int i = 0; i < NUM_SENSORS; i++) {
    pinMode(trigPins[i], OUTPUT); 
    pinMode(echoPins[i], INPUT);
    pinMode(ledPins[i], OUTPUT); 
    digitalWrite(ledPins[i], LOW);
  }

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  while (WiFi.status() != WL_CONNECTED) { delay(500); }

  if (hasZoneBPeer() && esp_now_init() == ESP_OK) {
      memcpy(peerInfo.peer_addr, broadcastAddress, 6);
      peerInfo.channel = 0;  
      peerInfo.encrypt = false;
      esp_now_add_peer(&peerInfo);
  }

  config.api_key = API_KEY;
  config.token_status_callback = tokenStatusCallback;
  Firebase.signUp(&config, &auth, "", "");
  Firebase.begin(&config, &auth);
  Firebase.reconnectWiFi(true);
}

// ================= Loop =================
void loop() {
  unsigned long currentMillis = millis();

  // 1. FAST GATE LOGIC
  int entryStatus = digitalRead(IR_ENTRY_PIN);
  int exitStatus = digitalRead(IR_EXIT_PIN);
  if (entryStatus == LOW || exitStatus == LOW) {
      if (!isGateOpen) { myServo.write(0); isGateOpen = true; }
      gateOpenStartTime = currentMillis; 
  } 
  if (isGateOpen && (currentMillis - gateOpenStartTime >= gateHoldDuration)) {
      myServo.write(90); isGateOpen = false;            
  }

  // 2. NETWORK & SENSOR LOGIC (Runs every 3 seconds to avoid lag)
  if (currentMillis - lastNetworkUpdate >= updateInterval) {
      lastNetworkUpdate = currentMillis;
      
      readAdvanceBooking(); // Check App Data
      
      bool occupied[NUM_SENSORS];
      int zoneA_OccupiedCount = 0;

      for (int i = 0; i < NUM_SENSORS; i++) {
        long distance = getDistance(trigPins[i], echoPins[i]);
        bool physicallyOccupied = (distance > 0 && distance <= thresholdDistance);

        if (firestoreVehicle[i] && !physicallyOccupied) {
          occupied[i] = true; // Booked via App
        } else {
          occupied[i] = physicallyOccupied;
          if (firestoreVehicle[i] && physicallyOccupied) {
            deleteVehicleField("spot" + String(i + 1) + "_vehicle"); // Car arrived, clear booking
          }
        }

        if (occupied[i]) {
          digitalWrite(ledPins[i], HIGH);
          zoneA_OccupiedCount++;
        } else {
          digitalWrite(ledPins[i], LOW);
        }
        delay(30);
      }

      // Send to Zone B via ESP-NOW
      myData.zoneA_count = zoneA_OccupiedCount;
      if (hasZoneBPeer()) esp_now_send(broadcastAddress, (uint8_t *) &myData, sizeof(myData));

      // Update Firebase
      updateFirebase(occupied[0], occupied[1], occupied[2], occupied[3], occupied[4]);
  }
}