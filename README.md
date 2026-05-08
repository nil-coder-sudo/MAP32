# 🛰️ MAP32, OffLine Map ESP32
### An Ultra-Fast Offline GPS Navigation System for ESP32

**MAP32** is a high-performance, completely offline GPS navigation and track logging system designed for the ESP32 platform. Featuring a sleek **Dark Mode** map interface, it allows riders, hikers, and makers to navigate through tens of thousands of pre-downloaded raster tiles with zero internet dependency.

![ESP32](https://img.shields.io/badge/Hardware-ESP32-blue?style=for-the-badge&logo=espressif)
![C++](https://img.shields.io/badge/Language-C++-orange?style=for-the-badge&logo=c%2B%2B)
![Python](https://img.shields.io/badge/Tools-Python-yellow?style=for-the-badge&logo=python)
![License](https://img.shields.io/badge/License-MIT-green?style=for-the-badge)

---

## 🌟 Key Features
- **Offline Dark Maps**: Supports high-contrast dark mode tiles (CartoDB Dark Matter) up to Zoom Level 14, optimized for outdoor visibility and low power consumption.
- **Precision Tracking**: Deeply integrated with the **U-blox NEO-M9N** GPS module (running at 38400bps) for high-speed, hyper-accurate positioning.
- **Dynamic Pixel Rendering**: Features a custom-built rendering engine that dynamically calculates pixel offsets for perfectly smooth map panning.
- **Track Logger & Cyan Viewer**: Record your journeys in `.csv` format directly to the SD card and visualize your path on the screen with an anti-blocking Cyan Track Overlay.
- **Single-Button OS**: A robust, debounce-protected state machine menu system entirely controlled by a single physical button (Short Press, Long Press, Double Click).
- **Multi-Threaded Downloader**: Includes a blazingly fast Python script to fetch thousands of map tiles in minutes.

---

## 📂 Repository Structure

```text
.
├── MAP32-CODE/
│   └── GPS-MAP32.ino          # Core ESP32 firmware source code
├── MAP32-DOWNLOADER/
│   └── downloader.py          # Multi-threaded Python map tile downloader
└── README.md                  # Project documentation
```

## 🛠️ Hardware Requirements
* **ESP32 Development Board** (e.g., NodeMCU-32S)
* **ST7735 1.8" TFT Display** (Resolution: 128x160)
* **NEO-M9N GPS Module** (Connected via Serial2)
* **Micro SD Card Module** (Recommended 32GB, formatted as FAT32)
* **Momentary Push Button**

## 🚀 Getting Started

### 1. Download Map Tiles
Before flashing the ESP32, you need to populate your SD card with map tiles.
Open your terminal and navigate to the downloader directory:
```bash
cd MAP32-DOWNLOADER
```
Install the required Python library:
```bash
pip install requests
```
Run the multi-threaded downloader:
```bash
python downloader.py
```
Once completed, a `maps` folder will be generated. Copy this entire `maps` folder to the root directory of your Micro SD card.

### 2. Flash the Firmware
Open `MAP32-CODE/GPS-MAP32.ino` in the Arduino IDE.
Ensure you have installed the following libraries via the Arduino Library Manager:
* `Arduino_GFX_Library`
* `PNGdec`
* `TinyGPSPlus`

Connect your ESP32, select the correct COM port, and click **Upload**.

## 🎮 Single-Button Controls
Navigate the entire system using just one button connected to GPIO 0.

| Action | Map Mode (Default) | Menu Mode | Track/Info View | Confirm Dialog |
| :--- | :--- | :--- | :--- | :--- |
| **Short Press** | Zoom In/Out (Z9-Z14) | Move Cursor Down | Zoom In/Out | Toggle Cancel/OK |
| **Double Click** | Start/Stop REC | Trigger Delete Menu | Return to Map | (Disabled) |
| **Long Press** | Open Main Menu | Select / Enter | (Disabled) | Confirm Action |

## 📝 Dependencies & Acknowledgements
* **Arduino_GFX** for high-speed display driving.
* **PNGdec** for optimized PNG decoding on microcontrollers.
* **TinyGPSPlus** for elegant NMEA parsing.
* Map tiles provided by **CartoDB**.

## 📄 License
This project is open-source and distributed under the MIT License. See the `LICENSE` file for details. Let's make offline navigation great!