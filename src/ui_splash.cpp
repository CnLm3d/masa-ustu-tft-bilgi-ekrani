#include "ui_splash.h"
#include "cnlm3d_splash_data.h"
#include "config.h"
#include "fonts/SegoeUI14TR.h"
#include "fonts/SegoeUIBold18TR.h"
#include <Arduino.h>
#include <math.h>
#include <stdlib.h>

namespace {

constexpr uint32_t SPLASH_DURATION_MS = 3150UL;
constexpr float CAM_DIST = 2850.0f;

struct StarPt {
    int16_t x, y, z;
};

struct RenderTri {
    int16_t x0, y0;
    int16_t x1, y1;
    int16_t x2, y2;
    int16_t minY, maxY;
    float depth;
    uint16_t col;
};

uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
    return static_cast<uint16_t>(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

uint16_t lerp565(uint16_t c1, uint16_t c2, uint8_t t255) {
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

void initStars(StarPt* stars, int count) {
    uint32_t seed = 0x51A5C3D1UL;
    for (int i = 0; i < count; ++i) {
        seed = seed * 1664525UL + 1013904223UL;
        const int16_t sx = static_cast<int16_t>(static_cast<int32_t>(seed >> 16) % 3200 - 1600);
        seed = seed * 1664525UL + 1013904223UL;
        const int16_t sy = static_cast<int16_t>(static_cast<int32_t>(seed >> 16) % 2400 - 1200);
        seed = seed * 1664525UL + 1013904223UL;
        const int16_t sz = static_cast<int16_t>(180 + (seed >> 16) % 1800);
        stars[i] = {sx, sy, sz};
    }
}

uint16_t shadeTriangle(uint8_t mat, float nx, float ny, float nz, float specBoost) {
    // Key light from front-top-left, rim light from right-back
    const float kDot = max(0.0f, nx * (-0.42f) + ny * (-0.82f) + nz * 0.38f);
    const float rDot = max(0.0f, nx * 0.72f + ny * 0.30f + nz * 0.62f);

    if (mat == 0) {
        // Vivid CnLm3D Cyan (#005894 shadow -> #00AEFF mid -> #6CE0FF highlight)
        const float r = 4.0f   + kDot * 28.0f  + rDot * 36.0f + specBoost * 150.0f;
        const float g = 98.0f  + kDot * 102.0f + rDot * 44.0f + specBoost * 120.0f;
        const float b = 158.0f + kDot * 92.0f  + rDot * 40.0f + specBoost * 95.0f;
        return rgb565(
            static_cast<uint8_t>(min(255.0f, r)),
            static_cast<uint8_t>(min(255.0f, g)),
            static_cast<uint8_t>(min(255.0f, b)));
    }
    // Metallic graphite-slate (#222B38 shadow -> #55667A mid -> #8FA4BE rim/specular)
    const float r = 34.0f + kDot * 54.0f + rDot * 32.0f + specBoost * 135.0f;
    const float g = 42.0f + kDot * 64.0f + rDot * 46.0f + specBoost * 145.0f;
    const float b = 54.0f + kDot * 74.0f + rDot * 66.0f + specBoost * 155.0f;
    return rgb565(
        static_cast<uint8_t>(min(255.0f, r)),
        static_cast<uint8_t>(min(255.0f, g)),
        static_cast<uint8_t>(min(255.0f, b)));
}

int cmpTriDepth(const void* a, const void* b) {
    const RenderTri* ta = static_cast<const RenderTri*>(a);
    const RenderTri* tb = static_cast<const RenderTri*>(b);
    if (ta->depth > tb->depth) return -1; // Painter's order: far to near
    if (ta->depth < tb->depth) return 1;
    return 0;
}

void drawSpaceBackgroundBand(TFT_eSprite& band, int16_t by, int16_t bh,
                             const StarPt* stars, int starCount, float normT, float warpZ) {
    const uint16_t bgTop = rgb565(3, 6, 15);
    const uint16_t bgMid = rgb565(10, 24, 48);
    const int16_t cyLogo = SY(90);

    for (int16_t ly = 0; ly < bh; ++ly) {
        const int16_t gy = by + ly;
        const int16_t dist = abs(gy - cyLogo);
        const float glow = max(0.0f, 1.0f - static_cast<float>(dist) / static_cast<float>(SY(105)));
        const uint8_t t = static_cast<uint8_t>(min(255, static_cast<int>(glow * glow * 215.0f)));
        band.drawFastHLine(0, ly, SCREEN_W, lerp565(bgTop, bgMid, t));
    }

    // Subtle deep space ring aura only during active flight
    const int16_t cxLogo = SCREEN_W / 2;
    if (normT < 0.72f) {
        const float auraR = static_cast<float>(SR(68)) * (0.4f + normT * 0.7f);
        if (cyLogo + static_cast<int16_t>(auraR) >= by && cyLogo - static_cast<int16_t>(auraR) < by + bh) {
            band.drawCircle(cxLogo, cyLogo - by, static_cast<int16_t>(auraR), rgb565(8, 30, 58));
        }
    }

    // 3D Parallax Warp Stars
    const float streakScale = (normT < 0.65f) ? (1.0f - normT / 0.65f) : 0.0f;
    for (int i = 0; i < starCount; ++i) {
        float z = fmodf(static_cast<float>(stars[i].z) - warpZ + 18000.0f, 1800.0f) + 120.0f;
        const int16_t sx = cxLogo + static_cast<int16_t>((static_cast<float>(stars[i].x) * 260.0f) / z);
        const int16_t sy = cyLogo + static_cast<int16_t>((static_cast<float>(stars[i].y) * 220.0f) / z);
        if (sx < 0 || sx >= SCREEN_W) continue;

        const float prevZ = z + 95.0f * streakScale;
        const int16_t px = cxLogo + static_cast<int16_t>((static_cast<float>(stars[i].x) * 260.0f) / prevZ);
        const int16_t py = cyLogo + static_cast<int16_t>((static_cast<float>(stars[i].y) * 220.0f) / prevZ);
        if ((sy < by - 8 && py < by - 8) || (sy >= by + bh + 8 && py >= by + bh + 8)) continue;

        const uint8_t bright = static_cast<uint8_t>(constrain(255 - static_cast<int>(z * 200.0f / 1920.0f), 55, 255));
        const uint16_t scol = (i % 5 == 0)
            ? rgb565(bright / 2, bright * 4 / 5, bright)
            : rgb565(bright, bright, min(255, bright + 12));

        if (streakScale > 0.08f && (abs(sx - px) + abs(sy - py)) >= 2) {
            band.drawLine(px, py - by, sx, sy - by, scol);
        } else if (sy >= by && sy < by + bh) {
            band.drawPixel(sx, sy - by, scol);
            if (bright > 200) {
                band.drawPixel(sx + 1, sy - by, scol);
            }
        }
    }
}

void renderFrame(TFT_eSPI& tft, TFT_eSprite& band, int16_t bandH,
                 const StarPt* stars, int starCount,
                 RenderTri* triBuf, float* vxBuf, float* vyBuf, float* vzBuf,
                 float normT) {
    const float tMs1000 = normT * 1000.0f;
    const float warpZ = normT * normT * 1600.0f + normT * 420.0f;
    const float camYaw = sinf(normT * 4.5f) * (1.0f - normT) * 0.16f;
    const float cCam = cosf(camYaw);
    const float sCam = sinf(camYaw);

    const int16_t cxScreen = SCREEN_W / 2;
    const int16_t cyScreen = SY(88);
    const float fovScale = static_cast<float>(SX(236));

    // Specular sweep wave across X [-1.0 .. +1.0] after full lock-in (t = 0.72 .. 0.96)
    const bool sweepActive = (normT >= 0.72f && normT <= 0.96f);
    const float sweepX = -1100.0f + ((normT - 0.72f) / 0.24f) * 2200.0f;

    int triCount = 0;

    for (uint8_t p = 0; p < SPLASH_PART_COUNT; ++p) {
        SplashPart part;
        memcpy_P(&part, &SPLASH_PARTS[p], sizeof(SplashPart));

        float u = (tMs1000 - static_cast<float>(part.t0)) /
                  max(1.0f, static_cast<float>(part.t1 - part.t0));
        u = constrain(u, 0.0f, 1.0f);
        const float inv = 1.0f - u;
        const float ease = 1.0f - inv * inv * inv; // Ease-out cubic
        const float rem = 1.0f - ease;

        const float px = static_cast<float>(part.cx) + static_cast<float>(part.sx) * rem;
        const float py = static_cast<float>(part.cy) + static_cast<float>(part.sy) * rem;
        const float pz = static_cast<float>(part.cz) + static_cast<float>(part.sz) * rem;

        const float ax = (static_cast<float>(part.rx) * 0.01f) * rem;
        const float ay = (static_cast<float>(part.ry) * 0.01f) * rem;
        const float az = (static_cast<float>(part.rz) * 0.01f) * rem;

        const float cxr = cosf(ax), sxr = sinf(ax);
        const float cyr = cosf(ay), syr = sinf(ay);
        const float czr = cosf(az), szr = sinf(az);

        for (uint16_t ti = 0; ti < part.triCount; ++ti) {
            SplashTri st;
            memcpy_P(&st, &SPLASH_TRIS[part.triStart + ti], sizeof(SplashTri));
            const uint16_t idxs[3] = {st.a, st.b, st.c};

            float wx[3], wy[3], wz[3];
            for (int k = 0; k < 3; ++k) {
                SplashVert sv;
                memcpy_P(&sv, &SPLASH_VERTS[idxs[k]], sizeof(SplashVert));
                float x = static_cast<float>(sv.x);
                float y = static_cast<float>(sv.y);
                float z = static_cast<float>(sv.z);

                // Rotate X
                float y1 = y * cxr - z * sxr;
                float z1 = y * sxr + z * cxr;
                // Rotate Y
                float x2 = x * cyr + z1 * syr;
                float z2 = -x * syr + z1 * cyr;
                // Rotate Z
                float x3 = x2 * czr - y1 * szr;
                float y3 = x2 * szr + y1 * czr;

                // World position + subtle global camera yaw around Y-Z
                float gx = x3 + px;
                float gy = y3 + py;
                float gz = z2 + pz;

                wx[k] = gx * cCam - gy * sCam;
                wy[k] = gx * sCam + gy * cCam;
                wz[k] = gz;
            }

            // Geometric normal
            const float ux = wx[1] - wx[0], uy = wy[1] - wy[0], uz = wz[1] - wz[0];
            const float vx = wx[2] - wx[0], vy = wy[2] - wy[0], vz = wz[2] - wz[0];
            float nx = uy * vz - uz * vy;
            float ny = uz * vx - ux * vz;
            float nz = ux * vy - uy * vx;

            // Back-face cull toward camera at (0, -CAM_DIST, 0)
            const float mx = (wx[0] + wx[1] + wx[2]) * 0.3333f;
            const float my = (wy[0] + wy[1] + wy[2]) * 0.3333f;
            const float mz = (wz[0] + wz[1] + wz[2]) * 0.3333f;
            const float camDot = nx * (-mx) + ny * (-CAM_DIST - my) + nz * (-mz);
            if (camDot <= 0.0f) continue;

            const float z0 = CAM_DIST + wy[0];
            const float z1 = CAM_DIST + wy[1];
            const float z2 = CAM_DIST + wy[2];
            if (z0 < 220.0f || z1 < 220.0f || z2 < 220.0f) continue;

            const int16_t sx0 = cxScreen + static_cast<int16_t>((wx[0] * fovScale) / z0);
            const int16_t sy0 = cyScreen - static_cast<int16_t>((wz[0] * fovScale) / z0);
            const int16_t sx1 = cxScreen + static_cast<int16_t>((wx[1] * fovScale) / z1);
            const int16_t sy1 = cyScreen - static_cast<int16_t>((wz[1] * fovScale) / z1);
            const int16_t sx2 = cxScreen + static_cast<int16_t>((wx[2] * fovScale) / z2);
            const int16_t sy2 = cyScreen - static_cast<int16_t>((wz[2] * fovScale) / z2);

            const int16_t minY = min(sy0, min(sy1, sy2));
            const int16_t maxY = max(sy0, max(sy1, sy2));
            if (maxY < 0 || minY >= SCREEN_H) continue;
            const int16_t minX = min(sx0, min(sx1, sx2));
            const int16_t maxX = max(sx0, max(sx1, sx2));
            if (maxX < 0 || minX >= SCREEN_W) continue;

            const float nLen = sqrtf(nx * nx + ny * ny + nz * nz);
            if (nLen < 1e-4f) continue;
            nx /= nLen; ny /= nLen; nz /= nLen;

            float spec = 0.0f;
            if (sweepActive && u >= 0.99f) {
                const float d = fabsf(mx - sweepX);
                if (d < 260.0f) spec = 1.0f - d / 260.0f;
            }

            RenderTri& rt = triBuf[triCount++];
            rt.x0 = sx0; rt.y0 = sy0;
            rt.x1 = sx1; rt.y1 = sy1;
            rt.x2 = sx2; rt.y2 = sy2;
            rt.minY = minY;
            rt.maxY = maxY;
            rt.depth = (z0 + z1 + z2) * 0.3333f;
            rt.col = shadeTriangle(st.mat, nx, ny, nz, spec);
        }
    }

    (void)vxBuf; (void)vyBuf; (void)vzBuf;
    qsort(triBuf, static_cast<size_t>(triCount), sizeof(RenderTri), cmpTriDepth);

    // Shockwave ring upon lock-in (t = 0.70 .. 0.88)
    const bool hasShock = (normT >= 0.70f && normT <= 0.88f);
    const float shockU = hasShock ? ((normT - 0.70f) / 0.18f) : 0.0f;
    const int16_t shockR = static_cast<int16_t>(SR(18) + shockU * static_cast<float>(SR(96)));
    const uint16_t shockCol = lerp565(rgb565(0, 218, 255), rgb565(8, 24, 52), static_cast<uint8_t>(shockU * 235.0f));

    // Version & glowing divider reveal (t = 0.74 .. 0.95)
    const float verU = (normT >= 0.74f) ? min(1.0f, (normT - 0.74f) / 0.21f) : 0.0f;
    const uint8_t verAlpha = static_cast<uint8_t>(verU * 255.0f);
    const int16_t divY = SY(182);
    const int16_t divHalfW = static_cast<int16_t>(verU * static_cast<float>(SX(84)));
    const int16_t verY = SY(198);

    for (int16_t by = 0; by < SCREEN_H; by += bandH) {
        const int16_t bh = min<int16_t>(bandH, SCREEN_H - by);
        drawSpaceBackgroundBand(band, by, bh, stars, starCount, normT, warpZ);

        if (hasShock && cyScreen + shockR >= by && cyScreen - shockR < by + bh) {
            band.drawCircle(cxScreen, cyScreen - by, shockR, shockCol);
            if (shockR > 4) band.drawCircle(cxScreen, cyScreen - by, shockR - 2, shockCol);
        }

        const int16_t bandEnd = by + bh;
        for (int i = 0; i < triCount; ++i) {
            const RenderTri& rt = triBuf[i];
            if (rt.maxY < by || rt.minY >= bandEnd) continue;
            band.fillTriangle(rt.x0, rt.y0 - by, rt.x1, rt.y1 - by, rt.x2, rt.y2 - by, rt.col);
        }

        if (divHalfW > 2 && divY >= by && divY < bandEnd) {
            band.drawFastHLine(cxScreen - divHalfW, divY - by, divHalfW * 2, rgb565(0, 174, 255));
            if (divY + 1 < bandEnd) {
                band.drawFastHLine(cxScreen - divHalfW / 2, divY + 1 - by, divHalfW, rgb565(120, 236, 255));
            }
        }

        if (verAlpha > 12 && by + bh >= SY(182)) {
            char vLine[40];
            snprintf(vLine, sizeof(vLine), "ESP32 DeskHub %s", DESKHUB_VERSION);
            const uint16_t textBg = rgb565(4, 10, 22);
            const uint16_t txtCol = lerp565(textBg, rgb565(120, 224, 255), verAlpha);
            band.loadFont(SegoeUIBold18TR);
            band.setTextDatum(MC_DATUM);
            band.setTextColor(txtCol, textBg);
            band.drawString(vLine, cxScreen, verY - by);
            band.unloadFont();
        }

        band.pushSprite(0, by);
    }
}

} // namespace

void uiBootSplashRun(TFT_eSPI& tft) {
    constexpr int STAR_COUNT = 64;
    const int16_t bandH = (SCREEN_H >= 300) ? 40 : 40;

    TFT_eSprite band(&tft);
    band.setColorDepth(16);
    if (!band.createSprite(SCREEN_W, bandH)) {
        uiBootSplashStatus(tft, "Başlatılıyor...");
        return;
    }

    RenderTri* triBuf = static_cast<RenderTri*>(malloc(sizeof(RenderTri) * SPLASH_TRI_COUNT));
    StarPt* stars = static_cast<StarPt*>(malloc(sizeof(StarPt) * STAR_COUNT));
    if (!triBuf || !stars) {
        free(triBuf);
        free(stars);
        band.deleteSprite();
        uiBootSplashStatus(tft, "Başlatılıyor...");
        return;
    }

    initStars(stars, STAR_COUNT);

    const uint32_t startMs = millis();
    while (true) {
        const uint32_t elapsed = millis() - startMs;
        const float normT = min(1.0f, static_cast<float>(elapsed) / static_cast<float>(SPLASH_DURATION_MS));
        renderFrame(tft, band, bandH, stars, STAR_COUNT, triBuf, nullptr, nullptr, nullptr, normT);
        yield();
        if (elapsed >= SPLASH_DURATION_MS) break;
    }

    free(stars);
    free(triBuf);
    band.deleteSprite();
}

void uiBootSplashStatus(TFT_eSPI& tft, const char* subText) {
    const int16_t fy = SY(212);
    const int16_t fh = SCREEN_H - fy;
    tft.fillRect(0, fy, SCREEN_W, fh, rgb565(3, 6, 15));

    tft.fillRoundRect(SX(18), fy + SY(2), SCREEN_W - SX(36), SY(22), 6, rgb565(9, 22, 44));
    tft.drawRoundRect(SX(18), fy + SY(2), SCREEN_W - SX(36), SY(22), 6, rgb565(0, 118, 184));

    tft.loadFont(SegoeUI14TR);
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(rgb565(205, 232, 255), rgb565(9, 22, 44));
    tft.drawString(subText ? subText : "", SCREEN_W / 2, fy + SY(13));
    tft.unloadFont();
}
