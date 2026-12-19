# Smart Home Automation System

A microcontroller-based home automation project built using *ESP32* and Arduino C/C++. It allows controlling appliances and an electronic door lock remotely using a web interface and Bluetooth.

## Features
- Appliance control via relay modules
- Servo-based electronic door lock
- Wireless control using HC-05 Bluetooth module and an HTML/CSS web server

## Hardware Used
- ESP32 Development Board
- Relay Module
- Servo Motor
- PIR motion sensor
- gas/smoke sensor
- Breadboard & Jumper Wires

## Software & Libraries Required
- Arduino IDE
- Required libraries (install via Library Manager before compiling):
  - ESP32Servo
  - WebServer.h
  - WifiClientSecure.h
  - HTTPClient.h
  - WiFi.h (built-in with ESP32 board package)

## How to Run
1. Clone or download this repository.
2. Open the .ino file in *Arduino IDE* (ensure the file is inside a folder with the exact same name).
3. Select your ESP32 board and COM port under *Tools*.
4. Install the required libraries mentioned above.
5. Upload the code and open the Serial Monitor if needed.

## Note
> This code was tested and verified on the original hardware setup prior to uploading.
