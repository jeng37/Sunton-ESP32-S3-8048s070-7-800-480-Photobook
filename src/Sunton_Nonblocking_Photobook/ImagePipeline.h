// ============================================================
// 🖼️ ImagePipeline – JPEG -> fertiges Display-Bild (offscreen)
// ------------------------------------------------------------
// Ablauf:
//   1. JPEG mit passender JPEGDEC-Verkleinerung (1/1, 1/2, 1/4, 1/8)
//      in einen Zwischenpuffer dekodieren (max. PIPE_MAX_DECODE_PX Pixel)
//   2. EXIF-Drehung (Orientation 1..8) beruecksichtigen
//   3. bilinear skalieren, Seitenverhaeltnis bleibt (mode):
//      PIPE_FIT_BLUR : ganzes Bild einpassen, die freien Seiten fuellt eine
//                      unscharfe, abgedunkelte Vergroesserung desselben
//                      Bildes -> nichts abgeschnitten, Display voll (Standard)
//      PIPE_FIT_CROP : Display fuellen, Ueberstand mittig abschneiden
//      PIPE_FIT_BLACK: ganzes Bild einpassen, schwarzer Rand
//      kleine Bilder werden immer vergroessert
//   4. direkt im nativen Bildspeicher-Layout (inkl. Display-Rotation)
//      in die Leinwand schreiben -> Anzeige spaeter per einem memcpy
//
// Keine Arduino-Abhaengigkeiten (nur JPEGDEC) -> auch am PC testbar.
// Hinweis: Es wird immer bei (0,0) dekodiert (JPEGDEC-Fehler bei x-Versatz
// und Bildbreiten, die kein Vielfaches von 16 sind).
// ============================================================
#pragma once
#include <stdint.h>
#include <string.h>
#include "JPEGDEC.h"

#ifndef PIPE_YIELD
#define PIPE_YIELD() do {} while (0)       // auf dem ESP32: vTaskDelay(1)
#endif
#ifndef PIPE_MILLIS
#define PIPE_MILLIS() 0UL
#endif

#define PIPE_MAX_DECODE_PX (1024UL * 1024UL) // Zwischenpuffer: 1 MPixel = 2 MB

enum PipeFit { PIPE_FIT_BLACK = 0, PIPE_FIT_CROP = 1, PIPE_FIT_BLUR = 2 };
#define PIPE_BG_DIV   10                       // Hintergrund: 1/10 Aufloesung (80x48)
#define PIPE_BG_MAXPX ((800 / PIPE_BG_DIV) * (480 / PIPE_BG_DIV))
#define PIPE_BG_DARK  140                      // Helligkeit Hintergrund (256 = 100 %)

enum PipeError {
  PIPE_OK = 0,
  PIPE_ERR_OPEN,        // keine gueltige / nicht unterstuetzte JPEG-Datei
  PIPE_ERR_TOO_BIG,     // Aufloesung selbst bei 1/8 zu gross
  PIPE_ERR_DECODE,      // Dekodierfehler
  PIPE_ERR_ABORTED      // abgebrochen (z.B. Weiter/Zurueck gedrueckt)
};

struct PipeResult {
  int err = PIPE_OK;
  int jpegErr = 0;      // JPEGDEC getLastError()
  int w = 0, h = 0;     // Originalgroesse
  int orient = 1;       // EXIF-Orientation
  int scale = 1;        // JPEGDEC-Verkleinerung 1/2/4/8
  int iw = 0, ih = 0;   // dekodierte Groesse
  int tw = 0, th = 0;   // Groesse auf dem Display
  int ox = 0, oy = 0;   // Position auf dem Display (logisch)
  int subsample = 0;
  bool progressive = false;
  unsigned long msDecode = 0, msCompose = 0;
};

namespace imgpipe {

static uint16_t *g_dec = nullptr;
static int g_decW = 0, g_decH = 0;
static volatile bool *g_abort = nullptr;
static unsigned long g_lastYield = 0;

static int decodeCallback(JPEGDRAW *d) {
  if (g_abort && *g_abort) return 0;          // Abbruch -> JPEGDEC stoppt
  const int wUsed = d->iWidthUsed > 0 ? d->iWidthUsed : d->iWidth;
  if (d->x < g_decW) {
    int n = wUsed;
    if (d->x + n > g_decW) n = g_decW - d->x;
    for (int r = 0; r < d->iHeight; r++) {
      const int y = d->y + r;
      if (y < 0 || y >= g_decH) break;
      memcpy(g_dec + (size_t)y * g_decW + d->x, d->pPixels + (size_t)r * d->iWidth, (size_t)n * 2);
    }
  }
  if (PIPE_MILLIS() - g_lastYield > 50) {     // Watchdog/andere Tasks bedienen
    g_lastYield = PIPE_MILLIS();
    PIPE_YIELD();
  }
  return 1;
}

// Groesse auf dem Display: einpassen, immer maximal gross (verkleinern UND vergroessern)
static void fitTarget(int ow, int oh, int dw, int dh, int &tw, int &th) {
  if ((int64_t)ow * dh >= (int64_t)oh * dw) {  // breiter als Display
    tw = dw;
    th = (int)(((int64_t)oh * dw + ow / 2) / ow);
  } else {
    th = dh;
    tw = (int)(((int64_t)ow * dh + oh / 2) / oh);
  }
  if (tw < 1) tw = 1;
  if (th < 1) th = 1;
}

static inline int ceilDiv(int a, int b) { return (a + b - 1) / b; }

// EXIF-Orientation: Koordinate im gedrehten Bild (U,V) -> Quellkoordinate (16.16)
static inline void orientMap(int orient, int32_t U, int32_t V, int32_t IW1, int32_t IH1, int32_t &sx, int32_t &sy) {
  switch (orient) {
    case 2:  sx = IW1 - U; sy = V;       break;
    case 3:  sx = IW1 - U; sy = IH1 - V; break;
    case 4:  sx = U;       sy = IH1 - V; break;
    case 5:  sx = V;       sy = U;       break;
    case 6:  sx = V;       sy = IH1 - U; break;
    case 7:  sx = IW1 - V; sy = IH1 - U; break;
    case 8:  sx = IW1 - V; sy = U;       break;
    default: sx = U;       sy = V;       break;
  }
}

// Kastenfilter (Radius r) auf einem 8-Bit-Kanal, waagrecht + senkrecht, in place
static void boxBlur(uint8_t *c, int w, int h, int r) {
  static uint8_t line[1024 / PIPE_BG_DIV + 8];
  for (int y = 0; y < h; y++) {
    uint8_t *row = c + y * w;
    memcpy(line, row, w);
    for (int x = 0; x < w; x++) {
      int sum = 0, n = 0;
      for (int k = -r; k <= r; k++) { int xx = x + k; if (xx < 0) xx = 0; if (xx >= w) xx = w - 1; sum += line[xx]; n++; }
      row[x] = (uint8_t)(sum / n);
    }
  }
  for (int x = 0; x < w; x++) {
    for (int y = 0; y < h; y++) line[y] = c[y * w + x];
    for (int y = 0; y < h; y++) {
      int sum = 0, n = 0;
      for (int k = -r; k <= r; k++) { int yy = y + k; if (yy < 0) yy = 0; if (yy >= h) yy = h - 1; sum += line[yy]; n++; }
      c[y * w + x] = (uint8_t)(sum / n);
    }
  }
}

static inline uint16_t sampleBilinear(const uint16_t *b, int iw, int ih, int32_t sx, int32_t sy) {
  if (sx < 0) sx = 0;
  if (sy < 0) sy = 0;
  int x0 = sx >> 16, y0 = sy >> 16;
  int fx = (sx >> 8) & 0xFF, fy = (sy >> 8) & 0xFF;
  if (x0 >= iw - 1) { x0 = iw - 1; fx = 0; }
  if (y0 >= ih - 1) { y0 = ih - 1; fy = 0; }
  const uint16_t *r0 = b + (size_t)y0 * iw + x0;
  const uint16_t p00 = r0[0];
  if (fx == 0 && fy == 0) return p00;          // exakt auf einem Pixel
  const uint16_t p01 = fx ? r0[1] : p00;
  const uint16_t *r1 = fy ? r0 + iw : r0;
  const uint16_t p10 = r1[0];
  const uint16_t p11 = fx ? r1[1] : p10;
  const int w00 = (256 - fx) * (256 - fy), w01 = fx * (256 - fy), w10 = (256 - fx) * fy, w11 = fx * fy;
  const int r = ((p00 >> 11) * w00 + (p01 >> 11) * w01 + (p10 >> 11) * w10 + (p11 >> 11) * w11 + 32768) >> 16;
  const int g = (((p00 >> 5) & 63) * w00 + ((p01 >> 5) & 63) * w01 + ((p10 >> 5) & 63) * w10 + ((p11 >> 5) & 63) * w11 + 32768) >> 16;
  const int bl = ((p00 & 31) * w00 + (p01 & 31) * w01 + (p10 & 31) * w10 + (p11 & 31) * w11 + 32768) >> 16;
  return (uint16_t)((r << 11) | (g << 5) | bl);
}

// ------------------------------------------------------------
// Komplettes Bild berechnen.
//   file/size     : JPEG-Datei im Speicher
//   decBuf/decPx  : Zwischenpuffer (mind. PIPE_MAX_DECODE_PX Pixel)
//   canvas        : Ziel im nativen Layout nativeW x nativeH (z.B. 800x480)
//   rotation      : Display-Rotation wie Arduino_GFX (0..3)
//   abortFlag     : wird waehrend der Arbeit geprueft (darf nullptr sein)
// ------------------------------------------------------------
static bool render(JPEGDEC &jpeg, uint8_t *file, int size, uint16_t *decBuf, size_t decPx,
                   uint16_t *canvas, int nativeW, int nativeH, int rotation,
                   volatile bool *abortFlag, PipeResult &res, int mode = PIPE_FIT_BLUR, int blurLevel = 2) {
  const bool fill = mode == PIPE_FIT_CROP;
  res = PipeResult();
  if (!jpeg.openRAM(file, size, decodeCallback)) {
    res.err = PIPE_ERR_OPEN;
    res.jpegErr = jpeg.getLastError();
    return false;
  }
  res.w = jpeg.getWidth();
  res.h = jpeg.getHeight();
  res.subsample = jpeg.getSubSample();
  res.progressive = jpeg.getJPEGType() == JPEG_MODE_PROGRESSIVE;
  int orient = jpeg.getOrientation();
  if (orient < 1 || orient > 8) orient = 1;
  res.orient = orient;

  // logische Displaygroesse
  const bool rotDisp = (rotation & 1) != 0;
  const int dw = rotDisp ? nativeH : nativeW;
  const int dh = rotDisp ? nativeW : nativeH;

  // EXIF 5..8 tauschen Breite/Hoehe
  const bool swap = orient >= 5;
  const int ow = swap ? res.h : res.w;
  const int oh = swap ? res.w : res.h;
  if (fill) { res.tw = dw; res.th = dh; }       // Display fuellen
  else fitTarget(ow, oh, dw, dh, res.tw, res.th);
  // Benoetigte Aufloesung im Bild-Koordinatensystem (vor EXIF-Drehung):
  // so gross, dass der sichtbare Ausschnitt mindestens Zielgroesse hat
  const int utw0 = swap ? res.th : res.tw;
  const int uth0 = swap ? res.tw : res.th;
  int utw = utw0, uth = uth0;
  if (fill) {
    const double kx = (double)utw0 / res.w, ky = (double)uth0 / res.h;
    const double k = kx > ky ? kx : ky;         // Vergroesserung fuer "fuellen"
    utw = (int)(res.w * k + 0.999);
    uth = (int)(res.h * k + 0.999);
  }

  // JPEG-Verkleinerung: so wenig Speicher wie noetig, so viel Aufloesung wie sinnvoll
  int s = 1;
  while (s < 8 && (size_t)ceilDiv(res.w, s) * ceilDiv(res.h, s) > decPx) s <<= 1;
  if ((size_t)ceilDiv(res.w, s) * ceilDiv(res.h, s) > decPx) {
    jpeg.close();
    res.err = PIPE_ERR_TOO_BIG;
    return false;
  }
  while (s < 8 && ceilDiv(res.w, s * 2) >= utw && ceilDiv(res.h, s * 2) >= uth) s <<= 1;
  res.scale = s;
  res.iw = ceilDiv(res.w, s);
  res.ih = ceilDiv(res.h, s);
  const int opt = s == 2 ? JPEG_SCALE_HALF : s == 4 ? JPEG_SCALE_QUARTER : s == 8 ? JPEG_SCALE_EIGHTH : 0;

  // ---- 1. Dekodieren ----
  g_dec = decBuf;
  g_decW = res.iw;
  g_decH = res.ih;
  g_abort = abortFlag;
  g_lastYield = PIPE_MILLIS();
  memset(decBuf, 0, (size_t)res.iw * res.ih * 2);
  unsigned long t0 = PIPE_MILLIS();
  int ok = jpeg.decode(0, 0, opt);              // immer (0,0)!
  res.jpegErr = jpeg.getLastError();
  jpeg.close();
  res.msDecode = PIPE_MILLIS() - t0;
  if (abortFlag && *abortFlag) { res.err = PIPE_ERR_ABORTED; return false; }
  if (!ok) { res.err = PIPE_ERR_DECODE; return false; }

  // ---- 2./3. Drehen + Skalieren in die Leinwand ----
  t0 = PIPE_MILLIS();
  const int OW = swap ? res.ih : res.iw;       // dekodiert, gedreht
  const int OH = swap ? res.iw : res.ih;
  // sichtbarer Ausschnitt (cx0, cy0, CW x CH) im gedrehten Bild: beim Fuellen
  // mittig so zuschneiden, dass er das Seitenverhaeltnis des Displays hat
  int CW = OW, CH = OH, cx0 = 0, cy0 = 0;
  if (fill) {
    if ((int64_t)OW * res.th > (int64_t)OH * res.tw) CW = (int)(((int64_t)OH * res.tw + res.th / 2) / res.th);
    else                                             CH = (int)(((int64_t)OW * res.th + res.tw / 2) / res.tw);
    if (CW < 1) CW = 1;
    if (CH < 1) CH = 1;
    cx0 = (OW - CW) / 2;
    cy0 = (OH - CH) / 2;
  }
  static int32_t uTab[1024], vTab[1024];       // 16.16-Festkomma je Zielspalte/-zeile
  for (int u = 0; u < res.tw; u++)
    uTab[u] = (int32_t)((int64_t)cx0 * 65536 + ((int64_t)(2 * u + 1) * CW * 65536) / (2 * res.tw) - 32768);
  for (int v = 0; v < res.th; v++)
    vTab[v] = (int32_t)((int64_t)cy0 * 65536 + ((int64_t)(2 * v + 1) * CH * 65536) / (2 * res.th) - 32768);
  const int32_t IW1 = (int32_t)(res.iw - 1) << 16;
  const int32_t IH1 = (int32_t)(res.ih - 1) << 16;
  res.ox = (dw - res.tw) / 2;
  res.oy = (dh - res.th) / 2;

  // ---- Hintergrund fuer PIPE_FIT_BLUR: Bild bildschirmfuellend, stark
  //      verkleinert (1/10), weichgezeichnet, abgedunkelt ----
  static uint16_t bg[PIPE_BG_MAXPX];
  static uint8_t bgR[PIPE_BG_MAXPX], bgG[PIPE_BG_MAXPX], bgB[PIPE_BG_MAXPX];
  const int BW = dw / PIPE_BG_DIV, BH = dh / PIPE_BG_DIV;
  const bool useBg = mode == PIPE_FIT_BLUR && (res.tw < dw || res.th < dh);
  int32_t bgSX = 0, bgSY = 0;
  if (useBg) {
    // Ausschnitt mit Display-Seitenverhaeltnis (wie "zuschneiden")
    int bw = OW, bh = OH;
    if ((int64_t)OW * dh > (int64_t)OH * dw) bw = (int)(((int64_t)OH * dw) / dh);
    else                                     bh = (int)(((int64_t)OW * dh) / dw);
    if (bw < 1) bw = 1;
    if (bh < 1) bh = 1;
    const int bx0 = (OW - bw) / 2, by0 = (OH - bh) / 2;
    for (int j = 0; j < BH; j++) {
      for (int i = 0; i < BW; i++) {
        int r = 0, g = 0, b = 0;
        for (int sj = 0; sj < 4; sj++) {        // 4x4 Stichproben je Hintergrund-Pixel
          for (int si = 0; si < 4; si++) {
            const int32_t U = (int32_t)(((int64_t)bx0 << 16) + ((int64_t)(i * 8 + si * 2 + 1) * bw * 65536) / (BW * 8));
            const int32_t V = (int32_t)(((int64_t)by0 << 16) + ((int64_t)(j * 8 + sj * 2 + 1) * bh * 65536) / (BH * 8));
            int32_t sx, sy;
            orientMap(orient, U, V, IW1, IH1, sx, sy);
            int x = sx >> 16, y = sy >> 16;
            if (x < 0) x = 0;
            if (y < 0) y = 0;
            if (x >= res.iw) x = res.iw - 1;
            if (y >= res.ih) y = res.ih - 1;
            const uint16_t p = decBuf[(size_t)y * res.iw + x];
            r += (p >> 11) << 3; g += ((p >> 5) & 63) << 2; b += (p & 31) << 3;
          }
        }
        const int k = j * BW + i;
        bgR[k] = r >> 4; bgG[k] = g >> 4; bgB[k] = b >> 4;
      }
    }
    // Staerke der Unschaerfe: 1 = leicht, 2 = mittel, 3 = stark (Kastenfilter ~ Gauss)
    const int br = blurLevel <= 1 ? 1 : (blurLevel >= 3 ? 8 : 3);
    const int bp = blurLevel <= 1 ? 1 : 3;
    for (int pass = 0; pass < bp; pass++) {
      boxBlur(bgR, BW, BH, br);
      boxBlur(bgG, BW, BH, br);
      boxBlur(bgB, BW, BH, br);
    }
    for (int k = 0; k < BW * BH; k++) {
      const int r = bgR[k] * PIPE_BG_DARK >> 8, g = bgG[k] * PIPE_BG_DARK >> 8, b = bgB[k] * PIPE_BG_DARK >> 8;
      bg[k] = (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
    }
    bgSX = (int32_t)(((int64_t)BW << 16) / dw);  // Displaypixel -> Hintergrundpixel (16.16)
    bgSY = (int32_t)(((int64_t)BH << 16) / dh);
    PIPE_YIELD();
  }

  uint16_t *out = canvas;
  for (int py = 0; py < nativeH; py++) {
    for (int px = 0; px < nativeW; px++) {
      // nativer Bildspeicher -> logische Displaykoordinate (wie Arduino_GFX)
      int lx, ly;
      switch (rotation & 3) {
        case 1:  lx = py;               ly = nativeW - 1 - px; break;
        case 2:  lx = nativeW - 1 - px; ly = nativeH - 1 - py; break;
        case 3:  lx = nativeH - 1 - py; ly = px;               break;
        default: lx = px;               ly = py;               break;
      }
      const int u = lx - res.ox, v = ly - res.oy;
      if ((unsigned)u >= (unsigned)res.tw || (unsigned)v >= (unsigned)res.th) {
        *out++ = useBg ? sampleBilinear(bg, BW, BH, lx * bgSX + bgSX / 2 - 32768, ly * bgSY + bgSY / 2 - 32768) : 0;
        continue;
      }
      const int32_t U = uTab[u], V = vTab[v];
      int32_t sx, sy;
      orientMap(orient, U, V, IW1, IH1, sx, sy);  // EXIF-Orientation -> Quellkoordinate
      *out++ = sampleBilinear(decBuf, res.iw, res.ih, sx, sy);
    }
    if ((py & 15) == 15) {
      if (abortFlag && *abortFlag) { res.err = PIPE_ERR_ABORTED; return false; }
      PIPE_YIELD();
    }
  }
  res.msCompose = PIPE_MILLIS() - t0;
  return true;
}

// Fehlertexte stehen in der Sprachdatei (Lang.h), siehe pipeErrText() im Sketch

} // namespace imgpipe
