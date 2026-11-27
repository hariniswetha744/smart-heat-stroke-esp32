# Wiring (ESP32 DevKit V1)

| Module | Module pin | ESP32 / supply |
|---|---|---|
| LM35 | +Vs | 5 V (VIN) |
| | Vout | GPIO 34 (ADC1) |
| | GND | GND |
| DHT11 | VCC | 3.3 V |
| | DATA | GPIO 4 (10 kΩ pull-up to 3.3 V if your board has none) |
| | GND | GND |
| SIM800L | VCC | separate 3.7–4.2 V supply (Li-ion cell or buck converter, ≥ 2 A) |
| | TXD | GPIO 16 (RX2) |
| | RXD | GPIO 17 (TX2) |
| | GND | GND (common with ESP32) |
| Relay module | IN1 | GPIO 26 → water pump |
| | IN2 | GPIO 27 → fan |
| | VCC / GND | 5 V / GND |
| Buzzer | + / − | GPIO 25 / GND (use a transistor if it draws > 20 mA) |

Pump and fan: wire each through its relay's COM and NO contacts to a separate 5 V or 12 V DC supply.
Join that supply's ground to the ESP32's ground.

Notes:
- Use an ADC1 pin (GPIO 32–39) for the LM35; ADC2 pins stop working while Wi-Fi is on.
- The LM35's output stays under 1 V for body temperatures, so it is safe for the ESP32's 3.3 V ADC even with a 5 V supply.
- The SIM800L resets if its supply sags during transmission. Put a 1000 µF capacitor across its VCC and GND.
