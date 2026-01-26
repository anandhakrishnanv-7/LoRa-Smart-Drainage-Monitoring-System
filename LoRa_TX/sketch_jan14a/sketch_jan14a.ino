/*
 * ESP32 LoRa Transmitter with Hall Effect & Ultrasonic Sensors
 * Reads sensors and transmits LED control commands wirelessly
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

// ========== Sensor Pin Definitions ==========
#define HALL_SENSOR_PIN 13
#define TRIG_PIN 25
#define ECHO_PIN 26

// ========== Configuration Constants ==========
#define LORA_FREQUENCY 433E6      // 433 MHz (change to 915E6 for US)
#define LORA_SYNC_WORD 0x34       // Sync word for network isolation
#define DETECTION_WINDOW 5000     // 5 seconds
#define MIN_DETECTIONS 3          // Minimum magnetic detections
#define DISTANCE_THRESHOLD 10     // Distance threshold in cm

// ========== Global Variables ==========
volatile int magneticDetectionCount = 0;
unsigned long windowStartTime = 0;
int lastHallState = LOW;
long duration;
int distance;

// LED Status to transmit
bool hallLedStatus = false;
bool ultrasonicLedStatus = false;

void setup() {
  // Initialize Serial Monitor
  Serial.begin(115200);
  delay(1000);
  
  Serial.println("\n========================================");
  Serial.println("  ESP32 LoRa TRANSMITTER Starting...  ");
  Serial.println("========================================\n");
  
  // Configure Sensor Pins
  pinMode(HALL_SENSOR_PIN, INPUT);
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  
  // Initialize LoRa
  Serial.println(" Initializing LoRa Module...");
  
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
  
  // Configure LoRa parameters
  LoRa.setSyncWord(LORA_SYNC_WORD);
  LoRa.setSpreadingFactor(7);       // SF7 (faster, shorter range)
  LoRa.setSignalBandwidth(125E3);   // 125 kHz
  LoRa.setCodingRate4(5);           // 4/5 coding rate
  LoRa.setTxPower(20);              // 20 dBm (max power)
  
  Serial.println("LoRa initialized successfully!");
  Serial.print("Frequency: ");
  Serial.print(LORA_FREQUENCY / 1E6);
  Serial.println(" MHz");
  Serial.print("Sync Word: 0x");
  Serial.println(LORA_SYNC_WORD, HEX);
  
  // Initialize timing
  windowStartTime = millis();
  
  Serial.println("\n System Ready - Starting sensor monitoring...\n");
  Serial.println("Legend: H=Hall LED, U=Ultrasonic LED");
  Serial.println("----------------------------------------");
}

void loop() {
  // ========== HALL EFFECT SENSOR LOGIC ==========
  
  int currentHallState = digitalRead(HALL_SENSOR_PIN);
  
  // Detect magnet (falling edge: HIGH → LOW)
  if (lastHallState == HIGH && currentHallState == LOW) {
    magneticDetectionCount++;
    Serial.print(" Magnet detected! Count: ");
    Serial.print(magneticDetectionCount);
    Serial.print("/");
    Serial.println(MIN_DETECTIONS);
  }
  
  lastHallState = currentHallState;
  
  // Check if 5-second window elapsed
  if (millis() - windowStartTime >= DETECTION_WINDOW) {
    Serial.println("\n  5-second window complete");
    Serial.print("   Total detections: ");
    Serial.println(magneticDetectionCount);
    
    if (magneticDetectionCount < MIN_DETECTIONS) {
      hallLedStatus = true;  // LOW activity - LED should be ON
      Serial.println("     LOW magnetic activity → Hall LED ON");
    } else {
      hallLedStatus = false; // Normal activity - LED OFF
      Serial.println("    Normal magnetic activity → Hall LED OFF");
    }
    
    // Transmit hall LED status
    transmitLedStatus('H', hallLedStatus);
    
    // Reset for next window
    magneticDetectionCount = 0;
    windowStartTime = millis();
    Serial.println("   Starting new window...\n");
  }
  
  // ========== ULTRASONIC SENSOR LOGIC ==========
  
  // Trigger pulse
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);
  
  // Read echo
  duration = pulseIn(ECHO_PIN, HIGH, 30000);
  distance = duration * 0.034 / 2;
  
  bool newUltrasonicStatus = false;
  
  // Check distance
  if (distance > 0 && distance <= 400) {
    if (distance <= DISTANCE_THRESHOLD) {
      newUltrasonicStatus = true;
      Serial.print(" Obstacle at ");
      Serial.print(distance);
      Serial.println(" cm → Ultrasonic LED ON");
    }
    
    // Transmit only if status changed
    if (newUltrasonicStatus != ultrasonicLedStatus) {
      ultrasonicLedStatus = newUltrasonicStatus;
      transmitLedStatus('U', ultrasonicLedStatus);
    }
  }
  
  delay(100);  // Stability delay
}

void transmitLedStatus(char ledType, bool status) {
  // Prepare packet: "H:1" or "U:0"
  String packet = String(ledType) + ":" + String(status ? "1" : "0");
  
  Serial.print(" Transmitting: ");
  Serial.print(packet);
  
  // Begin LoRa packet
  LoRa.beginPacket();
  LoRa.print(packet);
  LoRa.endPacket();
  
  Serial.println("  Sent");
  
  // Small delay between transmissions
  delay(50);
}