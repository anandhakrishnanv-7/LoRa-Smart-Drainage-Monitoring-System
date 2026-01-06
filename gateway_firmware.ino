/*
 * Smart Drainage Monitoring System - Gateway
 * 
 * Hardware:
 * - ESP32
 * - SX1278 LoRa Module (433MHz)
 * - USB connection to computer
 * 
 * Function:
 * - Receives data from multiple sensor nodes via LoRa
 * - Forwards data to computer via Serial (USB)
 * - Computer runs Python server for web dashboard
 */

#include <SPI.h>
#include <LoRa.h>

// ========== PIN DEFINITIONS ==========
// LoRa Module SX1278
#define LORA_SCK 18
#define LORA_MISO 19
#define LORA_MOSI 23
#define LORA_CS 5
#define LORA_RST 14
#define LORA_DIO0 2

// Status LED
#define LED_PIN 2

// ========== CONSTANTS ==========
#define LORA_FREQUENCY 433E6           // 433MHz
#define LORA_BANDWIDTH 125E3           // 125kHz
#define LORA_SPREADING_FACTOR 7        // SF7 (must match nodes!)
#define SERIAL_BAUD 115200

// ========== GLOBAL VARIABLES ==========
unsigned long packetsReceived = 0;
unsigned long lastPacketTime = 0;
int lastRSSI = 0;
float lastSNR = 0;

// ========== SETUP ==========
void setup() {
  // Initialize Serial for communication with computer
  Serial.begin(SERIAL_BAUD);
  delay(1000);
  
  Serial.println("=================================");
  Serial.println("Smart Drainage Gateway");
  Serial.println("=================================");
  
  // Initialize LED
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);
  
  // Initialize LoRa
  SPI.begin(LORA_SCK, LORA_MISO, LORA_MOSI, LORA_CS);
  LoRa.setPins(LORA_CS, LORA_RST, LORA_DIO0);
  
  Serial.print("Initializing LoRa...");
  if (!LoRa.begin(LORA_FREQUENCY)) {
    Serial.println("FAILED!");
    Serial.println("Check LoRa module connections!");
    while (1) {
      digitalWrite(LED_PIN, !digitalRead(LED_PIN));
      delay(100);
    }
  }
  
  // Configure LoRa (must match nodes!)
  LoRa.setSpreadingFactor(LORA_SPREADING_FACTOR);
  LoRa.setSignalBandwidth(LORA_BANDWIDTH);
  LoRa.setSyncWord(0x12);  // Must match nodes!
  
  Serial.println("OK");
  Serial.print("Frequency: ");
  Serial.print(LORA_FREQUENCY / 1E6);
  Serial.println(" MHz");
  Serial.print("Spreading Factor: SF");
  Serial.println(LORA_SPREADING_FACTOR);
  
  Serial.println("=================================");
  Serial.println("Gateway Ready - Listening...");
  Serial.println("=================================\n");
  
  // Success blink
  for (int i = 0; i < 5; i++) {
    digitalWrite(LED_PIN, HIGH);
    delay(100);
    digitalWrite(LED_PIN, LOW);
    delay(100);
  }
}

// ========== MAIN LOOP ==========
void loop() {
  // Check for incoming LoRa packets
  int packetSize = LoRa.parsePacket();
  
  if (packetSize) {
    // LED on when receiving
    digitalWrite(LED_PIN, HIGH);
    
    // Read the packet
    String received = "";
    while (LoRa.available()) {
      received += (char)LoRa.read();
    }
    
    // Get signal quality metrics
    lastRSSI = LoRa.packetRssi();
    lastSNR = LoRa.packetSnr();
    lastPacketTime = millis();
    packetsReceived++;
    
    // Forward to Serial (Python server will read this)
    Serial.println(received);
    
    // Print debug info to Serial (commented out for production)
    // Uncomment these lines for debugging:
    /*
    Serial.print("RSSI: ");
    Serial.print(lastRSSI);
    Serial.print(" | SNR: ");
    Serial.print(lastSNR);
    Serial.print(" | Packets: ");
    Serial.println(packetsReceived);
    */
    
    // LED off
    digitalWrite(LED_PIN, LOW);
  }
  
  // Optional: Send gateway status periodically
  // sendGatewayStatus();
  
  delay(10);
}

// ========== HELPER FUNCTIONS ==========

// Send gateway status (optional - uncomment if needed)
/*
void sendGatewayStatus() {
  static unsigned long lastStatus = 0;
  const unsigned long STATUS_INTERVAL = 60000;  // Every 60 seconds
  
  if (millis() - lastStatus >= STATUS_INTERVAL) {
    Serial.print("GATEWAY_STATUS,");
    Serial.print("PACKETS:");
    Serial.print(packetsReceived);
    Serial.print(",LAST_RSSI:");
    Serial.print(lastRSSI);
    Serial.print(",LAST_SNR:");
    Serial.print(lastSNR);
    Serial.print(",UPTIME:");
    Serial.println(millis() / 1000);
    
    lastStatus = millis();
  }
}
*/

// Test transmission (useful for debugging)
// Call this in setup() to verify LoRa is working
void testTransmission() {
  Serial.println("Sending test packet...");
  
  LoRa.beginPacket();
  LoRa.print("GATEWAY_TEST");
  LoRa.endPacket();
  
  Serial.println("Test packet sent!");
  delay(1000);
}

// ========== MONITORING FUNCTIONS ==========
// These can be called from Serial commands for debugging

void printLoRaConfig() {
  Serial.println("=================================");
  Serial.println("LoRa Configuration:");
  Serial.print("Frequency: ");
  Serial.print(LORA_FREQUENCY / 1E6);
  Serial.println(" MHz");
  Serial.print("Bandwidth: ");
  Serial.print(LORA_BANDWIDTH / 1E3);
  Serial.println(" kHz");
  Serial.print("Spreading Factor: SF");
  Serial.println(LORA_SPREADING_FACTOR);
  Serial.print("Sync Word: 0x");
  Serial.println(0x12, HEX);
  Serial.println("=================================");
}

void printStats() {
  Serial.println("=================================");
  Serial.println("Gateway Statistics:");
  Serial.print("Packets Received: ");
  Serial.println(packetsReceived);
  Serial.print("Uptime: ");
  Serial.print(millis() / 1000);
  Serial.println(" seconds");
  if (lastPacketTime > 0) {
    Serial.print("Time Since Last Packet: ");
    Serial.print((millis() - lastPacketTime) / 1000);
    Serial.println(" seconds");
    Serial.print("Last RSSI: ");
    Serial.print(lastRSSI);
    Serial.println(" dBm");
    Serial.print("Last SNR: ");
    Serial.print(lastSNR);
    Serial.println(" dB");
  }
  Serial.println("=================================");
}

// ========== SERIAL COMMAND HANDLER ==========
// You can send commands via Serial Monitor for debugging
void handleSerialCommands() {
  if (Serial.available()) {
    String command = Serial.readStringUntil('\n');
    command.trim();
    
    if (command == "STATUS") {
      printStats();
    } else if (command == "CONFIG") {
      printLoRaConfig();
    } else if (command == "TEST") {
      testTransmission();
    } else if (command == "RESET") {
      Serial.println("Resetting gateway...");
      ESP.restart();
    } else {
      Serial.println("Unknown command. Available: STATUS, CONFIG, TEST, RESET");
    }
  }
}

// Add this to loop() if you want command handling:
// handleSerialCommands();