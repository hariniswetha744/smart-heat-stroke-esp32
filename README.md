# Smart Heat Stroke Detection and Response System (ESP32)

Most heat-stroke monitors stop at **detection**. This system also **responds**: when it detects heat stroke it immediately starts cooling the person with a fan and a pulsed water spray, sounds a buzzer, and sends an SMS alert to caregivers.

> Prototype for education and research. It is **not a medical device** and does not replace emergency care. In a real heat-stroke case, call 108.

## How it works

```mermaid
flowchart LR
    A[LM35<br/>body temperature] --> C{ESP32<br/>decision logic}
    B[DHT11<br/>room temp + humidity<br/>→ heat index] --> C
    C -->|WARNING| F[Cooling fan ON]
    C -->|CRITICAL| F
    C -->|CRITICAL| P[Water spray<br/>3 s every 15 s]
    C -->|CRITICAL| Z[Buzzer]
    C -->|CRITICAL| S[SMS via SIM800L]
```

| Level | Condition (default, editable in `heat_logic.h`) | Action |
|---|---|---|
| NORMAL | body < 38.0 °C and heat index < 32 °C | all off |
| WARNING | body ≥ 38.0 °C **or** heat index ≥ 32 °C (NOAA "extreme caution") | fan on |
| CRITICAL | body ≥ 39.5 °C, **or** body ≥ 38.5 °C with heat index ≥ 41 °C (NOAA "danger"), for 3 consecutive readings | fan + pulsed spray + buzzer + SMS |
| SENSOR FAULT | LM35 reading outside 10–50 °C (loose wire) | buzzer + one SMS, **never sprays** |

Design choices:
- **3-reading confirmation**, so a single noisy spike doesn't trigger the spray or an SMS.
- **Hysteresis (0.5 °C)**, so the system doesn't flicker on and off near a threshold.
- **Pulsed spray with a safety cap** (default: at most 120 s of spraying per episode), to cool by evaporation without soaking the person.
- **SMS rate limit**: one alert on entering CRITICAL, a repeat every 5 minutes if still critical, and one "cooling down" message on recovery.
- **Heat index** computed from the DHT11 with the NOAA Rothfusz formula. If the DHT11 fails, detection still works from body temperature alone.

## Hardware

| Part | Notes |
|---|---|
| ESP32 DevKit V1 | main controller |
| LM35 | body (skin) temperature, 10 mV/°C, powered from 5 V |
| DHT11 | room temperature and humidity |
| SIM800L GSM module + SIM card | SMS; needs a 3.7–4.2 V supply able to deliver 2 A peaks |
| 2-channel relay module | channel 1: water pump, channel 2: fan |
| 5 V or 12 V DC mini water pump + spray nozzle | |
| 5 V or 12 V DC fan | |
| Buzzer, LED | local alarm |

Wiring is in [docs/wiring.md](docs/wiring.md).

**Safety:** use only low-voltage DC pumps and fans (no mains), keep the electronics in a splash-proof box away from the spray, and power the pump and fan from their own supply with a common ground.

## Software

```
firmware/heat_stroke_esp32/
  heat_stroke_esp32.ino   ESP32 sketch: sensors, relays, SIM800L SMS
  heat_logic.h            decision logic (plain C++, no Arduino calls)
  config.example.h        pins, phone numbers, calibration -> copy to config.h
test/
  test_heat_logic.cpp     21 unit tests of the decision logic, run on a PC
```

### Build and upload
1. Install the Arduino IDE and the **ESP32 board package** (Boards Manager → "esp32" by Espressif).
2. Install libraries: **DHT sensor library** (Adafruit) and **Adafruit Unified Sensor**.
3. Copy `config.example.h` to `config.h` and set your phone number(s), pins and LM35 offset.
4. Open `heat_stroke_esp32.ino`, select **ESP32 Dev Module**, and upload.
5. Open the Serial Monitor at 115200 baud to see live readings and the current level.

### Run the logic tests (no hardware needed)
```
cd test
g++ -std=c++17 -Wall -Wextra -I../firmware/heat_stroke_esp32 test_heat_logic.cpp -o test_heat_logic
./test_heat_logic
```
The tests cover normal conditions, a hot room, noise rejection, a full heat-stroke episode (alert → spray → recovery), SMS rate limiting, the spray safety cap, the heat-index rule, LM35 faults and DHT11 failure.

## Calibration and limitations
- The LM35 measures **skin** temperature, which is lower than core body temperature. Compare it with a clinical thermometer, set `LM35_OFFSET_C`, and tune the thresholds for where the sensor is worn.
- The DHT11's accuracy is ±2 °C and ±5% RH; a DHT22 is a drop-in upgrade.
- SMS needs GSM network coverage and a SIM with balance.

## Results
<!-- Add your own measurements here: photos of the prototype, Serial Monitor screenshots,
     how long cooling took to bring the reading below the threshold, SMS delivery time. -->

## Author
G. Harini Swetha, B.E. Electronics and Communication Engineering, Sathyabama Institute of Science and Technology, Chennai.
