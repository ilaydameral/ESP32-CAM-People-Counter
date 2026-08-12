# ESP32-CAM People Counter with OpenCV & YOLOv8

A real-time people counting system developed as part of a **hardware engineering internship project**.

The system combines an **ESP32-CAM**, a **PIR motion sensor**, two **TCRT5000 infrared sensors**, and a Python-based computer vision server using **OpenCV** and **YOLOv8**.

The main goal of the project is to detect people entering and leaving an environment, determine their direction of movement, and maintain an estimated real-time occupancy count.

---

## Project Overview

The system consists of three main layers:

1. **Sensor Layer**

   * PIR sensor detects motion.
   * Two IR sensors determine movement direction.

2. **ESP32-CAM Layer**

   * Reads sensor data.
   * Hosts an HTTP `/capture` endpoint.
   * Sends sensor events to the Python server through a TCP socket.

3. **Computer Vision Layer**

   * Receives sensor events.
   * Retrieves images from the ESP32-CAM.
   * Processes frames using OpenCV.
   * Uses YOLOv8 to verify whether the detected movement belongs to a person.
   * Updates the occupancy count.

---

## System Architecture

```text
            PIR Sensor
                │
                ▼
          ┌─────────────┐
IR Sensor 1 ─► ESP32-CAM ◄─ IR Sensor 2
          └─────────────┘
                │
        TCP Socket :6000
                │
                ▼
        ┌─────────────────┐
        │  Python Server  │
        │   server.py     │
        └─────────────────┘
                │
        HTTP /capture
                │
                ▼
           ESP32-CAM
                │
                ▼
        OpenCV + YOLOv8
                │
                ▼
      Human Verification
                │
                ▼
       Occupancy Counter
```

---

## Hardware Components

The following components were used during the project:

* AI Thinker ESP32-CAM
* OV2640 camera module
* HC-SR501 PIR motion sensor
* 2 × TCRT5000 reflective IR sensors
* CH340G USB-to-TTL converter
* 5V 3A external power supply
* Breadboard
* Jumper wires
* USB adapter/cable for programming

---

## Sensor Pin Connections

### PIR Sensor

| PIR Sensor | ESP32-CAM |
| ---------- | --------- |
| VCC        | 5V        |
| GND        | GND       |
| OUT        | GPIO13    |

### IR Sensors

| Sensor      | ESP32-CAM |
| ----------- | --------- |
| IR Sensor 1 | GPIO14    |
| IR Sensor 2 | GPIO15    |

The IR sensors are used to determine movement direction according to their trigger order.

If **IR1 is triggered before IR2**, the movement is interpreted as an entry.

If **IR2 is triggered before IR1**, the movement is interpreted as an exit.

---

## USB-to-TTL Connection

The ESP32-CAM does not include a native USB programming interface, so a USB-to-TTL converter is required.

| USB-TTL | ESP32-CAM |
| ------- | --------- |
| 5V      | 5V        |
| GND     | GND       |
| TX      | U0R       |
| RX      | U0T       |

---

## Upload Mode and Manual Reset

The ESP32-CAM module used in this project does not include a physical reset button, so resetting was performed manually by disconnecting and reconnecting the power connection.

To upload the Arduino sketch:

1. Connect `GPIO0` to `GND`.
2. Disconnect the ESP32-CAM power connection.
3. Reconnect the power connection while `GPIO0` is still connected to `GND`.
4. Upload the sketch using Arduino IDE.
5. After the upload is complete, disconnect `GPIO0` from `GND`.
6. Disconnect the power connection again.
7. Reconnect the power connection to restart the ESP32-CAM in normal operating mode.

This manual power-cycle procedure was required whenever the firmware was uploaded or the board needed to be restarted during development.

---

## Power Supply Note

During development, powering the ESP32-CAM only through the USB-to-TTL converter caused instability while Wi-Fi and the camera were active.

A **5V 3A external power supply** was therefore used to provide a more stable power source.

Make sure all devices share a common ground.

---

## Arduino IDE Setup

The ESP32 firmware is located at:

```text
esp32/
└── ESP32_CAM_RGB565/
    └── ESP32_CAM_RGB565.ino
```

Open the `.ino` file using **Arduino IDE**.

### Board Configuration

Install ESP32 board support in Arduino IDE and select:

```text
AI Thinker ESP32-CAM
```

Before uploading the sketch, configure the network settings near the top of the file:

```cpp
const char* ssid = "YOUR_WIFI_SSID";
const char* password = "YOUR_WIFI_PASSWORD";
const char* serverIP = "YOUR_PC_IP";
const int serverPort = 6000;
```

Replace:

* `YOUR_WIFI_SSID` with your Wi-Fi network name.
* `YOUR_WIFI_PASSWORD` with your Wi-Fi password.
* `YOUR_PC_IP` with the local IP address of the computer running the Python server.

Do not commit real Wi-Fi credentials to GitHub.

---

## Camera Configuration

The project uses the following camera configuration:

```cpp
config.xclk_freq_hz = 10000000;
config.pixel_format = PIXFORMAT_RGB565;
config.frame_size = FRAMESIZE_QQVGA;
config.jpeg_quality = 30;
config.fb_count = 1;
```

The relatively small frame size and frame buffer count were selected to reduce memory usage and improve stability on the ESP32-CAM.

The camera exposes a snapshot endpoint:

```text
http://ESP32_IP/capture
```

Each request to `/capture` returns a JPEG image.

---

## Python Setup

The Python application is located at:

```text
python/
├── server.py
└── yolov8n.pt
```

### Requirements

Install the required Python packages:

```bash
pip install -r requirements.txt
```

The main dependencies are:

```text
numpy
opencv-python
ultralytics
```

---

## YOLOv8 Model

The project uses the YOLOv8 Nano model:

```text
yolov8n.pt
```

Place the model file inside the `python/` directory:

```text
python/
├── server.py
└── yolov8n.pt
```

The model file can be excluded from Git using `.gitignore`.

---

## Python Server Configuration

Open:

```text
python/server.py
```

Configure the ESP32-CAM address:

```python
HOST = "0.0.0.0"
PORT = 6000
ESP32_URL = "http://YOUR_ESP32_IP/capture"
```

Replace:

```text
YOUR_ESP32_IP
```

with the IP address displayed by the ESP32-CAM in the Arduino Serial Monitor after connecting to Wi-Fi.

---

## Running the Project

### 1. Upload the ESP32 Firmware

Open:

```text
esp32/ESP32_CAM_RGB565/ESP32_CAM_RGB565.ino
```

with Arduino IDE.

Configure the Wi-Fi information and computer IP address, then upload the firmware to the ESP32-CAM.

Use the manual power-cycle procedure described above when entering upload mode and returning to normal operating mode.

---

### 2. Check the ESP32 IP Address

Open the Arduino Serial Monitor.

After connecting successfully, the ESP32-CAM prints its camera endpoint:

```text
[INFO] Camera Ready at: http://ESP32_IP/capture
```

Use this IP address in `server.py`.

---

### 3. Start the Python Server

Open a terminal and navigate to the Python directory:

```bash
cd python
```

Then run:

```bash
python server.py
```

The TCP server listens on:

```text
Port 6000
```

---

### 4. Start the ESP32-CAM

After the Python server is running, restart the ESP32-CAM.

The ESP32-CAM attempts to connect to the Python server using the configured PC IP address and port.

---

## Communication Protocol

The ESP32-CAM sends simple text commands to the Python server.

### Motion Events

When the PIR sensor detects motion:

```text
START
```

When motion ends:

```text
STOP
```

The Python application uses these commands to activate or deactivate camera processing.

### Direction Events

Entry:

```text
DIR:IN
```

Exit:

```text
DIR:OUT
```

---

## Direction Detection

Two infrared sensors are used to determine movement direction.

The firmware records the time at which each sensor is triggered.

```text
IR1 → IR2
```

is interpreted as:

```text
ENTRY
```

while:

```text
IR2 → IR1
```

is interpreted as:

```text
EXIT
```

The firmware also includes:

```cpp
const unsigned long DIRECTION_COOLDOWN = 1500;
const unsigned long TIMEOUT_DURATION = 3000;
```

The cooldown prevents repeated detections from being counted multiple times, while the timeout resets incomplete direction events.

---

## Human Verification

A PIR sensor can detect motion but cannot determine whether the moving object is actually a person.

For this reason, YOLOv8 is used as an additional verification layer.

The Python application retrieves a frame from:

```text
/capture
```

and runs YOLOv8 inference.

Only detections belonging to the YOLO `person` class are considered valid human detections.

A confidence threshold is also applied before accepting the detection.

This reduces false counting caused by non-human movement.

---

## Occupancy Counting Logic

The system combines sensor direction information with computer vision verification.

For an entry event:

1. IR sensors detect an entry direction.
2. The ESP32 sends:

```text
DIR:IN
```

3. The Python server checks whether a person has recently been detected by YOLO.
4. If human detection is confirmed, the occupancy count is increased.

For an exit event:

1. IR sensors detect an exit direction.
2. The ESP32 sends:

```text
DIR:OUT
```

3. The occupancy count is decreased if the current count is greater than zero.

---

## PIR-Controlled Camera Processing

The camera processing loop is activated only when motion is detected.

```text
PIR HIGH
   ↓
START
   ↓
Camera Processing Active
```

When the PIR sensor no longer detects motion:

```text
PIR LOW
   ↓
STOP
   ↓
Camera Processing Standby
```

This prevents unnecessary continuous image processing.

---

## Project Structure

```text
ESP32-CAM-People-Counter/
│
├── esp32/
│   └── ESP32_CAM_RGB565/
│       └── ESP32_CAM_RGB565.ino
│
├── python/
│   ├── server.py
│   └── yolov8n.pt
│
├── README.md
├── requirements.txt
└── .gitignore
```

---

## Technologies Used

### Embedded System

* ESP32
* ESP32-CAM
* Arduino Framework
* C++
* Wi-Fi
* HTTP Server
* TCP Socket Communication

### Computer Vision

* Python
* OpenCV
* Ultralytics YOLOv8
* NumPy

### Sensors

* HC-SR501 PIR Motion Sensor
* TCRT5000 Reflective IR Sensors

---

## Development Context

This project was developed as part of a **hardware internship** focused on embedded systems, sensor integration, ESP32 programming, network communication, and computer vision.

The project provided practical experience with:

* ESP32-CAM programming
* Hardware sensor integration
* Breadboard prototyping
* Camera configuration
* Wi-Fi communication
* TCP socket communication
* HTTP image transfer
* OpenCV image processing
* YOLOv8 object detection
* Real-time sensor and image processing integration

---

## Notes

This project was designed as an internship prototype and uses local-network communication.

IP addresses must therefore be configured according to the local network before running the system.

Wi-Fi credentials and local IP addresses should never be committed to a public repository.

---

## License

This project is provided for educational and portfolio purposes.
