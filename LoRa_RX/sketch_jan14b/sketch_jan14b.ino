/*
 * ESP32 LoRa Receiver with LED Control
 * Receives wireless commands and controls LEDs accordingly
 */

#include <SPI.h>
#include <LoRa.h>

// ========== LoRa Pin Definitions ==========
#define LORA_SCK 18
#define LORA_MISO 19
#define LORA_MOSI 23
#define LORA_SS 5
#define LORA_RST 14
#define LORA_DIO0 2

// ========== LED Pin Definitions ==========
#define LED_HALL 12           // Hall effect LED
#define LED_ULTRASONIC 27     // Ultrasonic LED

// ========== Configuration Constants ==========
#define LORA_FREQUENCY 433E6      // Must match transmitter
#define LORA_SYNC_WORD 0x34       // Must match transmitter

// ========== Statistics ==========
unsigned long packetsReceived = 0;
unsigned long lastPacketTime = 0;
int rssiValue = 0;
float snrValue = 0;

void setup() {
  // Initialize Serial Monitor
  Serial.begin(115200);
  delay(1000);
  
  Serial.println("\n========================================");
  Serial.println("   ESP32 LoRa RECEIVER Starting...    ");
  Serial.println("========================================\n");
  
  // Configure LED Pins
  pinMode(LED_HALL, OUTPUT);
  pinMode(LED_ULTRASONIC, OUTPUT);
  digitalWrite(LED_HALL, LOW);
  digitalWrite(LED_ULTRASONIC, LOW);
  
  Serial.println("LEDs initialized (OFF)");
  
  // Initialize LoRa
  Serial.println("Initializing LoRa Module...");
  
  // Setup LoRa pins
  SPI.begin(LORA_SCK, LORA_MISO, LORA_MOSI, LORA_SS);
  LoRa.setPins(LORA_SS, LORA_RST, LORA_DIO0);
  
  // Start LoRa
  if (!LoRa.begin(LORA_FREQUENCY)) {
    Serial.println("LoRa initialization FAILED!");
    Serial.println("Check connections:");
    Serial.println("   - VCC to 3.3V");
    Serial.println("   - GND to GND");
    Serial.println("   - SCK to GPIO 18");
    Serial.println("   - MISO to GPIO 19");
    Serial.println("   - MOSI to GPIO 23");
    Serial.println("   - NSS to GPIO 5");
    Serial.println("   - RST to GPIO 14");
    Serial.println("   - DIO0 to GPIO 2");
    while (1);  // Halt
  }
  
  // Configure LoRa parameters (must match transmitter)
  LoRa.setSyncWord(LORA_SYNC_WORD);
  LoRa.setSpreadingFactor(7);
  LoRa.setSignalBandwidth(125E3);
  LoRa.setCodingRate4(5);
  
  Serial.println("LoRa initialized successfully!");
  Serial.print("Frequency: ");
  Serial.print(LORA_FREQUENCY / 1E6);
  Serial.println(" MHz");
  Serial.print("Sync Word: 0x");
  Serial.println(LORA_SYNC_WORD, HEX);
  
  Serial.println("\n System Ready - Listening for packets...\n");
  Serial.println("Legend: H=Hall LED, U=Ultrasonic LED");
  Serial.println("----------------------------------------");
  
  // Test LEDs on startup
  testLeds();
}

void loop() {
  // Check for incoming LoRa packets
  int packetSize = LoRa.parsePacket();
  
  if (packetSize) {
    // Packet received!
    packetsReceived++;
    lastPacketTime = millis();
    
    // Read packet
    String receivedData = "";
    while (LoRa.available()) {
      receivedData += (char)LoRa.read();
    }
    
    // Get signal quality
    rssiValue = LoRa.packetRssi();
    snrValue = LoRa.packetSnr();
    
    // Display packet info
    Serial.println("\n ═══════════════════════════════════");
    Serial.print("   Packet #");
    Serial.println(packetsReceived);
    Serial.print("   Data: ");
    Serial.println(receivedData);
    Serial.print("   RSSI: ");
    Serial.print(rssiValue);
    Serial.print(" dBm  |  SNR: ");
    Serial.print(snrValue);
    Serial.println(" dB");
    
    // Parse and execute command
    parseCommand(receivedData);
    
    Serial.println("═══════════════════════════════════");
    
  } else {
    // No packet - periodic status update every 10 seconds
    static unsigned long lastStatusUpdate = 0;
    if (millis() - lastStatusUpdate > 10000) {
      printStatus();
      lastStatusUpdate = millis();
    }
  }
  
  delay(10);  // Small delay for stability
}

void parseCommand(String data) {
  // Expected format: "H:1" or "U:0"
  // H = Hall LED, U = Ultrasonic LED
  // 1 = ON, 0 = OFF
  
  if (data.length() < 3) {
    Serial.println("    Invalid packet format");
    return;
  }
  
  char ledType = data.charAt(0);
  char separator = data.charAt(1);
  char statusChar = data.charAt(2);
  
  if (separator != ':') {
    Serial.println("    Invalid separator");
    return;
  }
  
  bool ledStatus = (statusChar == '1');
  
  // Execute command
  if (ledType == 'H') {
    digitalWrite(LED_HALL, ledStatus ? HIGH : LOW);
    Serial.print("    Hall LED → ");
    Serial.println(ledStatus ? "ON ✓" : "OFF ✓");
  } 
  else if (ledType == 'U') {
    digitalWrite(LED_ULTRASONIC, ledStatus ? HIGH : LOW);
    Serial.print("    Ultrasonic LED → ");
    Serial.println(ledStatus ? "ON ✓" : "OFF ✓");
  } 
  else {
    Serial.print("     Unknown LED type: ");
    Serial.println(ledType);
  }
}

void printStatus() {
  Serial.println("\n ═══════════ STATUS UPDATE ═══════════");
  Serial.print("   Total packets received: ");
  Serial.println(packetsReceived);
  
  if (packetsReceived > 0) {
    unsigned long timeSinceLastPacket = (millis() - lastPacketTime) / 1000;
    Serial.print("   Last packet: ");
    Serial.print(timeSinceLastPacket);
    Serial.println(" seconds ago");
    Serial.print("   Last RSSI: ");
    Serial.print(rssiValue);
    Serial.print(" dBm  |  Last SNR: ");
    Serial.print(snrValue);
    Serial.println(" dB");
  } else {
    Serial.println("     No packets received yet");
    Serial.println("   Check transmitter is running");
  }
  
  Serial.print("   Hall LED: ");
  Serial.println(digitalRead(LED_HALL) ? "ON" : "OFF");
  Serial.print("   Ultrasonic LED: ");
  Serial.println(digitalRead(LED_ULTRASONIC) ? "ON" : "OFF");
  Serial.println("════════════════════════════════════════\n");
}

void testLeds() {
  Serial.println(" Testing LEDs...");
  
  // Test Hall LED
  Serial.print("   Testing Hall LED... ");
  digitalWrite(LED_HALL, HIGH);sxtftggtfzXXgftgfcgtfc
  delay(500);
  digitalWrite(LED_HALL, LOW);
  Serial.println("Check");
  
  // Test Ultrasonic LED
  Serial.print("   Testing Ultrasonic LED... ");
  digitalWrite(LED_ULTRASONIC, HIGH);
  delay(500);
  digitalWrite(LED_ULTRASONIC, LOW);
  Serial.println("Check");
  
  Serial.println(" LED test complete\n");
}