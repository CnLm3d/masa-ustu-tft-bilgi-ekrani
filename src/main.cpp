#include "audio_radio.h"
#include "battery.h"
#include "config.h"
#include "fonts/SegoeUI14TR.h"
#include "fonts/SegoeUIBold18TR.h"
#include "led_strip.h"
#include "light_sensor.h"
#include "net_services.h"
#include "storage_portal.h"
#include "touch_input.h"
#include "types.h"
#include "ui_alarm.h"
#include "ui_clock.h"
#include "ui_common.h"
#include "ui_market.h"
#include "ui_music.h"
#include "ui_news.h"
#include "ui_pomodoro.h"
#include "ui_splash.h"
#include "ui_weather.h"
#include "ui_world.h"
#include "web_ui.h"
#include <Arduino.h>
#include <TFT_eSPI.h>
#include <WiFi.h>
#include <time.h>

namespace {
TFT_eSPI tft;
DeviceConfig g_cfg{};
WeatherData g_wx{};
NewsData g_news{};
MarketData g_mk{};
PomodoroState g_pomo{};
RadioState g_radio{};
FirmwareUpdateInfo g_upd{};

PageId g_page = PageId::CLOCK;
int8_t g_alarmEditIdx = -1;
int8_t g_wxDetailDay = -1;
uint8_t g_newsIdx = 0;
uint32_t g_newsCycleMs = 0;
uint32_t g_lastUiPollMs = 0;
uint32_t g_lastWxMs = 0;
uint32_t g_lastNewsMs = 0;
uint32_t g_lastMkMs = 0;
uint32_t g_lastRadioUpdatedMs = 0;
uint32_t g_lastUpdMs = 0;
uint32_t g_lastChimeMs = 0;
int g_lastWorldMin = -1;
int g_lastNightMin = -1;
int g_lastTopBarMin = -1;
bool g_lastFetching = false;
bool g_dirty = true;
bool g_webStarted = false;
bool g_draggingSlider = false;
bool g_updatePromptOpen = false;
bool g_updatePromptAutoShown = false;
uint8_t g_sliderPreviewIdx = 0;
uint32_t g_autoCycleLastMs = 0;
uint8_t g_marketFocusRow = 0;
uint32_t g_marketFocusMs = 0;

// Alarm ringing & snooze state
int8_t g_ringingIdx = -1;
int g_lastAlarmCheckMin = -1;
int8_t g_snoozeIdx = -1;
uint32_t g_snoozeUntilMs = 0;
uint32_t g_lastRingFlashMs = 0;
bool g_ringInvert = false;

// Night mode wake override (touch wakes for 2 minutes)
uint32_t g_nightWakeUntilMs = 0;

void showSplash(const char* subText) {
    uiBootSplashStatus(tft, subText);
}

void connectWifiWithUi() {
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.begin(g_cfg.ssid, g_cfg.pass);

    showSplash((String("Wi-Fi bağlanıyor: ") + g_cfg.ssid).c_str());

    const uint32_t startMs = millis();
    while (WiFi.status() != WL_CONNECTED && (millis() - startMs) < WIFI_CONNECT_TIMEOUT_MS) {
        if (touchIsPressedNow(tft)) {
            delay(350);
            if (touchIsPressedNow(tft)) {
                runSetupPortal(tft, g_cfg);
            }
        }
        delay(120);
    }

    if (WiFi.status() == WL_CONNECTED) {
        showSplash((String("deskhub.local • ") + WiFi.localIP().toString()).c_str());
        delay(800);
    } else {
        showSplash("Wi-Fi bekleniyor (arka planda denenecek)");
        delay(900);
    }
}

void onOtaProgress(uint8_t pct, const char* msg) {
    radioStop();
    uiDrawOtaScreen(tft, pct, msg);
    ledShowOtaProgress(pct);
}

void enterPage(PageId nextPage) {
    if (g_page == PageId::WEATHER && nextPage != PageId::WEATHER) {
        uiWeatherLeave();
    }
    g_page = nextPage;
    g_alarmEditIdx = -1;
    g_wxDetailDay = -1;
    g_draggingSlider = false;
    g_autoCycleLastMs = millis();
    g_dirty = true;
    webUiSetActivePage(g_page);
    ldrTick(millis(), g_cfg, g_page == PageId::NIGHT);
    if (g_page == PageId::CLOCK) {
        uiClockEnter(tft, g_cfg, g_wx);
        g_dirty = false;
    } else if (g_page == PageId::NEWS) {
        g_newsCycleMs = millis();
    } else if (g_page == PageId::WORLD) {
        g_lastWorldMin = -1;
    } else if (g_page == PageId::NIGHT) {
        g_lastNightMin = -1;
    } else if (g_page == PageId::MARKET) {
        g_lastTopBarMin = -1;
        g_marketFocusRow = 0;
        g_marketFocusMs = millis();
    } else if (g_page == PageId::WEATHER) {
        g_lastTopBarMin = -1;
    } else if (g_page == PageId::MUSIC) {
        radioCopyState(g_radio);
    }
}

void stepNews(int delta, uint32_t now) {
    if (!g_news.valid || g_news.count == 0) return;
    int next = (static_cast<int>(g_newsIdx) + delta) % static_cast<int>(g_news.count);
    if (next < 0) next += g_news.count;
    g_newsIdx = static_cast<uint8_t>(next);
    g_newsCycleMs = now;
    g_dirty = true;
}

bool alarmMatchesDay(uint8_t repeatMode, int wday) {
    if (repeatMode == 1) return wday >= 1 && wday <= 5;
    if (repeatMode == 2) return wday == 0 || wday == 6;
    return true;
}

void stopBuzzer() {
    if (g_cfg.buzzerPin > 0) {
        noTone(g_cfg.buzzerPin);
    }
}

void checkAlarmsAndNight(uint32_t now) {
    if (g_snoozeIdx >= 0 && now >= g_snoozeUntilMs) {
        radioStop();
        g_ringingIdx = g_snoozeIdx;
        g_snoozeIdx = -1;
        g_ringInvert = false;
        uiAlarmRingingDraw(tft, g_cfg.alarms[g_ringingIdx], false);
        return;
    }

    struct tm ti{};
    if (!getLocalTime(&ti, 2)) return;

    const int curMinKey = ti.tm_hour * 60 + ti.tm_min;
    if (curMinKey != g_lastAlarmCheckMin) {
        g_lastAlarmCheckMin = curMinKey;
        for (int8_t i = 0; i < 3; ++i) {
            const AlarmItem& a = g_cfg.alarms[i];
            if (a.enabled && a.hour == ti.tm_hour && a.minute == ti.tm_min &&
                alarmMatchesDay(a.repeatMode, ti.tm_wday)) {
                radioStop();
                g_ringingIdx = i;
                g_ringInvert = false;
                uiAlarmRingingDraw(tft, a, false);
                return;
            }
        }
    }

    // Auto Night Mode check (scheduled hours and/or sustained LDR darkness)
    if (g_ringingIdx < 0 && now >= g_nightWakeUntilMs) {
        bool wantNight = false;
        bool hasSchedule = false;
        bool inSchedule = false;
        if (g_cfg.nightEnabled) {
            hasSchedule = true;
            const uint8_t h = static_cast<uint8_t>(ti.tm_hour);
            const uint8_t s = g_cfg.nightStartHour;
            const uint8_t e = g_cfg.nightEndHour;
            inSchedule = (s < e) ? (h >= s && h < e) : (h >= s || h < e);
            if (inSchedule) wantNight = true;
        }
        const bool ldrNightEn = (g_cfg.ldrAutoNight && ldrIsSupported());
        if (ldrNightEn && ldrIsDarkSustained()) {
            wantNight = true;
        }

        const bool canEnterNight = (g_page == PageId::CLOCK || (ldrNightEn && (g_page == PageId::WEATHER || g_page == PageId::MARKET)));
        if (wantNight && canEnterNight) {
            enterPage(PageId::NIGHT);
        } else if (g_page == PageId::NIGHT) {
            const bool scheduleDone = (!hasSchedule || !inSchedule);
            const bool ldrBrightDone = (!ldrNightEn || ldrIsBrightSustained());
            if ((hasSchedule || ldrNightEn) && scheduleDone && ldrBrightDone) {
                enterPage(PageId::CLOCK);
            }
        }
    }
}

void handleTouchEvent(const TouchEvent& ev, uint32_t now) {
    if (ev.type == TouchEventType::NONE) return;
    g_autoCycleLastMs = now;

    // 1) Ringing alarm has highest priority
    if (g_ringingIdx >= 0) {
        if (ev.type == TouchEventType::TAP || ev.type == TouchEventType::DRAG_END) {
            if (RECT_RING_STOP.contains(ev.x, ev.y)) {
                stopBuzzer();
                g_ringingIdx = -1;
                enterPage(g_page);
            } else if (RECT_RING_SNOOZE.contains(ev.x, ev.y)) {
                stopBuzzer();
                g_snoozeIdx = g_ringingIdx;
                g_snoozeUntilMs = now + 5UL * 60UL * 1000UL;
                g_ringingIdx = -1;
                enterPage(g_page);
            }
        }
        return;
    }

    // 2) Night Mode wakes up on any tap for 2 minutes
    if (g_page == PageId::NIGHT) {
        g_nightWakeUntilMs = now + 120000UL;
        enterPage(PageId::CLOCK);
        return;
    }

    // 2b) GitHub firmware update confirmation modal
    if (g_updatePromptOpen) {
        if (ev.type != TouchEventType::TAP && ev.type != TouchEventType::DRAG_END) return;
        if (RECT_UPD_SKIP.contains(ev.x, ev.y)) {
            strlcpy(g_cfg.skippedUpdateVer, g_upd.latestVer, sizeof(g_cfg.skippedUpdateVer));
            saveConfig(g_cfg);
            g_updatePromptOpen = false;
            enterPage(g_page);
        } else if (RECT_UPD_INSTALL.contains(ev.x, ev.y)) {
            g_updatePromptOpen = false;
            if (!netPerformGithubOta(g_upd.downloadUrl, onOtaProgress)) {
                delay(2000);
                enterPage(PageId::SETTINGS);
            }
        }
        return;
    }

    // 3) Settings sub-page (does not use bottom slider)
    if (g_page == PageId::SETTINGS) {
        if (ev.type != TouchEventType::TAP && ev.type != TouchEventType::DRAG_END) return;
        if (RECT_SET_WIFI.contains(ev.x, ev.y)) {
            radioStop();
            runSetupPortal(tft, g_cfg);
        } else if (RECT_SET_CAL.contains(ev.x, ev.y)) {
            runTouchCalibration(tft);
            uiSettingsDraw(tft, g_cfg, g_upd);
        } else if (RECT_SET_THEME.contains(ev.x, ev.y)) {
            g_cfg.lightTheme = !g_cfg.lightTheme;
            uiSetLightTheme(g_cfg.lightTheme);
            saveConfig(g_cfg);
            uiSettingsDraw(tft, g_cfg, g_upd);
        } else if (RECT_SET_LDR.contains(ev.x, ev.y) && ldrIsSupported()) {
            g_cfg.ldrEnabled = !g_cfg.ldrEnabled;
            saveConfig(g_cfg);
            ldrTick(now, g_cfg, false);
            uiSettingsDraw(tft, g_cfg, g_upd);
        } else if (RECT_SET_UPDATE.contains(ev.x, ev.y)) {
            if (g_upd.available) {
                g_updatePromptOpen = true;
                uiDrawUpdatePrompt(tft, g_upd);
            } else if (!g_upd.checking) {
                g_upd.checking = true;
                uiSettingsDraw(tft, g_cfg, g_upd);
                netRequestUpdateCheck(true);
            }
        } else if (RECT_SET_BACK.contains(ev.x, ev.y)) {
            enterPage(PageId::MENU);
        }
        return;
    }

    // 3b) Weather 24-hour detail sub-page
    if (g_page == PageId::WEATHER && g_wxDetailDay >= 0) {
        if (ev.type == TouchEventType::SWIPE_RIGHT) {
            if (g_wxDetailDay > 0) { --g_wxDetailDay; g_dirty = true; }
            return;
        }
        if (ev.type == TouchEventType::SWIPE_LEFT) {
            if (g_wxDetailDay < 3) { ++g_wxDetailDay; g_dirty = true; }
            return;
        }
        if (ev.type != TouchEventType::TAP && ev.type != TouchEventType::DRAG_END) return;
        if (uiGetTopPillRect().contains(ev.x, ev.y) || RECT_WX24_BACK.contains(ev.x, ev.y)) {
            g_wxDetailDay = -1;
            g_dirty = true;
        } else if (RECT_WX24_PREV.contains(ev.x, ev.y) && g_wxDetailDay > 0) {
            --g_wxDetailDay;
            g_dirty = true;
        } else if (RECT_WX24_NEXT.contains(ev.x, ev.y) && g_wxDetailDay < 3) {
            ++g_wxDetailDay;
            g_dirty = true;
        }
        return;
    }

    // 4) Interactive Bottom 9-Page Slider (Drag & Snap Release)
    if (ev.type == TouchEventType::DRAG) {
        const uint8_t idx = uiSliderIndexFromX(ev.x);
        if (!g_draggingSlider || idx != g_sliderPreviewIdx) {
            g_draggingSlider = true;
            g_sliderPreviewIdx = idx;
            drawBottomNav(tft, idx, true);
        }
        return;
    }
    if (ev.type == TouchEventType::DRAG_END) {
        g_draggingSlider = false;
        const uint8_t idx = uiSliderIndexFromX(ev.x);
        enterPage(uiSliderPageAt(idx));
        return;
    }

    // 5) Horizontal swipes across all 9 pages (News cycles headlines first)
    if (ev.type == TouchEventType::SWIPE_LEFT) {
        if (g_page == PageId::NEWS && g_news.valid && g_news.count > 1) stepNews(1, now);
        else {
            uint8_t cur = static_cast<uint8_t>(g_page);
            if (cur >= SLIDER_PAGE_COUNT) cur = 0;
            enterPage(uiSliderPageAt((cur + 1) % SLIDER_PAGE_COUNT));
        }
        return;
    }
    if (ev.type == TouchEventType::SWIPE_RIGHT) {
        if (g_page == PageId::NEWS && g_news.valid && g_news.count > 1) stepNews(-1, now);
        else {
            uint8_t cur = static_cast<uint8_t>(g_page);
            if (cur >= SLIDER_PAGE_COUNT) cur = 0;
            enterPage(uiSliderPageAt((cur + SLIDER_PAGE_COUNT - 1) % SLIDER_PAGE_COUNT));
        }
        return;
    }

    // 6) Top bar contextual right pill
    if (uiGetTopPillRect().contains(ev.x, ev.y)) {
        if (g_page == PageId::CLOCK) {
            g_cfg.clockTheme = (g_cfg.clockTheme + 1) % static_cast<uint8_t>(ClockTheme::COUNT);
            saveConfig(g_cfg);
            enterPage(PageId::CLOCK);
        } else if (g_page == PageId::WEATHER) {
            g_cfg.weatherStyle = (g_cfg.weatherStyle + 1) % 3;
            saveConfig(g_cfg);
            uiWeatherLeave();
            g_dirty = true;
        } else if (g_page == PageId::MARKET) {
            netRequestMarketRefresh();
            g_dirty = true;
        } else if (g_page == PageId::NEWS) {
            netRequestNewsRefresh(g_cfg.newsTopic);
            g_dirty = true;
        } else if (g_page == PageId::POMODORO) {
            g_pomo.longPreset = !g_pomo.longPreset;
            g_pomo.running = false;
            g_pomo.onBreak = false;
            g_pomo.totalSec = g_pomo.longPreset ? (50 * 60) : (25 * 60);
            g_pomo.remainingSec = g_pomo.totalSec;
            g_dirty = true;
        } else if (g_page == PageId::MUSIC) {
            radioPlay(g_cfg.radioActiveIdx);
            g_dirty = true;
        } else {
            enterPage(PageId::SETTINGS);
        }
        return;
    }

    // 7) Page-specific touch actions
    if (g_page == PageId::MENU) {
        const PageId targets[8] = {
            PageId::CLOCK, PageId::WEATHER, PageId::MARKET, PageId::WORLD,
            PageId::ALARM, PageId::NEWS, PageId::POMODORO, PageId::MUSIC
        };
        for (int i = 0; i < 8; ++i) {
            if (RECT_MENU_TILES[i].contains(ev.x, ev.y)) {
                enterPage(targets[i]);
                return;
            }
        }
        if (RECT_MENU_CYCLE.contains(ev.x, ev.y)) {
            g_cfg.autoCycle = !g_cfg.autoCycle;
            saveConfig(g_cfg);
            g_autoCycleLastMs = now;
            g_dirty = true;
            return;
        }
        if (RECT_MENU_THEME.contains(ev.x, ev.y)) {
            g_cfg.lightTheme = !g_cfg.lightTheme;
            uiSetLightTheme(g_cfg.lightTheme);
            saveConfig(g_cfg);
            g_dirty = true;
            return;
        }
    } else if (g_page == PageId::CLOCK) {
        if (ev.y >= SY(170) && ev.y < NAV_BAR_Y) {
            enterPage(PageId::WEATHER);
        } else if (ev.x >= SX(160)) {
            uiClockTriggerDemo(tft, g_cfg, g_wx);
        } else {
            netRequestTimeSync();
            netRequestWeatherRefresh();
            netRequestMarketRefresh();
        }
    } else if (g_page == PageId::MUSIC) {
        if (RECT_MUS_STATION.contains(ev.x, ev.y) || RECT_MUS_NEXT.contains(ev.x, ev.y)) {
            if (g_cfg.radioStationCount > 0) {
                g_cfg.radioActiveIdx = (g_cfg.radioActiveIdx + 1) % g_cfg.radioStationCount;
                saveRadioStations(g_cfg);
            }
            radioNext();
            g_dirty = true;
        } else if (RECT_MUS_PREV.contains(ev.x, ev.y)) {
            if (g_cfg.radioStationCount > 0) {
                g_cfg.radioActiveIdx = (g_cfg.radioActiveIdx + g_cfg.radioStationCount - 1) % g_cfg.radioStationCount;
                saveRadioStations(g_cfg);
            }
            radioPrev();
            g_dirty = true;
        } else if (RECT_MUS_PLAY.contains(ev.x, ev.y)) {
            radioToggle();
            g_dirty = true;
        } else if (RECT_MUS_VOLDN.contains(ev.x, ev.y)) {
            g_cfg.volume = (g_cfg.volume >= 10) ? static_cast<uint8_t>(g_cfg.volume - 10) : 0;
            saveConfig(g_cfg);
            radioSetVolume(g_cfg.volume);
            g_dirty = true;
        } else if (RECT_MUS_VOLUP.contains(ev.x, ev.y)) {
            g_cfg.volume = (g_cfg.volume <= 90) ? static_cast<uint8_t>(g_cfg.volume + 10) : 100;
            saveConfig(g_cfg);
            radioSetVolume(g_cfg.volume);
            g_dirty = true;
        }
    } else if (g_page == PageId::WEATHER) {
        if (RECT_WEATHER_HERO.contains(ev.x, ev.y)) {
            if (g_wx.valid) {
                uiWeatherLeave();
                g_wxDetailDay = 0;
            } else {
                netRequestWeatherRefresh();
            }
            g_dirty = true;
        } else {
            for (int i = 0; i < 3; ++i) {
                if (RECT_WEATHER_DAY[i].contains(ev.x, ev.y) && g_wx.valid) {
                    uiWeatherLeave();
                    g_wxDetailDay = static_cast<int8_t>(i + 1);
                    g_dirty = true;
                    break;
                }
            }
        }
    } else if (g_page == PageId::MARKET && g_mk.valid) {
        if (ev.y >= SY(27) && ev.y < SY(207)) {
            const uint8_t tappedRow = static_cast<uint8_t>(constrain((ev.y - SY(27)) / SY(36), 0, 4));
            const uint8_t prevRow = g_marketFocusRow;
            g_marketFocusRow = tappedRow;
            g_marketFocusMs = now;
            uiMarketUpdateHighlight(tft, g_mk, prevRow, g_marketFocusRow);
        }
    } else if (g_page == PageId::NEWS) {
        if (RECT_NEWS_PREV.contains(ev.x, ev.y)) {
            stepNews(-1, now);
        } else if (RECT_NEWS_NEXT.contains(ev.x, ev.y)) {
            stepNews(1, now);
        } else if (RECT_NEWS_TOPIC.contains(ev.x, ev.y)) {
            g_cfg.newsTopic = (g_cfg.newsTopic + 1) % static_cast<uint8_t>(NewsTopic::COUNT);
            saveConfig(g_cfg);
            g_newsIdx = 0;
            g_newsCycleMs = now;
            netRequestNewsRefresh(g_cfg.newsTopic);
            g_dirty = true;
        }
    } else if (g_page == PageId::ALARM) {
        if (g_alarmEditIdx >= 0 && g_alarmEditIdx < 3) {
            AlarmItem& a = g_cfg.alarms[g_alarmEditIdx];
            if (RECT_AEDIT_H_DEC.contains(ev.x, ev.y)) a.hour = (a.hour + 23) % 24;
            else if (RECT_AEDIT_H_INC.contains(ev.x, ev.y)) a.hour = (a.hour + 1) % 24;
            else if (RECT_AEDIT_M_DEC.contains(ev.x, ev.y)) a.minute = (a.minute + 55) % 60;
            else if (RECT_AEDIT_M_INC.contains(ev.x, ev.y)) a.minute = (a.minute + 5) % 60;
            else if (RECT_AEDIT_REP.contains(ev.x, ev.y)) a.repeatMode = (a.repeatMode + 1) % 3;
            else if (RECT_AEDIT_DONE.contains(ev.x, ev.y)) {
                saveConfig(g_cfg);
                g_alarmEditIdx = -1;
            }
            g_dirty = true;
        } else {
            for (int i = 0; i < 3; ++i) {
                if (RECT_ALARM_TOGGLE[i].contains(ev.x, ev.y)) {
                    g_cfg.alarms[i].enabled = !g_cfg.alarms[i].enabled;
                    saveConfig(g_cfg);
                    g_dirty = true;
                    return;
                }
                if (RECT_ALARM_EDIT[i].contains(ev.x, ev.y)) {
                    g_alarmEditIdx = i;
                    g_dirty = true;
                    return;
                }
            }
        }
    } else if (g_page == PageId::POMODORO) {
        if (RECT_POMO_TOGGLE.contains(ev.x, ev.y)) {
            g_pomo.running = !g_pomo.running;
            g_pomo.lastTickMs = now;
            g_dirty = true;
        } else if (RECT_POMO_RESET.contains(ev.x, ev.y)) {
            g_pomo.running = false;
            g_pomo.onBreak = false;
            g_pomo.totalSec = g_pomo.longPreset ? (50 * 60) : (25 * 60);
            g_pomo.remainingSec = g_pomo.totalSec;
            g_dirty = true;
        } else if (RECT_POMO_PRESET.contains(ev.x, ev.y)) {
            g_pomo.longPreset = !g_pomo.longPreset;
            g_pomo.running = false;
            g_pomo.onBreak = false;
            g_pomo.totalSec = g_pomo.longPreset ? (50 * 60) : (25 * 60);
            g_pomo.remainingSec = g_pomo.totalSec;
            g_dirty = true;
        }
    }
}

void handleWebAction(const WebAction& act) {
    if (act.type == WebActionType::NONE) return;
    if (act.type == WebActionType::SWITCH_PAGE) {
        enterPage(static_cast<PageId>(act.value));
    } else if (act.type == WebActionType::APPLY_THEME) {
        if (g_page == PageId::CLOCK) enterPage(PageId::CLOCK);
    } else if (act.type == WebActionType::APPLY_UI_THEME) {
        uiSetLightTheme(g_cfg.lightTheme);
        enterPage(g_page);
    } else if (act.type == WebActionType::APPLY_ROTATION) {
        tft.setRotation(g_cfg.rotation);
        touchSetRotation(g_cfg.rotation);
        enterPage(g_page);
    } else if (act.type == WebActionType::CONFIG_UPDATED) {
        uiSetLightTheme(g_cfg.lightTheme);
        batterySetEnabled(g_cfg.batteryEnabled);
        g_dirty = true;
        if (g_page == PageId::CLOCK || g_page == PageId::MENU || g_page == PageId::SETTINGS) {
            enterPage(g_page);
        }
    } else if (act.type == WebActionType::RADIO_UPDATED) {
        if (g_page == PageId::MUSIC) g_dirty = true;
    } else if (act.type == WebActionType::LED_UPDATED) {
        ledUpdateConfig(g_cfg);
    } else if (act.type == WebActionType::REFRESH_ALL) {
        netRequestTimeSync();
        netRequestWeatherRefresh();
        netRequestMarketRefresh();
        netRequestNewsRefresh(g_cfg.newsTopic);
        g_dirty = true;
    } else if (act.type == WebActionType::START_CALIBRATION) {
        runTouchCalibration(tft);
        enterPage(g_page);
    } else if (act.type == WebActionType::START_PORTAL) {
        radioStop();
        runSetupPortal(tft, g_cfg);
    }
}
} // namespace

void setup() {
    Serial.begin(115200);
    loadConfig(g_cfg);
    uiSetLightTheme(g_cfg.lightTheme);
    batteryInit(g_cfg.batteryEnabled);
    ledInit(g_cfg);
    webUiSetOtaCallback(onOtaProgress);

#ifdef CYD_2432S028R
    ledcAttach(CYD_BL_PIN, 5000, 8);
#endif
    ldrInit();

    tft.init();
    tft.setRotation(g_cfg.rotation);
    touchInit(g_cfg.rotation);
    tft.fillScreen(COL_BG);

    uint16_t cal[5] = {0};
    if (loadTouchCal(cal)) {
#ifdef CYD_2432S028R
        touchSetCal(cal);
#else
        tft.setTouch(cal);
#endif
    } else {
        runTouchCalibration(tft);
    }

    if (needsSetup(g_cfg)) {
        runSetupPortal(tft, g_cfg);
    }

    uiBootSplashRun(tft);
    connectWifiWithUi();
    netInit(g_cfg);
    netStartTask();
    radioInit(g_cfg);
    radioStartTask();
    uiPomodoroInit(g_pomo);

    if (WiFi.status() == WL_CONNECTED) {
        webUiStart(g_cfg);
        g_webStarted = true;
    }

    enterPage(PageId::CLOCK);
}

void loop() {
    const uint32_t now = millis();

    if (!g_webStarted && WiFi.status() == WL_CONNECTED) {
        webUiStart(g_cfg);
        g_webStarted = true;
    }
    webUiLoop();
    handleWebAction(webUiPollAction());

    handleTouchEvent(touchPoll(tft), now);
    batteryTick(now);
    ldrTick(now, g_cfg, g_page == PageId::NIGHT);
    if (g_page == PageId::WEATHER && g_wxDetailDay < 0 && !g_draggingSlider && !g_dirty && !g_updatePromptOpen && g_wx.valid && g_ringingIdx < 0) {
        uiWeatherTick(tft, g_cfg, g_wx, now);
    }

    // 5x WS2812B LED status & visualizer update
    ledTick(now, g_cfg, g_page, g_ringingIdx >= 0, g_pomo, g_radio, g_wx, g_mk, g_marketFocusRow, netIsWifiConnected());

    // Alarm ringing flash & PCM5102A chime / optional buzzer
    if (g_ringingIdx >= 0) {
        if ((now - g_lastRingFlashMs) >= 550) {
            g_lastRingFlashMs = now;
            g_ringInvert = !g_ringInvert;
            uiAlarmRingingDraw(tft, g_cfg.alarms[g_ringingIdx], g_ringInvert);
            if (g_cfg.buzzerPin > 0 && g_ringInvert) {
                tone(g_cfg.buzzerPin, 2200, 200);
            }
            if ((now - g_lastChimeMs) >= 1800) {
                g_lastChimeMs = now;
                audioPlayChime();
            }
        }
        delay(5);
        return;
    }

    if (uiPomodoroTick(g_pomo, now) && g_page == PageId::POMODORO) {
        g_dirty = true;
    }

    if ((now - g_lastUiPollMs) >= 100) {
        g_lastUiPollMs = now;
        netCopyWeather(g_wx);
        netCopyNews(g_news);
        netCopyMarket(g_mk);
        netCopyUpdateInfo(g_upd);
        radioCopyState(g_radio);
        const bool fetching = netIsFetching();

        checkAlarmsAndNight(now);

        if (g_upd.updatedAtMs != g_lastUpdMs) {
            g_lastUpdMs = g_upd.updatedAtMs;
            if (g_page == PageId::SETTINGS || g_page == PageId::MENU) {
                g_dirty = true;
            }
            if (g_upd.available && !g_updatePromptOpen && g_ringingIdx < 0 &&
                g_page != PageId::NIGHT && !g_draggingSlider) {
                const bool notSkipped = (strcmp(g_upd.latestVer, g_cfg.skippedUpdateVer) != 0);
                if (g_upd.manualTrigger || (!g_updatePromptAutoShown && notSkipped)) {
                    g_updatePromptAutoShown = true;
                    g_updatePromptOpen = true;
                    uiDrawUpdatePrompt(tft, g_upd);
                }
            }
        }

        if (g_wx.updatedAtMs != g_lastWxMs) {
            g_lastWxMs = g_wx.updatedAtMs;
            if (g_page == PageId::WEATHER) g_dirty = true;
        }
        if (g_news.updatedAtMs != g_lastNewsMs) {
            g_lastNewsMs = g_news.updatedAtMs;
            if (g_page == PageId::NEWS) g_dirty = true;
        }
        if (g_mk.updatedAtMs != g_lastMkMs) {
            g_lastMkMs = g_mk.updatedAtMs;
            if (g_page == PageId::MARKET) g_dirty = true;
        }
        if (g_radio.updatedAtMs != g_lastRadioUpdatedMs) {
            g_lastRadioUpdatedMs = g_radio.updatedAtMs;
            if (g_page == PageId::MUSIC) g_dirty = true;
        }
        if (fetching != g_lastFetching) {
            g_lastFetching = fetching;
            if (g_page != PageId::CLOCK && g_page != PageId::NIGHT && g_page != PageId::SETTINGS) {
                g_dirty = true;
            }
        }

        if (!g_draggingSlider && !g_updatePromptOpen && g_cfg.autoCycle && g_ringingIdx < 0 &&
            (g_page == PageId::CLOCK || (g_page == PageId::WEATHER && g_wxDetailDay < 0) || g_page == PageId::MARKET)) {
            const uint32_t holdMs = (g_page == PageId::CLOCK) ? AUTO_CYCLE_CLOCK_HOLD_MS : AUTO_CYCLE_MS;
            if ((now - g_autoCycleLastMs) >= holdMs) {
                g_autoCycleLastMs = now;
                if (g_page == PageId::CLOCK) enterPage(PageId::WEATHER);
                else if (g_page == PageId::WEATHER) enterPage(PageId::MARKET);
                else enterPage(PageId::CLOCK);
            }
        }

        if (g_cfg.autoCycle && (g_page == PageId::WEATHER || g_page == PageId::MARKET)) {
            struct tm ti{};
            if (getLocalTime(&ti, 2)) {
                if (g_lastTopBarMin >= 0 && ti.tm_min != g_lastTopBarMin) {
                    g_dirty = true;
                }
                g_lastTopBarMin = ti.tm_min;
            }
        }

        if (g_draggingSlider || g_updatePromptOpen) {
            // Keep interactive slider or update confirmation modal undisturbed
        } else if (g_page == PageId::CLOCK) {
            uiClockTick(tft, g_cfg, g_wx, fetching);
        } else if (g_page == PageId::WORLD) {
            struct tm ti{};
            if (getLocalTime(&ti, 2) && ti.tm_min != g_lastWorldMin) {
                g_lastWorldMin = ti.tm_min;
                g_dirty = true;
            }
        } else if (g_page == PageId::NIGHT) {
            struct tm ti{};
            if (getLocalTime(&ti, 2) && ti.tm_min != g_lastNightMin) {
                g_lastNightMin = ti.tm_min;
                g_dirty = true;
            }
        } else if (g_page == PageId::NEWS && g_news.valid && g_news.count > 1) {
            if ((now - g_newsCycleMs) >= NEWS_AUTO_CYCLE_MS) {
                g_newsCycleMs = now;
                g_newsIdx = (g_newsIdx + 1) % g_news.count;
                g_dirty = true;
            }
        } else if (g_page == PageId::MARKET && g_mk.valid && !g_dirty) {
            if ((now - g_marketFocusMs) >= 2500UL) {
                const uint8_t prev = g_marketFocusRow;
                g_marketFocusRow = (g_marketFocusRow + 1) % 5;
                g_marketFocusMs = now;
                uiMarketUpdateHighlight(tft, g_mk, prev, g_marketFocusRow);
            }
        } else if (g_page == PageId::MUSIC && g_radio.isPlaying && !g_dirty) {
            uiMusicDrawMeter(tft, g_radio);
        }

        if (!g_draggingSlider && !g_updatePromptOpen && g_dirty) {
            g_dirty = false;
            switch (g_page) {
                case PageId::WEATHER:
                    if (g_wxDetailDay >= 0) uiWeatherDrawHourly(tft, g_cfg, g_wx, static_cast<uint8_t>(g_wxDetailDay), fetching);
                    else uiWeatherDraw(tft, g_cfg, g_wx, fetching);
                    break;
                case PageId::MARKET:   uiMarketDraw(tft, g_cfg, g_mk, g_marketFocusRow, fetching); break;
                case PageId::WORLD:    uiWorldDraw(tft, g_cfg, fetching); break;
                case PageId::ALARM:    uiAlarmDraw(tft, g_cfg, g_alarmEditIdx, fetching); break;
                case PageId::NEWS:     uiNewsDraw(tft, g_news, g_newsIdx, fetching); break;
                case PageId::POMODORO: uiPomodoroDraw(tft, g_pomo, fetching); break;
                case PageId::MUSIC:    uiMusicDraw(tft, g_radio, fetching); break;
                case PageId::MENU:     uiMenuDraw(tft, g_cfg, g_upd.available); break;
                case PageId::SETTINGS: uiSettingsDraw(tft, g_cfg, g_upd); break;
                case PageId::NIGHT:    uiNightDraw(tft, g_cfg, g_wx); break;
                default: break;
            }
        }
    }

    delay(5);
}
