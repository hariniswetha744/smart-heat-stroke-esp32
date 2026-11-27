// Smart Heat Stroke Detection and Response System (ESP32)
// Detects heat stroke risk from body temperature (LM35) and ambient heat index (DHT11),
// then acts: cooling fan, pulsed water spray, buzzer, and SMS alerts via SIM800L.
//
// Libraries: "DHT sensor library" by Adafruit (+ "Adafruit Unified Sensor").
// Board: ESP32 Dev Module (Arduino-ESP32 core 2.x or 3.x).
#include <DHT.h>
#include "config.h"
#include "heat_logic.h"

HardwareSerial gsm(2);
DHT dht(PIN_DHT, DHT_TYPE);
heat::Controller controller;  // thresholds: see heat::Config in heat_logic.h

static void setRelay(int pin, bool on) {
  digitalWrite(pin, (RELAY_ACTIVE_LOW ? !on : on) ? HIGH : LOW);
}

// LM35: 10 mV per deg C. Average 32 samples; analogReadMilliVolts uses the ESP32 calibration.
static float readBodyC() {
  uint32_t mv = 0;
  for (int i = 0; i < 32; i++) mv += analogReadMilliVolts(PIN_LM35);
  return (mv / 32.0f) / 10.0f + LM35_OFFSET_C;
}

// ---------------- SIM800L ----------------
static bool gsmCommand(const char* cmd, const char* expect, uint32_t timeoutMs) {
  while (gsm.available()) gsm.read();
  gsm.println(cmd);
  String buf;
  uint32_t t0 = millis();
  while (millis() - t0 < timeoutMs) {
    while (gsm.available()) buf += (char)gsm.read();
    if (buf.indexOf(expect) >= 0) return true;
    delay(10);
  }
  Serial.printf("GSM: '%s' -> no '%s' (%s)\n", cmd, expect, buf.c_str());
  return false;
}

static bool sendSmsTo(const char* number, const String& text) {
  if (number == nullptr || number[0] == '\0') return false;
  if (!gsmCommand("AT+CMGF=1", "OK", 2000)) return false;  // text mode
  String cmd = String("AT+CMGS=\"") + number + "\"";
  if (!gsmCommand(cmd.c_str(), ">", 5000)) return false;
  gsm.print(text);
  gsm.write(26);  // Ctrl+Z sends the message
  String buf;
  uint32_t t0 = millis();
  while (millis() - t0 < 20000) {
    while (gsm.available()) buf += (char)gsm.read();
    if (buf.indexOf("+CMGS") >= 0) return true;
    if (buf.indexOf("ERROR") >= 0) break;
    delay(20);
  }
  Serial.printf("SMS to %s failed: %s\n", number, buf.c_str());
  return false;
}

static void sendSms(const String& text) {
  Serial.println("SMS: " + text);
  sendSmsTo(ALERT_PHONE_1, text);
  sendSmsTo(ALERT_PHONE_2, text);
}

static String reading(float bodyC, float ambC, float rh, float hiC) {
  String s = String("Body ") + String(bodyC, 1) + "C";
  if (!isnan(ambC)) s += String(", room ") + String(ambC, 1) + "C/" + String(rh, 0) + "%RH";
  if (!isnan(hiC)) s += String(", heat index ") + String(hiC, 1) + "C";
  return s;
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_RELAY_PUMP, OUTPUT);
  pinMode(PIN_RELAY_FAN, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_LED, OUTPUT);
  setRelay(PIN_RELAY_PUMP, false);  // actuators off before anything else
  setRelay(PIN_RELAY_FAN, false);
  analogSetPinAttenuation(PIN_LM35, ADC_11db);
  dht.begin();
  gsm.begin(9600, SERIAL_8N1, GSM_RX, GSM_TX);
  delay(3000);  // SIM800L boot + network registration
  bool ok = gsmCommand("AT", "OK", 2000) && gsmCommand("AT+CREG?", "+CREG:", 2000);
  Serial.printf("Heat-stroke monitor started. GSM %s\n", ok ? "ready" : "NOT responding");
}

void loop() {
  static uint32_t last = 0;
  if (millis() - last < SAMPLE_PERIOD_MS) return;
  last = millis();

  float bodyC = readBodyC();
  float ambC = dht.readTemperature();
  float rh = dht.readHumidity();
  heat::Outputs o = controller.update(bodyC, ambC, rh, last);

  setRelay(PIN_RELAY_FAN, o.fan);
  setRelay(PIN_RELAY_PUMP, o.pump);
  digitalWrite(PIN_BUZZER, o.buzzer ? HIGH : LOW);
  digitalWrite(PIN_LED, o.level == heat::Level::NORMAL ? LOW : HIGH);

  Serial.printf("%s | body %.1fC room %.1fC rh %.0f%% HI %.1fC | fan %d pump %d\n",
                heat::levelName(o.level), bodyC, ambC, rh, o.heatIndexC, o.fan, o.pump);

  const String r = reading(bodyC, ambC, rh, o.heatIndexC);
  if (o.sendAlertSms)
    sendSms(String("HEAT STROKE ALERT: ") + PATIENT_LABEL + ". " + r +
            ". Cooling started (fan + water spray). Move to shade, call 108.");
  if (o.sendRecoverySms)
    sendSms(String("Update: ") + PATIENT_LABEL + " cooling down. " + r + ". Spray stopped, fan on.");
  if (o.sendFaultSms)
    sendSms(String("SENSOR FAULT on ") + PATIENT_LABEL + " monitor (body temp " + String(bodyC, 1) +
            "C). Check LM35 wiring.");
}
