#include <esp_now.h>
#include <WiFi.h>
#include "DHT.h"

// --- Configuration ---
#define DHTPIN 5
#define DHTTYPE DHT11
#define MOISTURE_AO_PIN 32
#define SLAVE_ID 1 // Change this for each unique slave (1, 2, 3...)

// REPLACE WITH YOUR MASTER'S MAC ADDRESS
uint8_t masterAddress[] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}; 

DHT dht(DHTPIN, DHTTYPE);

// --- Data Structure (Must match Master exactly) ---
struct SlaveTelemetry {
    int slaveID;
    float humidity;
    float temperature;
    float waterFlow; // Placeholder or read from actual flow sensor
} myData;

// Callback when data is sent
void OnDataSent(const uint8_t *mac_addr, esp_now_send_status_t status) {
    Serial.print("\r\nLast Packet Send Status:\t");
    Serial.println(status == ESP_NOW_SEND_SUCCESS ? "Delivery Success" : "Delivery Fail");
}

void setup() {
    Serial.begin(115200);
    
    // Initialize Sensors
    dht.begin();
    pinMode(MOISTURE_AO_PIN, INPUT);

    // Set device as a Wi-Fi Station
    WiFi.mode(WIFI_STA);

    // Init ESP-NOW
    if (esp_now_init() != ESP_OK) {
        Serial.println("Error initializing ESP-NOW");
        return;
    }

    // Register peer (The Master)
    esp_now_register_send_cb(OnDataSent);
    
    esp_now_peer_info_t peerInfo;
    memcpy(peerInfo.peer_addr, masterAddress, 6);
    peerInfo.channel = 0;  
    peerInfo.encrypt = false;
    
    if (esp_now_add_peer(&peerInfo) != ESP_OK) {
        Serial.println("Failed to add peer");
        return;
    }
}

void loop() {
    // 1. Gather Data
    float h = dht.readHumidity();
    float t = dht.readTemperature();
    int rawMoisture = analogRead(MOISTURE_AO_PIN);

    // Check if readings are valid
    if (isnan(h) || isnan(t)) {
        Serial.println("DHT failure!");
        delay(2000);
        return;
    }

    // 2. Map moisture to percentage (Assuming 4095 is dry, ~1500 is wet)
    // You may need to calibrate these values based on your specific soil sensor
    float moisturePercent = map(rawMoisture, 4095, 1500, 0, 100);
    moisturePercent = constrain(moisturePercent, 0, 100);

    // 3. Prepare Struct
    myData.slaveID = SLAVE_ID;
    myData.humidity = moisturePercent; // Master uses 'humidity' field for soil moisture
    myData.temperature = t;
    myData.waterFlow = 0.0; // Set this if you add a flow sensor later

    // 4. Send via ESP-NOW
    esp_err_t result = esp_now_send(masterAddress, (uint8_t *) &myData, sizeof(myData));
   
    if (result == ESP_OK) {
        Serial.printf("Sent from Slave %d: Temp %.1f, Soil %.1f%%\n", SLAVE_ID, t, moisturePercent);
    } else {
        Serial.println("Error sending the data");
    }

    // Wait 10 seconds before next reading
    delay(10000); 
}