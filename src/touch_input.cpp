#include "touch_input.h"
#include "config.h"
#include <Arduino.h>
#include <stdlib.h>

#ifdef CYD_2432S028R
#include <SPI.h>
#include <XPT2046_Touchscreen.h>
#endif

namespace {
bool g_touching = false;
bool g_sliderDrag = false;
int16_t g_startX = 0;
int16_t g_startY = 0;
int16_t g_lastX  = 0;
int16_t g_lastY  = 0;
int16_t g_lastDragX = -999;
uint32_t g_lastTouchMs   = 0;
uint32_t g_cooldownEndMs = 0;

#ifdef CYD_2432S028R
SPIClass g_touchSpi(VSPI);
XPT2046_Touchscreen g_ts(CYD_TOUCH_CS, CYD_TOUCH_IRQ);
uint8_t g_rotation = 1;
// {x0 (screen x=0), x1 (screen x=W-1), y0 (screen y=0), y1 (screen y=H-1), flags (bit0=swapXY)}
uint16_t g_cal[5] = {200, 3850, 240, 3850, 0};

bool readRawTouch(int16_t& rx, int16_t& ry) {
    if (!g_ts.tirqTouched() || !g_ts.touched()) {
        return false;
    }
    TS_Point p = g_ts.getPoint();
    if (p.z < TOUCH_THRESHOLD || p.z >= 3900) {
        return false;
    }
    rx = static_cast<int16_t>(p.x);
    ry = static_cast<int16_t>(p.y);
    return true;
}

bool readMappedTouch(int16_t& px, int16_t& py) {
    int16_t rx = 0, ry = 0;
    if (!readRawTouch(rx, ry)) {
        return false;
    }
    if (g_cal[4] & 1U) {
        const int16_t tmp = rx;
        rx = ry;
        ry = tmp;
    }
    const int32_t dx = static_cast<int32_t>(g_cal[1]) - static_cast<int32_t>(g_cal[0]);
    const int32_t dy = static_cast<int32_t>(g_cal[3]) - static_cast<int32_t>(g_cal[2]);
    if (dx == 0 || dy == 0) {
        return false;
    }
    int32_t sx = (static_cast<int32_t>(rx) - static_cast<int32_t>(g_cal[0])) * (SCREEN_W - 1) / dx;
    int32_t sy = (static_cast<int32_t>(ry) - static_cast<int32_t>(g_cal[2])) * (SCREEN_H - 1) / dy;
    sx = constrain(sx, 0, SCREEN_W - 1);
    sy = constrain(sy, 0, SCREEN_H - 1);
    if (g_rotation == 3) {
        sx = (SCREEN_W - 1) - sx;
        sy = (SCREEN_H - 1) - sy;
    }
    px = static_cast<int16_t>(sx);
    py = static_cast<int16_t>(sy);
    return true;
}

void sortInt16(int16_t* arr, int n) {
    for (int i = 1; i < n; ++i) {
        const int16_t v = arr[i];
        int j = i - 1;
        while (j >= 0 && arr[j] > v) {
            arr[j + 1] = arr[j];
            --j;
        }
        arr[j + 1] = v;
    }
}

void drawCrosshair(TFT_eSPI& tft, int16_t cx, int16_t cy, uint16_t col) {
    tft.drawCircle(cx, cy, 10, col);
    tft.drawFastHLine(cx - 14, cy, 29, col);
    tft.drawFastVLine(cx, cy - 14, 29, col);
}
#endif
} // namespace

void touchInit(uint8_t rotation) {
#ifdef CYD_2432S028R
    g_touchSpi.begin(CYD_TOUCH_CLK, CYD_TOUCH_MISO, CYD_TOUCH_MOSI, CYD_TOUCH_CS);
    g_ts.begin(g_touchSpi);
    g_ts.setRotation(1);
    g_rotation = rotation;
#else
    (void)rotation;
#endif
}

void touchSetRotation(uint8_t rotation) {
#ifdef CYD_2432S028R
    g_rotation = rotation;
#else
    (void)rotation;
#endif
}

void touchSetCal(const uint16_t cal[5]) {
#ifdef CYD_2432S028R
    if (cal[0] != cal[1] && cal[2] != cal[3]) {
        for (int i = 0; i < 5; ++i) {
            g_cal[i] = cal[i];
        }
    }
#else
    (void)cal;
#endif
}

bool touchCalibrateInteractive(TFT_eSPI& tft, uint16_t cal[5]) {
#ifdef CYD_2432S028R
    constexpr int16_t INSET = 16;
    const int16_t targets[4][2] = {
        {INSET, INSET},
        {static_cast<int16_t>(SCREEN_W - INSET), INSET},
        {static_cast<int16_t>(SCREEN_W - INSET), static_cast<int16_t>(SCREEN_H - INSET)},
        {INSET, static_cast<int16_t>(SCREEN_H - INSET)}
    };
    struct RawPt { int16_t x; int16_t y; };
    RawPt pts[4]{};

    for (int c = 0; c < 4; ++c) {
        const int16_t tx = targets[c][0];
        const int16_t ty = targets[c][1];
        drawCrosshair(tft, tx, ty, COL_ACCENT_2);

        int16_t rx = 0, ry = 0;
        while (!readRawTouch(rx, ry)) {
            delay(10);
        }

        int16_t xs[9]{}, ys[9]{};
        int collected = 0;
        while (collected < 9) {
            if (readRawTouch(rx, ry)) {
                xs[collected] = rx;
                ys[collected] = ry;
                ++collected;
            }
            delay(12);
        }
        sortInt16(xs, 9);
        sortInt16(ys, 9);
        pts[c].x = xs[4];
        pts[c].y = ys[4];

        drawCrosshair(tft, tx, ty, COL_BG);

        uint32_t releaseStart = millis();
        while ((millis() - releaseStart) < 180) {
            if (readRawTouch(rx, ry)) {
                releaseStart = millis();
            }
            delay(10);
        }
    }

    uint16_t flags = 0;
    if (abs(pts[1].x - pts[0].x) < abs(pts[1].y - pts[0].y)) {
        flags = 1;
        for (int i = 0; i < 4; ++i) {
            const int16_t tmp = pts[i].x;
            pts[i].x = pts[i].y;
            pts[i].y = tmp;
        }
    }

    if (g_rotation == 3) {
        RawPt tmp = pts[0];
        pts[0] = pts[2];
        pts[2] = tmp;
        tmp = pts[1];
        pts[1] = pts[3];
        pts[3] = tmp;
    }

    const int32_t rawLeft  = (static_cast<int32_t>(pts[0].x) + static_cast<int32_t>(pts[3].x)) / 2;
    const int32_t rawRight = (static_cast<int32_t>(pts[1].x) + static_cast<int32_t>(pts[2].x)) / 2;
    const int32_t rawTop   = (static_cast<int32_t>(pts[0].y) + static_cast<int32_t>(pts[1].y)) / 2;
    const int32_t rawBot   = (static_cast<int32_t>(pts[3].y) + static_cast<int32_t>(pts[2].y)) / 2;

    const int32_t spanX = (SCREEN_W - 1) - 2 * INSET;
    const int32_t spanY = (SCREEN_H - 1) - 2 * INSET;
    const int32_t dx = rawRight - rawLeft;
    const int32_t dy = rawBot - rawTop;

    int32_t x0 = constrain(rawLeft - (dx * INSET) / spanX, 0, 4095);
    int32_t x1 = constrain(rawRight + (dx * INSET) / spanX, 0, 4095);
    int32_t y0 = constrain(rawTop - (dy * INSET) / spanY, 0, 4095);
    int32_t y1 = constrain(rawBot + (dy * INSET) / spanY, 0, 4095);
    if (x0 == x1) x1 = constrain(x0 + 100, 0, 4095);
    if (y0 == y1) y1 = constrain(y0 + 100, 0, 4095);

    cal[0] = static_cast<uint16_t>(x0);
    cal[1] = static_cast<uint16_t>(x1);
    cal[2] = static_cast<uint16_t>(y0);
    cal[3] = static_cast<uint16_t>(y1);
    cal[4] = flags;
    touchSetCal(cal);
    return true;
#else
    tft.calibrateTouch(cal, COL_ACCENT_2, COL_BG, 16);
    tft.setTouch(cal);
    return true;
#endif
}

bool touchIsPressedNow(TFT_eSPI& tft) {
#ifdef CYD_2432S028R
    (void)tft;
    int16_t tx = 0, ty = 0;
    return readMappedTouch(tx, ty);
#else
    uint16_t tx = 0, ty = 0;
    return tft.getTouch(&tx, &ty, TOUCH_THRESHOLD);
#endif
}

TouchEvent touchPoll(TFT_eSPI& tft) {
    const uint32_t now = millis();
    if (!g_sliderDrag && now < g_cooldownEndMs) {
        return {TouchEventType::NONE, 0, 0};
    }

#ifdef CYD_2432S028R
    (void)tft;
    int16_t rx = 0, ry = 0;
    const bool down = readMappedTouch(rx, ry);
#else
    uint16_t rx = 0, ry = 0;
    const bool down = tft.getTouch(&rx, &ry, TOUCH_THRESHOLD);
#endif

    if (down) {
        const int16_t px = constrain(static_cast<int16_t>(rx), 0, SCREEN_W - 1);
        const int16_t py = constrain(static_cast<int16_t>(ry), 0, SCREEN_H - 1);
        if (!g_touching) {
            g_touching = true;
            g_startX = px;
            g_startY = py;
            g_lastX = px;
            g_lastY = py;
            g_lastTouchMs = now;
            if (py >= (NAV_BAR_Y - SY(10))) {
                g_sliderDrag = true;
                g_lastDragX = px;
                return {TouchEventType::DRAG, px, py};
            }
        } else {
            g_lastX = px;
            g_lastY = py;
            g_lastTouchMs = now;
            if (g_sliderDrag && abs(px - g_lastDragX) >= SX(4)) {
                g_lastDragX = px;
                return {TouchEventType::DRAG, px, py};
            }
        }
        return {TouchEventType::NONE, 0, 0};
    }

    if (g_touching && (now - g_lastTouchMs) >= 45) {
        g_touching = false;
        if (g_sliderDrag) {
            g_sliderDrag = false;
            g_cooldownEndMs = now + 90;
            return {TouchEventType::DRAG_END, g_lastX, g_lastY};
        }

        g_cooldownEndMs = now + TOUCH_COOLDOWN_MS;
        const int16_t dx = g_lastX - g_startX;
        const int16_t dy = g_lastY - g_startY;
        if (abs(dx) >= SWIPE_MIN_PX && abs(dx) * 10 > abs(dy) * 13) {
            return {dx < 0 ? TouchEventType::SWIPE_LEFT : TouchEventType::SWIPE_RIGHT, g_lastX, g_lastY};
        }
        return {TouchEventType::TAP, g_lastX, g_lastY};
    }

    return {TouchEventType::NONE, 0, 0};
}
