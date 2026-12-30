
# Smart Iron Box – AI-Based Fabric Classification

## Project Overview

The Smart Iron Box is an AI-integrated ironing system designed to identify different types of fabrics and incorporate safety features into the ironing process.

The project combines computer vision, embedded systems, temperature sensing and motion detection.

## Key Features

- **AI-Based Fabric Classification:** Identifies Cotton, Silk, Denim and Synthetic fabrics using a camera-based AI model.
- **Temperature Monitoring:** Uses a MAX6675 thermocouple module to monitor temperature.
- **Motion Detection:** Uses an MPU6050 sensor to detect movement and stationary conditions.
- **Automatic Safety Lift:** Uses servo motors to lift the iron mechanism when the system remains stationary.
- **Buzzer Alert:** Provides an alert when the iron remains stationary.
- **Web Interface:** Displays fabric classification and temperature information.

## Hardware Components

- ESP32-S3 Camera Board
- Camera Module
- MAX6675 Thermocouple Module
- MPU6050 Accelerometer and Gyroscope
- Servo Motors
- Buzzer
- MOSFET Module
- Ironing mechanism and supporting components

## Software and Technologies

- Arduino IDE
- Embedded C/C++
- HTML, CSS and JavaScript
- AI-Based Image Classification
- ESP32 Web Server

## Project Structure

- `Arduino_Code/` – ESP32 firmware.
- `Web_Interface/` – Browser-based fabric classification interface and AI model files.
- `Images/` – Project photographs.
- `Documentation/` – Project documentation.

## Development Status

The integrated prototype includes fabric classification, temperature monitoring, motion detection and the servo-based safety lift mechanism.

**Safety Note:** The heater is software-locked OFF in the current integration firmware. The system is being documented and tested without activating the heating element.

Temperature values displayed by the AI interface are project targets and should not be treated as universal ironing recommendations.

## How to Run the AI Interface

1. Open a terminal inside the `Web_Interface` folder.
2. Run:

   `python -m http.server 8000`

3. Open `http://localhost:8000` in your browser.
4. Click **Start Camera**.
5. Allow camera access.
6. Show a fabric sample to the camera.

## Project Goal

To explore the integration of artificial intelligence and embedded systems in developing a smarter ironing system with fabric recognition, temperature monitoring and safety-oriented automation.
