#pragma once
#include <math.h>
#include <stddef.h>
#include <stdint.h>

struct ForecastDay {
  char date[11] = "";                    // "2026-12-23"
  int code = -1;                         // WMO weather code
  float high = NAN, low = NAN;           // Celsius
  float rainChance = NAN;                // per cent
};

struct ForecastHour {
  char time[6] = "";                     // local, "14:00"
  int code = -1;
  bool day = true;
  float temp = NAN, feels = NAN;         // Celsius
  float rainChance = NAN, rainMm = NAN;  // per cent, millimetres in the hour
  float wind = NAN, gust = NAN, windFrom = NAN;   // knots, knots, degrees
  float cloud = NAN, humidity = NAN;     // per cent
};

struct Weather {
  static constexpr int DAYS = 4;         // today and the next three
  static constexpr int HOURS = 24;       // from the current hour
  bool valid = false;                    // false until the first good reply
  bool failed = false;                   // the latest attempt did not work
  uint32_t fetchedMs = 0;
  int code = -1;
  bool day = true;
  // Celsius, per cent, hPa, knots, degrees and metres. NAN when missing.
  float temp = NAN, feels = NAN, dewPoint = NAN, humidity = NAN, cloud = NAN, pressure = NAN;
  float wind = NAN, gust = NAN, windFrom = NAN, visibility = NAN;
  char sunrise[6] = "", sunset[6] = "";  // local time, "08:04"
  ForecastDay days[DAYS];
  int hourCount = 0;
  ForecastHour hours[HOURS];
};

const char* weatherText(int code);
bool parseWeather(const char* json, size_t len, Weather& out);

// Returns the latest weather, and refreshes it in the background when it is
// old. Nothing is downloaded until this is first called.
void weatherBegin();
Weather weatherNow();
