"""
Smart Drainage Monitoring System - Server
Reads data from ESP32 Gateway via Serial and serves web dashboard
"""

from flask import Flask, render_template, jsonify
from flask_cors import CORS
import serial
import json
import threading
import time
from datetime import datetime
from collections import deque

app = Flask(__name__)
CORS(app)

# Configuration
SERIAL_PORT = 'COM3'  # Change this! Windows: 'COM3', Linux: '/dev/ttyUSB0', Mac: '/dev/cu.usbserial'
BAUD_RATE = 115200

# Store node data
nodes_data = {}
blockage_alerts = deque(maxlen=50)  # Store last 50 alerts
historical_data = deque(maxlen=100)  # Store last 100 readings

# Serial connection (will be initialized in thread)
gateway_serial = None

def parse_lora_packet(data_string):
    """
    Parse LoRa data packet
    Expected format: NODE_1,LAT:10.5276,LON:76.2144,LEVEL:30,FLOW:25,BATT:85
    """
    try:
        parts = data_string.strip().split(',')
        
        node_info = {
            'id': parts[0],
            'lat': float(parts[1].split(':')[1]),
            'lon': float(parts[2].split(':')[1]),
            'level': float(parts[3].split(':')[1]),
            'flow': float(parts[4].split(':')[1]),
            'battery': float(parts[5].split(':')[1]) if len(parts) > 5 else 100,
            'timestamp': datetime.now().isoformat(),
            'status': 'normal'
        }
        
        return node_info
    except Exception as e:
        print(f"Error parsing data: {e}")
        return None

def check_blockage():
    """
    Check if there's a blockage between nodes
    Logic: If downstream node has higher water level and lower flow, blockage detected
    """
    if len(nodes_data) >= 2:
        node1 = nodes_data.get('NODE_1')
        node2 = nodes_data.get('NODE_2')
        
        if node1 and node2:
            level_diff = node2['level'] - node1['level']
            flow_diff = node1['flow'] - node2['flow']
            
            # Blockage detection thresholds
            LEVEL_THRESHOLD = 30  # cm difference
            FLOW_THRESHOLD = 15   # L/min difference
            
            if level_diff > LEVEL_THRESHOLD and flow_diff > FLOW_THRESHOLD:
                # Mark nodes as blocked
                node1['status'] = 'warning'
                node2['status'] = 'alert'
                
                alert = {
                    'blockage': True,
                    'upstream': node1,
                    'downstream': node2,
                    'level_diff': level_diff,
                    'flow_diff': flow_diff,
                    'severity': 'HIGH' if level_diff > 50 else 'MEDIUM',
                    'timestamp': datetime.now().isoformat(),
                    'message': f'Blockage detected between {node1["id"]} and {node2["id"]}'
                }
                
                # Store alert
                blockage_alerts.append(alert)
                
                return alert
            else:
                # Normal operation
                node1['status'] = 'normal'
                node2['status'] = 'normal'
    
    return {'blockage': False}

def read_serial_data():
    """
    Background thread to continuously read from ESP32 gateway
    """
    global gateway_serial
    
    print(f"Attempting to connect to {SERIAL_PORT}...")
    
    while True:
        try:
            if gateway_serial is None or not gateway_serial.is_open:
                gateway_serial = serial.Serial(SERIAL_PORT, BAUD_RATE, timeout=1)
                print(f"✓ Connected to gateway on {SERIAL_PORT}")
            
            if gateway_serial.in_waiting > 0:
                line = gateway_serial.readline().decode('utf-8', errors='ignore').strip()
                
                if line:
                    print(f"Received: {line}")
                    
                    # Parse the data
                    node_info = parse_lora_packet(line)
                    
                    if node_info:
                        # Update node data
                        nodes_data[node_info['id']] = node_info
                        
                        # Store in historical data
                        historical_data.append(node_info)
                        
                        print(f"✓ Updated {node_info['id']}: Level={node_info['level']}cm, Flow={node_info['flow']}L/min")
                        
                        # Check for blockages
                        blockage_status = check_blockage()
                        if blockage_status['blockage']:
                            print(f"⚠️  BLOCKAGE ALERT: {blockage_status['message']}")
            
            time.sleep(0.1)  # Small delay
            
        except serial.SerialException as e:
            print(f"Serial error: {e}. Retrying in 5 seconds...")
            gateway_serial = None
            time.sleep(5)
        except Exception as e:
            print(f"Error: {e}")
            time.sleep(1)

# API Routes
@app.route('/')
def index():
    """Serve the main dashboard"""
    return render_template('dashboard.html')

@app.route('/api/nodes')
def get_nodes():
    """Get current status of all nodes"""
    return jsonify(list(nodes_data.values()))

@app.route('/api/blockage')
def get_blockage_status():
    """Get current blockage status"""
    return jsonify(check_blockage())

@app.route('/api/alerts')
def get_alerts():
    """Get recent blockage alerts"""
    return jsonify(list(blockage_alerts))

@app.route('/api/history')
def get_history():
    """Get historical data"""
    return jsonify(list(historical_data))

@app.route('/api/stats')
def get_stats():
    """Get system statistics"""
    stats = {
        'total_nodes': len(nodes_data),
        'active_nodes': sum(1 for n in nodes_data.values() if n['status'] != 'offline'),
        'total_alerts': len(blockage_alerts),
        'last_update': datetime.now().isoformat()
    }
    return jsonify(stats)

# Simulated data for testing (use this if no serial connection)
def generate_test_data():
    """Generate simulated data for testing without hardware"""
    import random
    
    while True:
        # Simulate Node 1
        node1 = {
            'id': 'NODE_1',
            'lat': 19.9975,  # Mumbai coordinates (change to your location)
            'lon': 73.7898,
            'level': random.uniform(20, 40),
            'flow': random.uniform(20, 30),
            'battery': random.uniform(80, 100),
            'timestamp': datetime.now().isoformat(),
            'status': 'normal'
        }
        nodes_data['NODE_1'] = node1
        
        # Simulate Node 2 (sometimes with blockage)
        is_blocked = random.random() < 0.3  # 30% chance of blockage
        node2 = {
            'id': 'NODE_2',
            'lat': 19.9985,  # ~100m away from Node 1
            'lon': 73.7908,
            'level': random.uniform(70, 90) if is_blocked else random.uniform(25, 45),
            'flow': random.uniform(5, 10) if is_blocked else random.uniform(18, 28),
            'battery': random.uniform(75, 95),
            'timestamp': datetime.now().isoformat(),
            'status': 'normal'
        }
        nodes_data['NODE_2'] = node2
        
        # Check blockage
        check_blockage()
        
        time.sleep(5)  # Update every 5 seconds

if __name__ == '__main__':
    # Choose mode: real serial or test data
    USE_REAL_SERIAL = True  # Set to False to use simulated data
    
    if USE_REAL_SERIAL:
        # Start serial reading thread
        serial_thread = threading.Thread(target=read_serial_data, daemon=True)
        serial_thread.start()
    else:
        # Start test data generator
        print("⚠️  Running in TEST MODE with simulated data")
        test_thread = threading.Thread(target=generate_test_data, daemon=True)
        test_thread.start()
    
    # Start web server
    print("="*50)
    print("Smart Drainage Monitoring Server")
    print("="*50)
    print(f"Dashboard: http://localhost:5000")
    print(f"Serial Port: {SERIAL_PORT}")
    print("="*50)
    
    app.run(debug=True, host='0.0.0.0', port=5000, use_reloader=False)