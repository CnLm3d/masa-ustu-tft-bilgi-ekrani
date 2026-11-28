#pragma once
#include "config.h"
#include "touch_input.h"
#include "types.h"
#include <TFT_eSPI.h>

constexpr Rect RECT_WEATHER_HERO = {SX(12), SY(30), SX(296), SY(91)};
constexpr Rect RECT_WEATHER_DAY[3] = {
    {SX(12),  SY(128), SX(94), SY(74)},
    {SX(113), SY(128), SX(94), SY(74)},
    {SX(214), SY(128), SX(94), SY(74)}
};

constexpr Rect RECT_WX24_BACK = {SX(8),   SY(210), SX(90),  SY(26)};
constexpr Rect RECT_WX24_PREV = {SX(104), SY(210), SX(102), SY(26)};
constexpr Rect RECT_WX24_NEXT = {SX(212), SY(210), SX(100), SY(26)};

void uiWeatherDraw(TFT_eSPI& tft, const DeviceConfig& cfg, const WeatherData& wx, bool fetching);
void uiWeatherTick(TFT_eSPI& tft, const DeviceConfig& cfg, const WeatherData& wx, uint32_t nowMs);
void uiWeatherDrawHourly(TFT_eSPI& tft, const DeviceConfig& cfg, const WeatherData& wx, uint8_t dayIdx, bool fetching);
void uiWeatherLeave();
