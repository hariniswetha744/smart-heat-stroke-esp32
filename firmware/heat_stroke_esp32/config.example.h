// Copy this file to config.h and edit it. config.h is git-ignored so your phone number stays private.
#pragma once

// ---- Alert recipients (international format) ----
#define ALERT_PHONE_1 "+910000000000"
#define ALERT_PHONE_2 ""            // optional second number, leave "" to disable
#define PATIENT_LABEL "Worker 1"    // appears in the SMS

// ---- Pins (ESP32 DevKit V1) ----
#define PIN_LM35      34   // ADC1 input-only pin (ADC2 pins don't work while Wi-Fi is on)
#define PIN_DHT       4
#define DHT_TYPE      DHT11
#define PIN_RELAY_PUMP 26  // relay channel 1 -> water pump / spray nozzle
#define PIN_RELAY_FAN  27  // relay channel 2 -> cooling fan
#define PIN_BUZZER    25
#define PIN_LED       2    // on-board LED
#define GSM_RX        16   // ESP32 RX2  <- SIM800L TX
#define GSM_TX        17   // ESP32 TX2  -> SIM800L RX (use a voltage divider if your module needs it)

// Most low-cost relay boards switch ON when the input is LOW.
#define RELAY_ACTIVE_LOW 1

// LM35 calibration: measured offset in deg C (compare with a clinical thermometer and adjust)
#define LM35_OFFSET_C 0.0f

#define SAMPLE_PERIOD_MS 1000
