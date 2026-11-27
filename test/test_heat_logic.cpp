// Host unit tests for heat_logic.h.  Build & run:
//   g++ -std=c++17 -Wall -Wextra -I../firmware/heat_stroke_esp32 test_heat_logic.cpp -o t && ./t
#include <cstdio>
#include <cstdlib>
#include "heat_logic.h"

using namespace heat;
static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { std::printf("FAIL: %s\n", msg); fails++; } else std::printf("ok   %s\n", msg); } while (0)

int main() {
  // Heat index sanity vs NOAA table: 32 C, 70% RH -> ~41 C ; 25 C, 40% -> ~25 C
  float h1 = heatIndexC(32, 70), h2 = heatIndexC(25, 40);
  CHECK(h1 > 39.5f && h1 < 42.5f, "heat index 32C/70% ~ 41C (NOAA)");
  CHECK(h2 > 24.0f && h2 < 26.5f, "heat index 25C/40% ~ 25C");
  CHECK(isnan(heatIndexC(30, NAN)), "heat index NaN when DHT11 fails");

  {  // normal person, comfortable room
    Controller c; Outputs o{};
    for (uint32_t t = 1000; t <= 10000; t += 1000) o = c.update(36.5f, 26, 50, t);
    CHECK(o.level == Level::NORMAL && !o.fan && !o.pump, "normal: no fan, no pump");
  }
  {  // hot humid room only -> WARNING, fan on, no spray
    Controller c; Outputs o{};
    for (uint32_t t = 1000; t <= 5000; t += 1000) o = c.update(36.8f, 33, 70, t);
    CHECK(o.level == Level::WARNING && o.fan && !o.pump, "hot room: WARNING, fan only");
  }
  {  // single noisy spike must not trigger CRITICAL
    Controller c; Outputs o = c.update(41.0f, 30, 50, 1000);
    o = c.update(36.6f, 30, 50, 2000);
    CHECK(o.level != Level::CRITICAL && !o.sendAlertSms, "one spike: no CRITICAL, no SMS");
  }
  {  // heat stroke episode
    Controller c; Outputs o{}; int sms = 0, rec = 0; uint32_t pumpOn = 0;
    for (uint32_t t = 1000; t <= 3000; t += 1000) { o = c.update(40.2f, 36, 60, t); sms += o.sendAlertSms; }
    CHECK(o.level == Level::CRITICAL, "3 readings >= 39.5C: CRITICAL");
    CHECK(sms == 1, "exactly one SMS on entering CRITICAL");
    CHECK(o.fan && o.pump && o.buzzer, "CRITICAL: fan + spray + buzzer");
    for (uint32_t t = 4000; t <= 30000; t += 1000) { o = c.update(40.0f, 36, 60, t); sms += o.sendAlertSms; pumpOn += o.pump; }
    CHECK(sms == 1, "no SMS spam within 5 min");
    CHECK(pumpOn > 0 && pumpOn < 27, "pump pulses, not continuous");
    o = c.update(39.2f, 36, 30, 31000);  // within hysteresis (39.5 - 0.5 = 39.0), dry air
    CHECK(o.level == Level::CRITICAL, "39.2C stays CRITICAL (hysteresis)");
    o = c.update(38.6f, 30, 40, 32000); rec += o.sendRecoverySms;
    CHECK(o.level == Level::WARNING && rec == 1 && !o.pump && o.fan, "cools to 38.6C: WARNING, recovery SMS, spray off, fan on");
    for (uint32_t t = 33000; t <= 36000; t += 1000) o = c.update(37.0f, 27, 45, t);
    CHECK(o.level == Level::NORMAL && !o.fan, "back to NORMAL, fan off");
  }
  {  // SMS repeats every 5 minutes if still critical
    Controller c; Outputs o{}; int sms = 0;
    for (uint32_t t = 1000; t <= 310000 + 3000; t += 1000) { o = c.update(40.5f, 30, 50, t); sms += o.sendAlertSms; }
    CHECK(sms == 2, "second SMS after 5 min still CRITICAL");
  }
  {  // spray safety cap
    Config cfg; cfg.maxSprayPerEpisodeMs = 9000; Controller c(cfg); Outputs o{}; uint32_t pumpTicks = 0;
    for (uint32_t t = 1000; t <= 120000; t += 1000) { o = c.update(40.5f, 30, 50, t); pumpTicks += o.pump; }
    CHECK(c.sprayedMs() <= 10000 && pumpTicks <= 11, "spray stops at safety cap");
  }
  {  // moderate body temp + dangerous heat index -> CRITICAL
    Controller c; Outputs o{};
    for (uint32_t t = 1000; t <= 3000; t += 1000) o = c.update(38.8f, 35, 75, t);
    CHECK(o.level == Level::CRITICAL, "38.8C + heat index danger: CRITICAL");
  }
  {  // sensor fault: unplugged LM35 reads ~0 C
    Controller c; Outputs o = c.update(0.4f, 30, 50, 1000);
    CHECK(o.level == Level::SENSOR_FAULT && o.sendFaultSms && !o.pump, "LM35 fault: fault SMS, never spray");
    o = c.update(0.4f, 30, 50, 2000);
    CHECK(!o.sendFaultSms, "fault SMS sent only once");
    o = c.update(36.5f, 26, 50, 3000);
    CHECK(o.level == Level::NORMAL, "recovers when sensor reads normally");
  }
  {  // DHT11 failure: body-temperature rules still work
    Controller c; Outputs o{};
    for (uint32_t t = 1000; t <= 3000; t += 1000) o = c.update(40.0f, NAN, NAN, t);
    CHECK(o.level == Level::CRITICAL && o.pump, "DHT11 down: still detects by body temp");
  }
  std::printf("\n%s (%d failure%s)\n", fails ? "TESTS FAILED" : "ALL TESTS PASSED", fails, fails == 1 ? "" : "s");
  return fails ? 1 : 0;
}
