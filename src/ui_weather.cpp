#include "ui_weather.h"
#include "config.h"
#include "fonts/SegoeUI14TR.h"
#include "fonts/SegoeUIBold18TR.h"
#include "fonts/SegoeUIBold42Temp.h"
#include "net_services.h"
#include "ui_common.h"
#include <math.h>
#include <time.h>

namespace {
TFT_eSprite* g_wxSpr = nullptr;
int16_t g_sprW = 0;
int16_t g_sprH = 0;
uint8_t g_sprDepth = 0;
uint32_t g_lastAnimMs = 0;
uint8_t g_lastStyleDrawn = 255;

uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
    return static_cast<uint16_t>(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

uint16_t blend565(uint16_t c1, uint16_t c2, uint8_t t255) {
    const uint8_t r1 = static_cast<uint8_t>(((c1 >> 11) & 0x1F) * 255 / 31);
    const uint8_t g1 = static_cast<uint8_t>(((c1 >> 5) & 0x3F) * 255 / 63);
    const uint8_t b1 = static_cast<uint8_t>((c1 & 0x1F) * 255 / 31);
    const uint8_t r2 = static_cast<uint8_t>(((c2 >> 11) & 0x1F) * 255 / 31);
    const uint8_t g2 = static_cast<uint8_t>(((c2 >> 5) & 0x3F) * 255 / 63);
    const uint8_t b2 = static_cast<uint8_t>((c2 & 0x1F) * 255 / 31);
    const uint8_t inv = static_cast<uint8_t>(255 - t255);
    return rgb565(
        static_cast<uint8_t>((r1 * inv + r2 * t255) / 255),
        static_cast<uint8_t>((g1 * inv + g2 * t255) / 255),
        static_cast<uint8_t>((b1 * inv + b2 * t255) / 255));
}

template <typename CanvasT>
void fillVerticalGradient(CanvasT& c, int16_t x, int16_t y, int16_t w, int16_t h,
                          uint16_t topCol, uint16_t botCol) {
    if (h <= 1) {
        c.fillRect(x, y, w, h, topCol);
        return;
    }
    for (int16_t row = 0; row < h; ++row) {
        const uint8_t t = static_cast<uint8_t>((static_cast<int32_t>(row) * 255) / (h - 1));
        c.drawFastHLine(x, y + row, w, blend565(topCol, botCol, t));
    }
}

void getSkyPalette(int wmo, bool isDay, bool light, uint16_t& topCol, uint16_t& botCol, uint16_t& accCol) {
    if (!light) {
        if (wmo <= 1 && !isDay) {
            topCol = rgb565(8, 14, 38);   botCol = rgb565(18, 34, 72);  accCol = rgb565(120, 168, 255);
        } else if (wmo <= 1) {
            topCol = rgb565(18, 58, 114); botCol = rgb565(120, 62, 12); accCol = rgb565(255, 180, 36);
        } else if (wmo <= 48) {
            topCol = rgb565(28, 44, 68);  botCol = rgb565(44, 60, 82);  accCol = rgb565(142, 188, 232);
        } else if ((wmo >= 71 && wmo <= 77) || wmo == 85 || wmo == 86) {
            topCol = rgb565(22, 44, 74);  botCol = rgb565(38, 76, 112); accCol = rgb565(212, 242, 255);
        } else if (wmo >= 95) {
            topCol = rgb565(28, 18, 58);  botCol = rgb565(50, 28, 84);  accCol = rgb565(188, 96, 255);
        } else {
            topCol = rgb565(12, 32, 62);  botCol = rgb565(20, 60, 96);  accCol = rgb565(40, 224, 255);
        }
    } else {
        if (wmo <= 1 && !isDay) {
            topCol = rgb565(182, 198, 234); botCol = rgb565(218, 226, 246); accCol = rgb565(30, 58, 138);
        } else if (wmo <= 1) {
            topCol = rgb565(186, 226, 255); botCol = rgb565(255, 230, 178); accCol = rgb565(196, 86, 0);
        } else if (wmo <= 48) {
            topCol = rgb565(206, 224, 242); botCol = rgb565(234, 240, 248); accCol = rgb565(38, 84, 138);
        } else if ((wmo >= 71 && wmo <= 77) || wmo == 85 || wmo == 86) {
            topCol = rgb565(214, 236, 255); botCol = rgb565(242, 249, 255); accCol = rgb565(0, 102, 158);
        } else if (wmo >= 95) {
            topCol = rgb565(198, 188, 232); botCol = rgb565(224, 218, 244); accCol = rgb565(88, 20, 158);
        } else {
            topCol = rgb565(184, 212, 238); botCol = rgb565(218, 234, 248); accCol = rgb565(0, 92, 156);
        }
    }
}

uint16_t tempColor(float tempC, bool light) {
    if (tempC <= 2.0f)  return light ? rgb565(0, 102, 170)  : rgb565(78, 228, 255);
    if (tempC <= 15.0f) return light ? rgb565(0, 80, 200)   : rgb565(56, 147, 255);
    if (tempC <= 22.0f) return light ? rgb565(0, 122, 40)   : rgb565(45, 210, 100);
    return light ? rgb565(200, 68, 0) : rgb565(255, 138, 32);
}

const char* dayLabelFromIso(const char* iso, int offsetIdx) {
    if (offsetIdx == 0) return "Bugün";
    if (offsetIdx == 1) return "Yarın";
    int y = 0, m = 0, d = 0;
    if (sscanf(iso, "%d-%d-%d", &y, &m, &d) == 3) {
        struct tm t{};
        t.tm_year = y - 1900;
        t.tm_mon = m - 1;
        t.tm_mday = d;
        t.tm_hour = 12;
        mktime(&t);
        if (t.tm_wday >= 0 && t.tm_wday < 7) {
            return TR_DAYS_SHORT[t.tm_wday];
        }
    }
    return "---";
}

template <typename CanvasT>
void drawCloudShapeTo(CanvasT& c, int16_t cx, int16_t cy, int16_t r, uint16_t col) {
    const int16_t r1 = (r * 42) / 100;
    const int16_t r2 = (r * 54) / 100;
    const int16_t r3 = (r * 38) / 100;
    c.fillCircle(cx - (r * 35) / 100, cy + (r * 12) / 100, r1, col);
    c.fillCircle(cx, cy - (r * 8) / 100, r2, col);
    c.fillCircle(cx + (r * 38) / 100, cy + (r * 15) / 100, r3, col);
    c.fillRoundRect(cx - (r * 62) / 100, cy + (r * 10) / 100,
                    (r * 124) / 100, (r * 42) / 100, max<int16_t>(1, (r * 18) / 100), col);
}

template <typename CanvasT>
void drawAnimatedIcon(CanvasT& c, int16_t cx, int16_t cy, int16_t r,
                      int wmoCode, bool isDay, uint32_t frameMs, bool light, uint16_t maskBg) {
    const float ts = static_cast<float>(frameMs) * 0.001f;
    const uint16_t sunCol = light ? rgb565(224, 112, 0) : rgb565(255, 184, 36);
    const uint16_t sunCore = light ? rgb565(255, 152, 0) : rgb565(255, 232, 102);
    const uint16_t cloudCol = light ? rgb565(82, 101, 122) : rgb565(226, 237, 248);
    const uint16_t stormCol = light ? rgb565(60, 70, 88) : rgb565(140, 154, 176);
    const uint16_t rainCol = light ? rgb565(0, 102, 204) : rgb565(56, 200, 255);

    if (wmoCode == 0) {
        if (isDay) {
            const float aura = 0.66f + 0.08f * sinf(ts * 3.2f);
            c.drawCircle(cx, cy, static_cast<int16_t>(r * aura), sunCol);
            c.fillCircle(cx, cy, (r * 44) / 100, sunCol);
            c.fillCircle(cx - r / 12, cy - r / 12, (r * 26) / 100, sunCore);
            for (int a = 0; a < 8; ++a) {
                const float ang = a * 0.785398f + ts * 0.75f;
                const float r1 = r * 0.56f;
                const float r2 = r * (0.84f + 0.09f * sinf(ts * 4.0f + a));
                const int16_t x1 = cx + static_cast<int16_t>(cosf(ang) * r1);
                const int16_t y1 = cy + static_cast<int16_t>(sinf(ang) * r1);
                const int16_t x2 = cx + static_cast<int16_t>(cosf(ang) * r2);
                const int16_t y2 = cy + static_cast<int16_t>(sinf(ang) * r2);
                c.drawLine(x1, y1, x2, y2, sunCol);
                c.drawLine(x1 + 1, y1, x2 + 1, y2, sunCol);
            }
        } else {
            const uint16_t moonCol = light ? rgb565(56, 88, 168) : rgb565(255, 228, 132);
            c.fillCircle(cx, cy, (r * 46) / 100, moonCol);
            c.fillCircle(cx + (r * 22) / 100, cy - (r * 14) / 100, (r * 38) / 100, maskBg);
            const int8_t sx[3] = {12, -14, 5};
            const int8_t sy[3] = {-10, -4, 12};
            for (int s = 0; s < 3; ++s) {
                const float tw = fabsf(sinf(ts * 2.8f + s * 2.0f));
                const uint16_t scol = (tw > 0.45f) ? (light ? COL_ACCENT : TFT_WHITE) : COL_MUTED;
                const int16_t px = cx + (sx[s] * r) / 22;
                const int16_t py = cy + (sy[s] * r) / 22;
                c.fillCircle(px, py, (tw > 0.7f) ? 2 : 1, scol);
            }
        }
        return;
    }

    if (wmoCode == 1 || wmoCode == 2) {
        const int16_t bob = static_cast<int16_t>(sinf(ts * 1.8f) * (r * 0.09f));
        c.fillCircle(cx - (r * 28) / 100 + bob / 2, cy - (r * 26) / 100, (r * 30) / 100,
                     isDay ? sunCol : (light ? rgb565(56, 88, 168) : sunCore));
        drawCloudShapeTo(c, cx + (r * 10) / 100 + bob, cy + (r * 8) / 100, (r * 78) / 100, cloudCol);
        return;
    }

    if (wmoCode == 3) {
        const int16_t bob = static_cast<int16_t>(sinf(ts * 1.5f) * (r * 0.09f));
        drawCloudShapeTo(c, cx + bob, cy, (r * 88) / 100, cloudCol);
        return;
    }

    if (wmoCode == 45 || wmoCode == 48) {
        for (int i = -1; i <= 1; ++i) {
            const int16_t drift = static_cast<int16_t>(sinf(ts * 1.6f + i * 1.2f) * 3.0f);
            const int16_t ly = cy + i * ((r * 28) / 100);
            c.fillRoundRect(cx - (r * 62) / 100 + drift, ly - 2, (r * 124) / 100, 4, 2, cloudCol);
        }
        return;
    }

    if ((wmoCode >= 51 && wmoCode <= 67) || (wmoCode >= 80 && wmoCode <= 82)) {
        drawCloudShapeTo(c, cx, cy - (r * 18) / 100, (r * 80) / 100, cloudCol);
        for (int i = -1; i <= 1; ++i) {
            const float ph = fmodf(ts * 2.1f + (i + 1) * 0.33f, 1.0f);
            const int16_t rx = cx + i * ((r * 28) / 100) - static_cast<int16_t>(ph * r * 0.14f);
            const int16_t ry = cy + (r * 20) / 100 + static_cast<int16_t>(ph * r * 0.36f);
            c.drawLine(rx, ry, rx - 3, ry + (r * 24) / 100, rainCol);
            c.drawLine(rx + 1, ry, rx - 2, ry + (r * 24) / 100, rainCol);
        }
        return;
    }

    if ((wmoCode >= 71 && wmoCode <= 77) || wmoCode == 85 || wmoCode == 86) {
        drawCloudShapeTo(c, cx, cy - (r * 18) / 100, (r * 80) / 100, cloudCol);
        const uint16_t snowCol = light ? rgb565(0, 115, 158) : TFT_WHITE;
        for (int i = -1; i <= 1; ++i) {
            const float ph = fmodf(ts * 1.1f + (i + 1) * 0.35f, 1.0f);
            const int16_t sx = cx + i * ((r * 28) / 100) + static_cast<int16_t>(sinf(ts * 3.0f + i) * 2.5f);
            const int16_t sy = cy + (r * 24) / 100 + static_cast<int16_t>(ph * r * 0.42f);
            c.fillCircle(sx, sy, 2, snowCol);
        }
        return;
    }

    const bool flash = ((frameMs / 100UL) % 24UL) < 2UL;
    drawCloudShapeTo(c, cx, cy - (r * 18) / 100, (r * 80) / 100,
                     flash ? rgb565(205, 215, 230) : stormCol);
    const uint16_t boltCol = flash ? TFT_WHITE : rgb565(255, 212, 38);
    c.fillTriangle(cx + 2, cy + (r * 10) / 100,
                   cx - (r * 22) / 100, cy + (r * 44) / 100,
                   cx + (r * 6) / 100, cy + (r * 44) / 100, boltCol);
    c.fillTriangle(cx - (r * 4) / 100, cy + (r * 38) / 100,
                   cx + (r * 20) / 100, cy + (r * 38) / 100,
                   cx - (r * 12) / 100, cy + (r * 74) / 100, boltCol);
}

void ensureSprite(TFT_eSPI& tft, int16_t w, int16_t h, uint8_t depth) {
    if (g_wxSpr && g_sprW == w && g_sprH == h && g_sprDepth == depth) {
        return;
    }
    uiWeatherLeave();
    g_wxSpr = new TFT_eSprite(&tft);
    g_wxSpr->setColorDepth(depth);
    if (!g_wxSpr->createSprite(w, h)) {
        delete g_wxSpr;
        g_wxSpr = nullptr;
        return;
    }
    g_sprW = w;
    g_sprH = h;
    g_sprDepth = depth;
}

void pushStyle0Or1Icon(TFT_eSPI& tft, const DeviceConfig& cfg, const WeatherData& wx, uint32_t nowMs) {
    const int16_t sw = SX(54);
    const int16_t sh = SY(54);
    ensureSprite(tft, sw, sh, 16);
    if (!g_wxSpr) return;

    const bool light = uiIsLightTheme();
    const uint8_t style = cfg.weatherStyle % 3;

    if (style == 0) {
        uint16_t cTop, cBot, cAcc;
        getSkyPalette(wx.wmoCode, wx.isDay, light, cTop, cBot, cAcc);
        const uint16_t localTop = blend565(cTop, cBot, 24);
        const uint16_t localBot = blend565(cTop, cBot, 196);
        fillVerticalGradient(*g_wxSpr, 0, 0, sw, sh, localTop, localBot);
        drawAnimatedIcon(*g_wxSpr, sw / 2, sh / 2, SR(21), wx.wmoCode, wx.isDay, nowMs, light, blend565(localTop, localBot, 120));
        g_wxSpr->pushSprite(SX(20), SY(39));
    } else {
        g_wxSpr->fillSprite(COL_CARD_TOP);
        drawAnimatedIcon(*g_wxSpr, sw / 2, sh / 2, SR(21), wx.wmoCode, wx.isDay, nowMs, light, COL_CARD_TOP);
        g_wxSpr->pushSprite(SX(230), SY(48));
    }
}

void pushStyle2Diorama(TFT_eSPI& tft, const WeatherData& wx, uint32_t nowMs) {
    const int16_t sw = SX(292);
    const int16_t sh = SY(66);
    ensureSprite(tft, sw, sh, 8);
    if (!g_wxSpr) return;

    const bool light = uiIsLightTheme();
    uint16_t cTop, cBot, cAcc;
    getSkyPalette(wx.wmoCode, wx.isDay, light, cTop, cBot, cAcc);
    fillVerticalGradient(*g_wxSpr, 0, 0, sw, sh, cTop, cBot);

    const float ts = static_cast<float>(nowMs) * 0.001f;
    // Drifting background cloud
    const int16_t cloudX = static_cast<int16_t>(fmodf(ts * 16.0f, static_cast<float>(sw + SX(60)))) - SX(30);
    const uint16_t softCloud = light ? blend565(cTop, TFT_WHITE, 180) : blend565(cTop, TFT_WHITE, 45);
    drawCloudShapeTo(*g_wxSpr, cloudX, SY(16), SR(13), softCloud);

    // Horizon hill silhouettes
    const uint16_t hillCol = light ? blend565(cBot, rgb565(30, 52, 82), 55) : blend565(cBot, TFT_BLACK, 110);
    g_wxSpr->fillCircle(SX(72), sh + SY(22), SR(44), hillCol);
    g_wxSpr->fillCircle(SX(215), sh + SY(28), SR(52), hillCol);

    // Ambient sky particles across diorama
    if ((wx.wmoCode >= 51 && wx.wmoCode <= 67) || (wx.wmoCode >= 80 && wx.wmoCode <= 82) || wx.wmoCode >= 95) {
        const uint16_t rCol = light ? rgb565(0, 90, 175) : rgb565(64, 224, 255);
        for (int i = 0; i < 16; ++i) {
            const int16_t px = static_cast<int16_t>((i * 19 + 8) % (sw - 4));
            const int16_t py = static_cast<int16_t>(fmodf(i * 13.0f + ts * (95.0f + (i % 3) * 20.0f), static_cast<float>(sh - 6)));
            g_wxSpr->drawLine(px, py, px - 2, py + 5, rCol);
        }
    } else if ((wx.wmoCode >= 71 && wx.wmoCode <= 77) || wx.wmoCode == 85 || wx.wmoCode == 86) {
        const uint16_t sCol = light ? rgb565(0, 110, 160) : TFT_WHITE;
        for (int i = 0; i < 16; ++i) {
            const int16_t px = static_cast<int16_t>(((i * 23) + static_cast<int>(sinf(ts * 2.0f + i) * 6.0f) + sw) % sw);
            const int16_t py = static_cast<int16_t>(fmodf(i * 11.0f + ts * (24.0f + (i % 4) * 6.0f), static_cast<float>(sh - 4)));
            g_wxSpr->fillCircle(px, py, (i % 3 == 0) ? 2 : 1, sCol);
        }
    } else if (!wx.isDay && wx.wmoCode <= 1) {
        for (int i = 0; i < 12; ++i) {
            const int16_t px = static_cast<int16_t>((i * 27 + 15) % (sw - 8));
            const int16_t py = static_cast<int16_t>((i * 17 + 6) % (sh / 2));
            if (((nowMs / 250UL + i) % 3UL) != 0) {
                g_wxSpr->drawPixel(px, py, light ? rgb565(30, 58, 138) : TFT_WHITE);
            }
        }
    }

    drawAnimatedIcon(*g_wxSpr, SX(36), sh / 2, SR(20), wx.wmoCode, wx.isDay, nowMs, light, blend565(cTop, cBot, 128));

    char tempBuf[16];
    snprintf(tempBuf, sizeof(tempBuf), "%.0f°C", wx.tempC);
    g_wxSpr->loadFont(SegoeUIBold42Temp);
    g_wxSpr->setTextDatum(TL_DATUM);
    g_wxSpr->setTextColor(COL_TEXT, cTop);
    g_wxSpr->drawString(tempBuf, SX(74), SY(4));
    g_wxSpr->unloadFont();

    g_wxSpr->loadFont(SegoeUI14TR);
    g_wxSpr->setTextDatum(TL_DATUM);
    g_wxSpr->setTextColor(cAcc, cBot);
    g_wxSpr->drawString(wmoToTurkish(wx.wmoCode), SX(76), SY(44));
    g_wxSpr->unloadFont();

    g_wxSpr->pushSprite(SX(14), SY(32));
}

void drawForecastRow(TFT_eSPI& tft, const WeatherData& wx, uint8_t style) {
    const bool light = uiIsLightTheme();
    const int16_t cardW = SX(94);
    const int16_t cardH = SY(74);
    const int16_t gap = SX(7);
    const int16_t startX = SX(12);
    const int16_t cardY = SY(128);

    float gMin = 99.0f, gMax = -99.0f;
    for (int i = 1; i <= 3; ++i) {
        if (wx.daily[i].tempMin < gMin) gMin = wx.daily[i].tempMin;
        if (wx.daily[i].tempMax > gMax) gMax = wx.daily[i].tempMax;
    }
    gMin -= 2.0f;
    gMax += 2.0f;
    const float span = max(1.0f, gMax - gMin);

    for (int i = 1; i <= 3; ++i) {
        const int16_t cx = startX + (i - 1) * (cardW + gap);
        tft.fillRoundRect(cx, cardY, cardW, cardH, 8, COL_SURFACE);
        tft.drawRoundRect(cx, cardY, cardW, cardH, 8, COL_BORDER);

        if (style == 0) {
            uint16_t strip = COL_ACCENT;
            if (wx.daily[i].wmoCode <= 1) strip = COL_ACCENT_2;
            else if (wx.daily[i].wmoCode >= 51) strip = COL_CYAN;
            tft.fillRoundRect(cx + SX(8), cardY + 1, cardW - SX(16), SY(3), 1, strip);
        }

        tft.loadFont(SegoeUI14TR);
        tft.setTextDatum(TC_DATUM);
        tft.setTextColor(COL_TEXT, COL_SURFACE);
        tft.drawString(dayLabelFromIso(wx.daily[i].dateIso, i), cx + cardW / 2, cardY + SY(6));
        tft.unloadFont();

        drawWeatherIcon(tft, cx + cardW / 2, cardY + SY(35), SR(12), wx.daily[i].wmoCode, true);

        if (style == 1) {
            const int16_t bx = cx + SX(10), bw = cardW - SX(20), by = cardY + SY(52);
            tft.fillRoundRect(bx, by, bw, SY(4), 2, COL_BG);
            const int16_t s = static_cast<int16_t>(((wx.daily[i].tempMin - gMin) / span) * bw);
            const int16_t e = static_cast<int16_t>(((wx.daily[i].tempMax - gMin) / span) * bw);
            const int16_t rw = max<int16_t>(SX(8), e - s);
            const uint16_t barCol = blend565(COL_CYAN, COL_ACCENT_2, static_cast<uint8_t>((s + e) * 127 / max<int16_t>(1, bw)));
            tft.fillRoundRect(bx + s, by, min<int16_t>(bw - s, rw), SY(4), 2, barCol);
        }

        char rangeBuf[20];
        snprintf(rangeBuf, sizeof(rangeBuf), "%.0f° / %.0f°", wx.daily[i].tempMax, wx.daily[i].tempMin);
        tft.loadFont(SegoeUI14TR);
        tft.setTextDatum(BC_DATUM);
        tft.setTextColor(style == 1 ? COL_TEXT : (light ? COL_ACCENT_2 : COL_ACCENT_2), COL_SURFACE);
        tft.drawString(rangeBuf, cx + cardW / 2, cardY + cardH - SY(4));
        tft.unloadFont();
    }
}
} // namespace

void uiWeatherLeave() {
    if (g_wxSpr) {
        g_wxSpr->deleteSprite();
        delete g_wxSpr;
        g_wxSpr = nullptr;
    }
    g_sprW = 0;
    g_sprH = 0;
    g_sprDepth = 0;
}

void uiWeatherDraw(TFT_eSPI& tft, const DeviceConfig& cfg, const WeatherData& wx, bool fetching) {
    tft.fillScreen(COL_BG);
    drawTopBar(tft, cfg.city, "Stil", netGetRssi(), netIsWifiConnected(), fetching, cfg.autoCycle);

    if (!wx.valid) {
        uiWeatherLeave();
        tft.fillRoundRect(SX(16), SY(44), SCREEN_W - SX(32), SY(136), 12, COL_SURFACE);
        tft.drawRoundRect(SX(16), SY(44), SCREEN_W - SX(32), SY(136), 12, COL_BORDER);
        tft.loadFont(SegoeUIBold18TR);
        tft.setTextDatum(MC_DATUM);
        tft.setTextColor(wx.hasError ? COL_ERR : COL_ACCENT, COL_SURFACE);
        tft.drawString(wx.hasError ? wx.errorMsg : "Hava durumu yükleniyor...",
                       SCREEN_W / 2, SY(102));
        tft.unloadFont();

        tft.loadFont(SegoeUI14TR);
        tft.setTextDatum(MC_DATUM);
        tft.setTextColor(COL_MUTED, COL_SURFACE);
        tft.drawString("Yenilemek için karta dokunun", SCREEN_W / 2, SY(132));
        tft.unloadFont();

        drawBottomNav(tft, 1);
        return;
    }

    const bool light = uiIsLightTheme();
    const uint8_t style = cfg.weatherStyle % 3;
    if (style != g_lastStyleDrawn) {
        uiWeatherLeave();
        g_lastStyleDrawn = style;
    }

    if (style == 0) {
        // 1. Sky Atmosphere Hero Gradient
        uint16_t cTop, cBot, cAcc;
        getSkyPalette(wx.wmoCode, wx.isDay, light, cTop, cBot, cAcc);
        fillVerticalGradient(tft, SX(12), SY(30), SX(296), SY(91), cTop, cBot);
        tft.drawRoundRect(SX(12), SY(30), SX(296), SY(91), 10, cAcc);

        pushStyle0Or1Icon(tft, cfg, wx, millis());

        char tempBuf[16];
        snprintf(tempBuf, sizeof(tempBuf), "%.0f°C", wx.tempC);
        tft.loadFont(SegoeUIBold42Temp);
        tft.setTextDatum(TL_DATUM);
        tft.setTextColor(COL_TEXT, cTop);
        tft.drawString(tempBuf, SX(82), SY(34));
        tft.unloadFont();

        tft.loadFont(SegoeUIBold18TR);
        tft.setTextDatum(TL_DATUM);
        tft.setTextColor(cAcc, cBot);
        tft.drawString(wmoToTurkish(wx.wmoCode), SX(84), SY(82));
        tft.unloadFont();

        char p1[18], p2[18], p3[18];
        snprintf(p1, sizeof(p1), "His: %.0f°", wx.feelsLikeC);
        snprintf(p2, sizeof(p2), "Nem: %%%d", wx.humidity);
        snprintf(p3, sizeof(p3), "Rüz: %.0f", wx.windKmh);
        const char* pTxt[3] = {p1, p2, p3};
        const uint16_t pCol[3] = {COL_ACCENT_2, COL_CYAN, COL_OK};

        tft.loadFont(SegoeUI14TR);
        tft.setTextDatum(MC_DATUM);
        for (int i = 0; i < 3; ++i) {
            const int16_t py = SY(36 + i * 25);
            tft.fillRoundRect(SX(218), py, SX(82), SY(21), 6, COL_SURFACE);
            tft.drawRoundRect(SX(218), py, SX(82), SY(21), 6, pCol[i]);
            tft.setTextColor(COL_TEXT, COL_SURFACE);
            tft.drawString(pTxt[i], SX(259), py + SY(10));
        }
        tft.unloadFont();
    } else if (style == 1) {
        // 2. Neon Station (Dynamic Temp Color + Telemetry Chips + Range Bars)
        tft.fillRoundRect(SX(12), SY(30), SX(296), SY(91), 10, COL_SURFACE);
        tft.drawRoundRect(SX(12), SY(30), SX(296), SY(91), 10, COL_BORDER);

        const uint16_t tCol = tempColor(wx.tempC, light);
        char tempBuf[16];
        snprintf(tempBuf, sizeof(tempBuf), "%.0f°C", wx.tempC);
        tft.loadFont(SegoeUIBold42Temp);
        tft.setTextDatum(TL_DATUM);
        tft.setTextColor(tCol, COL_SURFACE);
        tft.drawString(tempBuf, SX(22), SY(34));
        tft.unloadFont();

        tft.loadFont(SegoeUIBold18TR);
        tft.setTextDatum(TL_DATUM);
        tft.setTextColor(COL_TEXT, COL_SURFACE);
        tft.drawString(wmoToTurkish(wx.wmoCode), SX(22), SY(78));
        tft.unloadFont();

        char c1[20], c2[16], c3[16];
        snprintf(c1, sizeof(c1), "His %.0f°", wx.feelsLikeC);
        snprintf(c2, sizeof(c2), "Nem %%%d", wx.humidity);
        snprintf(c3, sizeof(c3), "%.0f km", wx.windKmh);
        const char* cTxt[3] = {c1, c2, c3};
        const uint16_t cCol[3] = {COL_ACCENT_2, COL_CYAN, COL_OK};
        const int16_t cX[3] = {SX(20), SX(86), SX(152)};
        const int16_t cW[3] = {SX(62), SX(62), SX(54)};

        tft.loadFont(SegoeUI14TR);
        tft.setTextDatum(MC_DATUM);
        for (int i = 0; i < 3; ++i) {
            tft.fillRoundRect(cX[i], SY(99), cW[i], SY(17), 5, COL_BG);
            tft.drawRoundRect(cX[i], SY(99), cW[i], SY(17), 5, cCol[i]);
            tft.setTextColor(cCol[i], COL_BG);
            tft.drawString(cTxt[i], cX[i] + cW[i] / 2, SY(107));
        }
        tft.unloadFont();

        tft.fillRoundRect(SX(214), SY(36), SX(86), SY(79), 9, COL_CARD_TOP);
        tft.drawRoundRect(SX(214), SY(36), SX(86), SY(79), 9, tCol);
        pushStyle0Or1Icon(tft, cfg, wx, millis());
    } else {
        // 3. Panoramic Live Diorama
        uint16_t cTop, cBot, cAcc;
        getSkyPalette(wx.wmoCode, wx.isDay, light, cTop, cBot, cAcc);
        tft.drawRoundRect(SX(12), SY(30), SX(296), SY(70), 10, cAcc);
        pushStyle2Diorama(tft, wx, millis());

        tft.fillRoundRect(SX(12), SY(104), SX(296), SY(19), 6, COL_SURFACE);
        tft.drawRoundRect(SX(12), SY(104), SX(296), SY(19), 6, COL_BORDER);

        char t1[24], t2[18], t3[22];
        snprintf(t1, sizeof(t1), "His: %.0f°", wx.feelsLikeC);
        snprintf(t2, sizeof(t2), "Nem: %%%d", wx.humidity);
        snprintf(t3, sizeof(t3), "Rüz: %.0f km/s", wx.windKmh);

        tft.loadFont(SegoeUI14TR);
        tft.setTextDatum(ML_DATUM);
        tft.setTextColor(COL_ACCENT_2, COL_SURFACE);
        tft.drawString(t1, SX(20), SY(113));
        tft.setTextDatum(MC_DATUM);
        tft.setTextColor(COL_CYAN, COL_SURFACE);
        tft.drawString(t2, SX(152), SY(113));
        tft.setTextDatum(MR_DATUM);
        tft.setTextColor(COL_OK, COL_SURFACE);
        tft.drawString(t3, SX(300), SY(113));
        tft.unloadFont();
    }

    drawForecastRow(tft, wx, style);
    drawBottomNav(tft, 1);
    g_lastAnimMs = millis();
}

void uiWeatherTick(TFT_eSPI& tft, const DeviceConfig& cfg, const WeatherData& wx, uint32_t nowMs) {
    if (!wx.valid) return;
    if ((nowMs - g_lastAnimMs) < 75UL) return;
    g_lastAnimMs = nowMs;

    const uint8_t style = cfg.weatherStyle % 3;
    if (style == 2) {
        pushStyle2Diorama(tft, wx, nowMs);
    } else {
        pushStyle0Or1Icon(tft, cfg, wx, nowMs);
    }
}

void uiWeatherDrawHourly(TFT_eSPI& tft, const DeviceConfig& cfg, const WeatherData& wx, uint8_t dayIdx, bool fetching) {
    if (dayIdx > 3) dayIdx = 0;
    const bool light = uiIsLightTheme();
    tft.fillScreen(COL_BG);

    char hdr[48];
    snprintf(hdr, sizeof(hdr), "%s • %s", cfg.city, dayLabelFromIso(wx.daily[dayIdx].dateIso, dayIdx));
    drawTopBar(tft, hdr, "Geri", netGetRssi(), netIsWifiConnected(), fetching, cfg.autoCycle);

    if (!wx.valid || !wx.hasHourly) {
        tft.fillRoundRect(SX(16), SY(46), SCREEN_W - SX(32), SY(132), 10, COL_SURFACE);
        tft.drawRoundRect(SX(16), SY(46), SCREEN_W - SX(32), SY(132), 10, COL_BORDER);
        tft.loadFont(SegoeUIBold18TR);
        tft.setTextDatum(MC_DATUM);
        tft.setTextColor(COL_ACCENT, COL_SURFACE);
        tft.drawString("24 Saatlik Veri Bekleniyor", SCREEN_W / 2, SY(100));
        tft.unloadFont();
        tft.loadFont(SegoeUI14TR);
        tft.setTextColor(COL_MUTED, COL_SURFACE);
        tft.drawString("Yenilemek için Hava sayfasına dönün", SCREEN_W / 2, SY(130));
        tft.unloadFont();
    } else {
        // Upper 24-hour temperature curve + precipitation bars
        const int16_t gx = SX(10), gy = SY(29), gw = SX(300), gh = SY(88);
        tft.fillRoundRect(gx, gy, gw, gh, 9, COL_SURFACE);
        tft.drawRoundRect(gx, gy, gw, gh, 9, COL_BORDER);

        int8_t tMin = 99, tMax = -99;
        for (int h = 0; h < 24; ++h) {
            if (wx.hourlyTemp[dayIdx][h] < tMin) tMin = wx.hourlyTemp[dayIdx][h];
            if (wx.hourlyTemp[dayIdx][h] > tMax) tMax = wx.hourlyTemp[dayIdx][h];
        }
        const int span = max(2, static_cast<int>(tMax) - static_cast<int>(tMin));

        const int16_t px0 = gx + SX(30);
        const int16_t pw = gw - SX(42);
        const int16_t pyTop = gy + SY(16);
        const int16_t pyBot = gy + gh - SY(18);
        const int16_t ph = pyBot - pyTop;

        tft.loadFont(SegoeUI14TR);
        tft.setTextDatum(ML_DATUM);
        char bMax[12], bMin[12];
        snprintf(bMax, sizeof(bMax), "%d°", tMax);
        snprintf(bMin, sizeof(bMin), "%d°", tMin);
        tft.setTextColor(COL_ACCENT_2, COL_SURFACE);
        tft.drawString(bMax, gx + SX(6), pyTop + SY(2));
        tft.setTextColor(COL_CYAN, COL_SURFACE);
        tft.drawString(bMin, gx + SX(6), pyBot - SY(2));
        tft.setTextDatum(TR_DATUM);
        tft.setTextColor(COL_MUTED, COL_SURFACE);
        tft.drawString("24 Saatlik Grafik", gx + gw - SX(8), gy + SY(4));
        tft.unloadFont();

        // Current hour highlight on Today
        struct tm ti{};
        if (dayIdx == 0 && getLocalTime(&ti, 2)) {
            const int16_t hx = px0 + (pw * ti.tm_hour) / 23;
            tft.drawFastVLine(hx, pyTop - SY(2), ph + SY(4), COL_BORDER);
        }

        // POP bars + temperature line
        int16_t prevX = 0, prevY = 0;
        for (int h = 0; h < 24; ++h) {
            const int16_t x = px0 + (pw * h) / 23;
            const int16_t popH = (wx.hourlyPop[dayIdx][h] * SY(16)) / 100;
            if (popH > 0) {
                tft.fillRect(x - 1, pyBot - popH, SX(3), popH, COL_CYAN);
            }
            const int16_t y = pyBot - ((static_cast<int>(wx.hourlyTemp[dayIdx][h]) - static_cast<int>(tMin)) * ph) / span;
            const uint16_t ptCol = tempColor(static_cast<float>(wx.hourlyTemp[dayIdx][h]), light);
            if (h > 0) {
                tft.drawLine(prevX, prevY, x, y, ptCol);
                tft.drawLine(prevX, prevY + 1, x, y + 1, ptCol);
            }
            if ((h % 3) == 0) {
                tft.fillCircle(x, y, SR(2), ptCol);
            }
            prevX = x;
            prevY = y;
        }

        // Hour axis labels (00, 06, 12, 18, 23)
        tft.loadFont(SegoeUI14TR);
        tft.setTextDatum(BC_DATUM);
        tft.setTextColor(COL_MUTED, COL_SURFACE);
        const int axisH[5] = {0, 6, 12, 18, 23};
        for (int k = 0; k < 5; ++k) {
            char hLbl[6];
            snprintf(hLbl, sizeof(hLbl), "%02d", axisH[k]);
            tft.drawString(hLbl, px0 + (pw * axisH[k]) / 23, gy + gh - SY(2));
        }
        tft.unloadFont();

        // Lower 4x2 grid of 3-hour slot cards (00, 03, 06, 09, 12, 15, 18, 21)
        const int16_t cw = SX(70), ch = SY(39), cgapX = SX(6), cgapY = SY(4);
        const int16_t cStartX = SX(10), cStartY = SY(121);
        for (int s = 0; s < 8; ++s) {
            const int h = s * 3;
            const int col = s % 4;
            const int row = s / 4;
            const int16_t x = cStartX + col * (cw + cgapX);
            const int16_t y = cStartY + row * (ch + cgapY);

            tft.fillRoundRect(x, y, cw, ch, 7, COL_SURFACE);
            tft.drawRoundRect(x, y, cw, ch, 7, COL_BORDER);

            char hStr[8], tStr[8];
            snprintf(hStr, sizeof(hStr), "%02d:00", h);
            snprintf(tStr, sizeof(tStr), "%d°", wx.hourlyTemp[dayIdx][h]);

            tft.loadFont(SegoeUI14TR);
            tft.setTextDatum(TL_DATUM);
            tft.setTextColor(COL_MUTED, COL_SURFACE);
            tft.drawString(hStr, x + SX(5), y + SY(3));

            tft.setTextDatum(BL_DATUM);
            tft.setTextColor(tempColor(static_cast<float>(wx.hourlyTemp[dayIdx][h]), light), COL_SURFACE);
            tft.drawString(tStr, x + SX(6), y + ch - SY(3));

            if (wx.hourlyPop[dayIdx][h] >= 10) {
                char popStr[8];
                snprintf(popStr, sizeof(popStr), "%%%u", wx.hourlyPop[dayIdx][h]);
                tft.setTextDatum(BR_DATUM);
                tft.setTextColor(COL_CYAN, COL_SURFACE);
                tft.drawString(popStr, x + cw - SX(5), y + ch - SY(3));
            }
            tft.unloadFont();

            drawWeatherIcon(tft, x + cw - SX(16), y + SY(13), SR(7),
                            wx.hourlyWmo[dayIdx][h], (h >= 6 && h <= 19));
        }
    }

    // Bottom navigation buttons: [< Geri] [< Önceki] [Sonraki >]
    tft.fillRect(0, SY(207), SCREEN_W, SY(33), COL_BG);

    tft.fillRoundRect(RECT_WX24_BACK.x, RECT_WX24_BACK.y, RECT_WX24_BACK.w, RECT_WX24_BACK.h, 7, COL_ACCENT);
    tft.loadFont(SegoeUI14TR);
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(COL_ON_ACCENT, COL_ACCENT);
    tft.drawString("< Geri", RECT_WX24_BACK.x + RECT_WX24_BACK.w / 2, RECT_WX24_BACK.y + RECT_WX24_BACK.h / 2);

    const bool hasPrev = (dayIdx > 0);
    tft.fillRoundRect(RECT_WX24_PREV.x, RECT_WX24_PREV.y, RECT_WX24_PREV.w, RECT_WX24_PREV.h, 7, COL_SURFACE);
    tft.drawRoundRect(RECT_WX24_PREV.x, RECT_WX24_PREV.y, RECT_WX24_PREV.w, RECT_WX24_PREV.h, 7, hasPrev ? COL_BORDER : COL_BG);
    tft.setTextColor(hasPrev ? COL_TEXT : COL_MUTED, COL_SURFACE);
    tft.drawString("< Önceki", RECT_WX24_PREV.x + RECT_WX24_PREV.w / 2, RECT_WX24_PREV.y + RECT_WX24_PREV.h / 2);

    const bool hasNext = (dayIdx < 3);
    tft.fillRoundRect(RECT_WX24_NEXT.x, RECT_WX24_NEXT.y, RECT_WX24_NEXT.w, RECT_WX24_NEXT.h, 7, COL_SURFACE);
    tft.drawRoundRect(RECT_WX24_NEXT.x, RECT_WX24_NEXT.y, RECT_WX24_NEXT.w, RECT_WX24_NEXT.h, 7, hasNext ? COL_BORDER : COL_BG);
    tft.setTextColor(hasNext ? COL_TEXT : COL_MUTED, COL_SURFACE);
    tft.drawString("Sonraki >", RECT_WX24_NEXT.x + RECT_WX24_NEXT.w / 2, RECT_WX24_NEXT.y + RECT_WX24_NEXT.h / 2);
    tft.unloadFont();
}
