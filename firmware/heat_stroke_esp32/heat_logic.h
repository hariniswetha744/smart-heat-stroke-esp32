// heat_logic.h - hardware-independent decision logic for the heat-stroke system.
// Pure C++ (no Arduino calls) so it can be unit-tested on a PC: see test/test_heat_logic.cpp.
#pragma once
#include <math.h>
#include <stdint.h>

namespace heat {

enum class Level : uint8_t { NORMAL, WARNING, CRITICAL, SENSOR_FAULT };

struct Config {
  float warnBodyC = 38.0f;          // LM35 skin temperature for WARNING
  float critBodyC = 39.5f;          // LM35 skin temperature for CRITICAL
  float critBodyWithHeatC = 38.5f;  // CRITICAL also if body >= this AND heat index is dangerous
  float warnHeatIndexC = 32.0f;     // NOAA "extreme caution"
  float dangerHeatIndexC = 41.0f;   // NOAA "danger"
  float hysteresisC = 0.5f;         // must fall this far below a threshold to step down
  uint8_t confirmReadings = 3;      // consecutive readings needed to enter CRITICAL
  float minValidBodyC = 10.0f;      // LM35 readings outside this range = wiring/sensor fault
  float maxValidBodyC = 50.0f;
  uint32_t sprayOnMs = 3000;        // pump pulse length
  uint32_t sprayPeriodMs = 15000;   // one pulse every period while CRITICAL
  uint32_t maxSprayPerEpisodeMs = 120000;  // safety cap on total spraying per episode
  uint32_t smsRepeatMs = 300000;    // re-send SMS every 5 min while still CRITICAL
};

struct Outputs {
  Level level = Level::NORMAL;
  bool fan = false;
  bool pump = false;
  bool buzzer = false;
  bool sendAlertSms = false;     // edge: send "heat stroke" SMS now
  bool sendRecoverySms = false;  // edge: send "recovered" SMS now
  bool sendFaultSms = false;     // edge: send "sensor fault" SMS now
  float heatIndexC = NAN;
};

// NOAA Rothfusz regression (computed in Fahrenheit, returned in Celsius).
// Returns NAN if humidity is unavailable. Below ~27 C the simple formula is used.
inline float heatIndexC(float tempC, float rh) {
  if (isnan(tempC) || isnan(rh)) return NAN;
  float T = tempC * 9.0f / 5.0f + 32.0f;
  float hi = 0.5f * (T + 61.0f + (T - 68.0f) * 1.2f + rh * 0.094f);
  if ((hi + T) / 2.0f >= 80.0f) {
    hi = -42.379f + 2.04901523f * T + 10.14333127f * rh - 0.22475541f * T * rh
         - 0.00683783f * T * T - 0.05481717f * rh * rh + 0.00122874f * T * T * rh
         + 0.00085282f * T * rh * rh - 0.00000199f * T * T * rh * rh;
    if (rh < 13.0f && T >= 80.0f && T <= 112.0f)
      hi -= ((13.0f - rh) / 4.0f) * sqrtf((17.0f - fabsf(T - 95.0f)) / 17.0f);
    else if (rh > 85.0f && T >= 80.0f && T <= 87.0f)
      hi += ((rh - 85.0f) / 10.0f) * ((87.0f - T) / 5.0f);
  }
  return (hi - 32.0f) * 5.0f / 9.0f;
}

class Controller {
 public:
  explicit Controller(const Config& c = Config()) : cfg_(c) {}

  // Call once per reading (e.g. every second). bodyC from LM35, ambientC/rh from DHT11 (NAN if failed).
  Outputs update(float bodyC, float ambientC, float rh, uint32_t nowMs) {
    Outputs o;
    o.heatIndexC = heatIndexC(ambientC, rh);

    if (isnan(bodyC) || bodyC < cfg_.minValidBodyC || bodyC > cfg_.maxValidBodyC) {
      critCount_ = 0;
      if (level_ != Level::SENSOR_FAULT) o.sendFaultSms = true;
      level_ = Level::SENSOR_FAULT;
      o.level = level_;
      o.buzzer = true;  // fail loud, but never spray on a bad reading
      return o;
    }

    const bool hiDanger = !isnan(o.heatIndexC) && o.heatIndexC >= cfg_.dangerHeatIndexC;
    const bool hiWarn = !isnan(o.heatIndexC) && o.heatIndexC >= cfg_.warnHeatIndexC;
    const bool critNow = bodyC >= cfg_.critBodyC || (bodyC >= cfg_.critBodyWithHeatC && hiDanger);
    const bool warnNow = bodyC >= cfg_.warnBodyC || hiWarn;

    const Level prev = level_;
    if (level_ == Level::SENSOR_FAULT) level_ = Level::NORMAL;  // sensor came back

    if (critNow) {
      if (critCount_ < 255) critCount_++;
    } else {
      critCount_ = 0;
    }

    if (level_ != Level::CRITICAL && critCount_ >= cfg_.confirmReadings) {
      level_ = Level::CRITICAL;
      episodeStart_ = nowMs;
      sprayedMs_ = 0;
      lastSms_ = nowMs;
      o.sendAlertSms = true;
    } else if (level_ == Level::CRITICAL) {
      // step down only after falling clearly below every CRITICAL condition
      const bool stillCrit = bodyC >= cfg_.critBodyC - cfg_.hysteresisC ||
                             (bodyC >= cfg_.critBodyWithHeatC - cfg_.hysteresisC && hiDanger);
      if (!stillCrit) {
        level_ = Level::WARNING;
        o.sendRecoverySms = true;
      } else if (nowMs - lastSms_ >= cfg_.smsRepeatMs) {
        lastSms_ = nowMs;
        o.sendAlertSms = true;
      }
    } else if (warnNow) {
      level_ = Level::WARNING;
    } else if (level_ == Level::WARNING) {
      const bool stillWarn = bodyC >= cfg_.warnBodyC - cfg_.hysteresisC ||
                             (!isnan(o.heatIndexC) && o.heatIndexC >= cfg_.warnHeatIndexC - cfg_.hysteresisC);
      if (!stillWarn) level_ = Level::NORMAL;
    }

    o.level = level_;
    o.fan = (level_ == Level::WARNING || level_ == Level::CRITICAL);
    o.buzzer = (level_ == Level::CRITICAL);

    if (level_ == Level::CRITICAL) {
      const uint32_t phase = (nowMs - episodeStart_) % cfg_.sprayPeriodMs;
      const bool wantSpray = phase < cfg_.sprayOnMs;
      if (wantSpray && sprayedMs_ < cfg_.maxSprayPerEpisodeMs) {
        o.pump = true;
        if (lastTick_ != 0 && prev == Level::CRITICAL) sprayedMs_ += nowMs - lastTick_;
      }
    }
    lastTick_ = nowMs;
    return o;
  }

  Level level() const { return level_; }
  uint32_t sprayedMs() const { return sprayedMs_; }

 private:
  Config cfg_;
  Level level_ = Level::NORMAL;
  uint8_t critCount_ = 0;
  uint32_t episodeStart_ = 0, sprayedMs_ = 0, lastSms_ = 0, lastTick_ = 0;
};

inline const char* levelName(Level l) {
  switch (l) {
    case Level::NORMAL: return "NORMAL";
    case Level::WARNING: return "WARNING";
    case Level::CRITICAL: return "CRITICAL";
    default: return "SENSOR_FAULT";
  }
}

}  // namespace heat
