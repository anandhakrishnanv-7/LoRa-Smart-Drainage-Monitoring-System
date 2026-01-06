# Smart Drainage Monitoring System - Setup Guide

## 📋 Overview
This system monitors drainage blockages using ESP32 nodes with LoRa communication, displaying real-time data on a web dashboard with maps.

## 🗂️ Project Structure
```
drainage-monitoring/
├── server.py                          # Python backend server
├── requirements.txt                   # Python dependencies
└── templates/
    ├── dashboard.html                 # OpenStreetMap version (recommended)
    └── dashboard_google.html          # Google Maps version
```

## 🔧 Hardware Setup

### ESP32 Gateway Connections
```
ESP32 Pin  →  SX1278 LoRa Pin
-----------------------------------
GPIO 23    →  MOSI
GPIO 19    →  MISO  
GPIO 18    →  SCK
GPIO 5     →  NSS/CS
GPIO 14    →  RST
GPIO 2     →  DIO0
3.3V       →  VCC
GND        →  GND
```

### Connect Gateway to Laptop
1. Connect ESP32 to laptop via USB cable
2. Note the COM port (Windows) or device path (Linux/Mac)
3. Update `SERIAL_PORT` in `server.py` accordingly

## 💻 Software Installation

### Step 1: Install Python
- Download Python 3.8+ from https://www.python.org/
- During installation, check "Add Python to PATH"

### Step 2: Install Required Libraries
Create a file called `requirements.txt`:
```
flask==3.0.0
flask-cors==4.0.0
pyserial==3.5
```

Install using:
```bash
pip install -r requirements.txt
```

Or install manually:
```bash
pip install flask flask-cors pyserial
```

### Step 3: Create Project Folders
```bash
mkdir drainage-monitoring
cd drainage-monitoring
mkdir templates
```

### Step 4: Add Files
1. Save `server.py` in the main folder
2. Save `dashboard.html` in the `templates` folder
3. (Optional) Save `dashboard_google.html` in the `templates` folder

## ⚙️ Configuration

### 1. Update Serial Port in server.py
```python
# Windows
SERIAL_PORT = 'COM3'  # Check Device Manager

# Linux
SERIAL_PORT = '/dev/ttyUSB0'  # Or /dev/ttyACM0

# Mac
SERIAL_PORT = '/dev/cu.usbserial-XXXX'
```

### 2. Update GPS Coordinates
In `dashboard.html` and `dashboard_google.html`, change the map center:
```javascript
// Line ~230 for Leaflet, Line ~240 for Google Maps
// Change these to your actual location
const map = L.map('map').setView([YOUR_LATITUDE, YOUR_LONGITUDE], 16);
```

**How to get coordinates:**
1. Go to Google Maps
2. Right-click on your location
3. Click the coordinates to copy them
4. Example: Mumbai = [19.9975, 73.7898]

### 3. (Google Maps Only) Get API Key
If using Google Maps version:

1. Go to https://console.cloud.google.com/
2. Create new project
3. Enable "Maps JavaScript API"
4. Create credentials → API Key
5. Replace in `dashboard_google.html`:
```html
<!-- Line ~580 -->
src="https://maps.googleapis.com/maps/api/js?key=YOUR_ACTUAL_API_KEY&callback=initMap"
```

## 🚀 Running the System

### Method 1: With Real Hardware
1. **Upload code to ESP32 nodes** (see Arduino code section)
2. **Connect gateway ESP32 to laptop**
3. **Run the server:**
```bash
python server.py
```
4. **Open browser and go to:**
```
http://localhost:5000
```

### Method 2: Test Mode (No Hardware)
If you want to test without hardware:

In `server.py`, change line ~250:
```python
USE_REAL_SERIAL = False  # Set to False for test mode
```

This will generate simulated data for testing the dashboard.

## 📡 ESP32 Node Data Format

Your ESP32 nodes should send data via LoRa in this format:
```
NODE_1,LAT:19.9975,LON:73.7898,LEVEL:30.5,FLOW:25.3,BATT:85
```

**Format breakdown:**
- `NODE_1` - Node identifier (NODE_1, NODE_2, etc.)
- `LAT:19.9975` - Latitude coordinate
- `LON:73.7898` - Longitude coordinate  
- `LEVEL:30.5` - Water level in centimeters
- `FLOW:25.3` - Flow rate in L/min
- `BATT:85` - Battery percentage (optional)

## 🧪 Testing

### Test Serial Connection
```python
# test_serial.py
import serial

port = 'COM3'  # Change as needed
ser = serial.Serial(port, 115200, timeout=1)

print(f"Connected to {port}")
while True:
    if ser.in_waiting:
        line = ser.readline().decode('utf-8').strip()
        print(f"Received: {line}")
```

### Test API Endpoints
Once server is running:
- http://localhost:5000/api/nodes - Get all nodes
- http://localhost:5000/api/blockage - Get blockage status
- http://localhost:5000/api/alerts - Get alert history
- http://localhost:5000/api/stats - Get system stats

## 🎨 Dashboard Features

### OpenStreetMap Version (Recommended)
- ✅ No API key needed
- ✅ Works immediately
- ✅ Unlimited usage
- ✅ Open source

### Google Maps Version
- ✅ Familiar interface
- ✅ Better satellite imagery
- ⚠️ Requires API key
- ⚠️ Limited free quota (28,000 loads/month)

### Both versions include:
- Real-time node markers (green = normal, yellow = warning, red = alert)
- Blockage detection with red line between affected nodes
- Live data updates every 2 seconds
- Node status cards with water level, flow rate, battery
- Alert notifications
- System statistics
- Mobile responsive design

## 🔍 Troubleshooting

### Server won't start
```
Error: Port already in use
Solution: Change port in server.py:
app.run(debug=True, host='0.0.0.0', port=5001)
```

### Can't connect to serial port
```
Error: SerialException
Solutions:
1. Check if correct port (Windows: Device Manager, Linux: ls /dev/tty*)
2. Close Arduino IDE or other serial monitors
3. Check USB cable is data cable, not charging-only
4. Try different USB port
5. Install CH340 or CP2102 drivers if needed
```

### No data showing on dashboard
```
Solutions:
1. Check if nodes are transmitting (check serial monitor)
2. Verify data format matches expected format
3. Check browser console (F12) for errors
4. Try test mode to verify dashboard works
```

### Map not loading
```
OpenStreetMap version:
- Check internet connection
- Check browser console for errors

Google Maps version:
- Verify API key is correct
- Check if Maps JavaScript API is enabled
- Check for billing/quota issues
```

## 📊 Blockage Detection Algorithm

The system detects blockages using these thresholds:
```python
LEVEL_THRESHOLD = 30   # cm difference between nodes
FLOW_THRESHOLD = 15    # L/min difference between nodes

if (Node2.level > Node1.level + 30) AND 
   (Node1.flow > Node2.flow + 15):
    BLOCKAGE DETECTED!
```

You can adjust these in `server.py` around line 70.

## 🔐 Security Notes

For production deployment:
- Use HTTPS instead of HTTP
- Add authentication to dashboard
- Restrict API key to specific domains (Google Maps)
- Use environment variables for sensitive data
- Don't expose server directly to internet without security

## 📱 Mobile Access

To access from phone on same network:
1. Find your computer's IP address:
   - Windows: `ipconfig` → Look for IPv4 Address
   - Linux/Mac: `ifconfig` → Look for inet address
2. On your phone, go to: `http://YOUR_IP:5000`

Example: If your PC IP is 192.168.1.100, use:
```
http://192.168.1.100:5000
```

## 💾 Data Storage

Currently, data is stored in memory (lost on restart).

To add database storage:
1. Install SQLite (already in Python) or MySQL
2. Add database code to save historical data
3. Create tables for nodes, alerts, readings

## 🎓 For Your Project Presentation

Key points to mention:
1. **IoT Architecture:** ESP32 + LoRa + Web Dashboard
2. **Real-time Monitoring:** Updates every 2 seconds
3. **Blockage Detection:** Differential analysis of water level and flow
4. **Visualization:** Interactive maps with status indicators
5. **Scalability:** Can add unlimited nodes
6. **Cost-effective:** Under ₹7000 for complete system

## 📞 Need Help?

Common issues and solutions covered above. For hardware-specific issues, check:
- ESP32 pin connections
- LoRa module configuration  
- Sensor wiring
- Power supply

## 🎉 You're Ready!

Your smart drainage monitoring system is now set up. Start the server and watch your dashboard come alive with real-time data!