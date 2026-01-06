/*
 * Smart Drainage Monitoring System - Sensor Node
 * 
 * Hardware:
 * - ESP32 Mini
 * - HC-SR04 Ultrasonic Sensor
 * - A3144 Hall Effect Sensor
 * - SX1278 LoRa Module (433MHz)
 * 
 * Data Format: NODE_1,LAT:19.9975,LON:73.7898,LEVEL:30.5,FLOW:25.3,BATT:85
 */

#include <SPI.h>
#include <LoRa.h>
#include <EEPROM.h>

// ========== CONFIGURATION ==========
// IMPORTANT: Change these for each node!
const char* NODE_ID = "NODE_1";        // Change to NODE_2 for second node

// GPS Coordinates (will be stored in EEPROM after injection)
// Default values (change these to your actual location)
float NODE_LATITUDE = 19.9975;         // Your latitude
float NODE_LONGITUDE = 73.7898;        // Your longitude

// ========== PIN DEFINITIONS ==========
// HC-SR04 Ultrasonic Sensor
#define TRIG_PIN 25
#define ECHO_PIN 26

// Hall Effect Sensor
#define HALL_PIN 27

// LoRa Module SX1278 (SPI pins for ESP32)
#define LORA_SCK 18
#define LORA_MISO 19
#define LORA_MOSI 23
#define LORA_CS 5
#define LORA_RST 14
#define LORA_DIO0 2

// Status LED (optional)
#define LED_PIN 2

// ========== CONSTANTS ==========
#define LORA_FREQUENCY 433E6           // 433MHz
#define LORA_BANDWIDTH 125E3           // 125kHz
#define LORA_SPREADING_FACTOR 7        // SF7 for faster transmission
#define TRANSMISSION_INTERVAL 10000    // Send data every 10 seconds

#define EEPROM_SIZE 512
#define EEPROM_ADDR_LAT 0
#define EEPROM_ADDR_LON 4
#define EEPROM_ADDR_INIT 8

// Flow calculation
#define PULSES_PER_LITER 450           // Calibration value (adjust based on your paddle wheel)
#define FLOW_CALC_INTERVAL 1000        // Calculate flow every 1 second

// ========== GLOBAL VARIABLES ==========
volatile unsigned long pulseCount = 0;
unsigned long lastFlowCalc = 0;
float currentFlowRate = 0.0;           // L/min

unsigned long lastTransmission = 0;
float batteryVoltage = 0.0;
int batteryPercent = 100;

// ========== SETUP ==========
void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 3000);  // Wait for serial, but max 3 seconds
  
  Serial.println("=================================");
  Serial.println("Smart Drainage Monitoring Node");
  Serial.println("=================================");
  Serial.print("Node ID: ");
  Serial.println(NODE_ID);
  
  // Initialize EEPROM
  EEPROM.begin(EEPROM_SIZE);
  loadGPSFromEEPROM();
  
  // Initialize pins
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  pinMode(HALL_PIN, INPUT_PULLUP);
  pinMode(LED_PIN, OUTPUT);
  
  // Setup Hall sensor interrupt
  attachInterrupt(digitalPinToInterrupt(HALL_PIN), countPulse, FALLING);
  
  // Initialize LoRa
  SPI.begin(LORA_SCK, LORA_MISO, LORA_MOSI, LORA_CS);
  LoRa.setPins(LORA_CS, LORA_RST, LORA_DIO0);
  
  Serial.print("Initializing LoRa...");
  if (!LoRa.begin(LORA_FREQUENCY)) {
    Serial.println("FAILED!");
    Serial.println("Check LoRa module connections!");
    while (1) {
      digitalWrite(LED_PIN, !digitalRead(LED_PIN));
      delay(200);
    }
  }
  
  // Configure LoRa
  LoRa.setSpreadingFactor(LORA_SPREADING_FACTOR);
  LoRa.setSignalBandwidth(LORA_BANDWIDTH);
  LoRa.setSyncWord(0x12);  // Must match gateway!
  
  Serial.println("OK");
  Serial.print("Frequency: ");
  Serial.print(LORA_FREQUENCY / 1E6);
  Serial.println(" MHz");
  
  Serial.println("=================================");
  Serial.println("System Ready!");
  Serial.println("=================================\n");
  
  // Blink LED to show ready
  for (int i = 0; i < 3; i++) {
    digitalWrite(LED_PIN, HIGH);
    delay(200);
    digitalWrite(LED_PIN, LOW);
    delay(200);
  }
}

// ========== MAIN LOOP ==========
void loop() {
  // Calculate flow rate every second
  if (millis() - lastFlowCalc >= FLOW_CALC_INTERVAL) {
    calculateFlowRate();
    lastFlowCalc = millis();
  }
  
  // Transmit data every TRANSMISSION_INTERVAL
  if (millis() - lastTransmission >= TRANSMISSION_INTERVAL) {
    transmitData();
    lastTransmission = millis();
  }
  
  delay(10);
}

// ========== SENSOR FUNCTIONS ==========

// Read water level using ultrasonic sensor
float readWaterLevel() {
  // Send ultrasonic pulse
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);
  
  // Read echo
  long duration = pulseIn(ECHO_PIN, HIGH, 30000);  // 30ms timeout
  
  if (duration == 0) {
    Serial.println("Warning: Ultrasonic timeout!");
    return -1;  // Error reading
  }
  
  // Calculate distance in cm
  float distance = duration * 0.034 / 2;
  
  // Convert to water level
  // Assuming sensor is mounted 100cm above drain bottom
  const float SENSOR_HEIGHT = 100.0;  // Adjust this based on your installation!
  float waterLevel = SENSOR_HEIGHT - distance;
  
  // Sanity check
  if (waterLevel < 0) waterLevel = 0;
  if (waterLevel > SENSOR_HEIGHT) waterLevel = SENSOR_HEIGHT;
  
  return waterLevel;
}

// Hall sensor interrupt handler
void IRAM_ATTR countPulse() {
  pulseCount++;
}

// Calculate flow rate from pulse count
void calculateFlowRate() {
  // Disable interrupts temporarily
  noInterrupts();
  unsigned long pulses = pulseCount;
  pulseCount = 0;
  interrupts();
  
  // Calculate flow rate in L/min
  // Formula: (pulses / pulses_per_liter) * (60 seconds / interval_seconds)
  float intervalSeconds = FLOW_CALC_INTERVAL / 1000.0;
  currentFlowRate = (pulses / (float)PULSES_PER_LITER) * (60.0 / intervalSeconds);
  
  // Sanity check
  if (currentFlowRate < 0) currentFlowRate = 0;
  if (currentFlowRate > 100) currentFlowRate = 100;  // Max 100 L/min
}

// Read battery voltage (if connected to ADC pin)
float readBatteryVoltage() {
  // If you have battery monitoring circuit connected to ADC pin
  // Uncomment and adjust this code:
  
  // const int BATTERY_PIN = 34;  // ADC pin
  // int adcValue = analogRead(BATTERY_PIN);
  // float voltage = (adcValue / 4095.0) * 3.3 * 2;  // Voltage divider factor of 2
  // return voltage;
  
  // For now, return simulated value
  return 3.7;  // 3.7V nominal for Li-ion battery
}

int calculateBatteryPercent(float voltage) {
  // Li-ion battery: 4.2V (100%) to 3.0V (0%)
  const float MAX_VOLTAGE = 4.2;
  const float MIN_VOLTAGE = 3.0;
  
  if (voltage >= MAX_VOLTAGE) return 100;
  if (voltage <= MIN_VOLTAGE) return 0;
  
  int percent = (int)((voltage - MIN_VOLTAGE) / (MAX_VOLTAGE - MIN_VOLTAGE) * 100);
  return percent;
}

// ========== LoRa TRANSMISSION ==========
void transmitData() {
  // Read sensors
  float waterLevel = readWaterLevel();
  float flowRate = currentFlowRate;
  
  // Read battery
  batteryVoltage = readBatteryVoltage();
  batteryPercent = calculateBatteryPercent(batteryVoltage);
  
  // Build data packet
  // Format: NODE_1,LAT:19.9975,LON:73.7898,LEVEL:30.5,FLOW:25.3,BATT:85
  String packet = String(NODE_ID) + ",";
  packet += "LAT:" + String(NODE_LATITUDE, 6) + ",";
  packet += "LON:" + String(NODE_LONGITUDE, 6) + ",";
  packet += "LEVEL:" + String(waterLevel, 1) + ",";
  packet += "FLOW:" + String(flowRate, 1) + ",";
  packet += "BATT:" + String(batteryPercent);
  
  // LED on during transmission
  digitalWrite(LED_PIN, HIGH);
  
  // Send via LoRa
  LoRa.beginPacket();
  LoRa.print(packet);
  LoRa.endPacket();
  
  digitalWrite(LED_PIN, LOW);
  
  // Print to serial for debugging
  Serial.println("=================================");
  Serial.print("Transmitted: ");
  Serial.println(packet);
  Serial.print("Water Level: ");
  Serial.print(waterLevel);
  Serial.println(" cm");
  Serial.print("Flow Rate: ");
  Serial.print(flowRate);
  Serial.println(" L/min");
  Serial.print("Battery: ");
  Serial.print(batteryPercent);
  Serial.println(" %");
  Serial.println("=================================\n");
}

// ========== EEPROM FUNCTIONS ==========
void loadGPSFromEEPROM() {
  // Check if EEPROM has been initialized
  int initialized = EEPROM.read(EEPROM_ADDR_INIT);
  
  if (initialized == 0x42) {  // Magic number to check initialization
    // Load GPS coordinates from EEPROM
    EEPROM.get(EEPROM_ADDR_LAT, NODE_LATITUDE);
    EEPROM.get(EEPROM_ADDR_LON, NODE_LONGITUDE);
    
    Serial.println("GPS loaded from EEPROM:");
    Serial.print("  Latitude: ");
    Serial.println(NODE_LATITUDE, 6);
    Serial.print("  Longitude: ");
    Serial.println(NODE_LONGITUDE, 6);
  } else {
    Serial.println("No GPS stored in EEPROM - using default coordinates");
    Serial.println("Use GPS injection tool to set location!");
  }
}

void saveGPSToEEPROM(float lat, float lon) {
  EEPROM.put(EEPROM_ADDR_LAT, lat);
  EEPROM.put(EEPROM_ADDR_LON, lon);
  EEPROM.write(EEPROM_ADDR_INIT, 0x42);  // Mark as initialized
  EEPROM.commit();
  
  Serial.println("GPS saved to EEPROM!");
}

// ========== CALIBRATION HELPER ==========
// Uncomment this in loop() to help calibrate your flow sensor:
/*
void printFlowDebug() {
  static unsigned long lastPrint = 0;
  if (millis() - lastPrint >= 1000) {
    Serial.print("Pulses: ");
    Serial.print(pulseCount);
    Serial.print(" | Flow: ");
    Serial.print(currentFlowRate);
    Serial.println(" L/min");
    lastPrint = millis();
  }
}
*/