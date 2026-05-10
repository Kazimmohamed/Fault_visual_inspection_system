// ============================================================
//  algorithm.cpp
//  Core image processing implementation.
//
//  REFINING GUIDE:
//  - To improve ROI alignment   → edit extractROI()
//  - To improve noise handling  → edit smoothROI()
//  - To upgrade comparison      → edit compareROI()
//    e.g. replace pixel diff with SSIM:
//      float ssim = compute_ssim(ref, test, ROI_SIZE);
//      return (ssim < 0.85f) ? 9999 : 0;
// ============================================================
#include "algorithm.h"
#include "camera_module.h"
#include "state.h"
#include "upload_module.h"
#include "config.h"

#include <Arduino.h>
#include "img_converters.h"

#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <esp_camera.h>

// ============================================================
//  Tuning constants for processing stability
// ============================================================
static constexpr int ROI_PIXELS = ROI_SIZE * ROI_SIZE;
static constexpr uint8_t FLUSH_FRAMES_BEFORE_CAPTURE = 2;
static constexpr uint16_t FLUSH_DELAY_MS = 30;
static constexpr uint16_t BETWEEN_REF_FRAMES_DELAY_MS = 50;

static constexpr int NORMALIZE_MIN_STDDEV = 8;   // skip normalization if image is almost flat
static constexpr int NORMALIZE_TARGET_MEAN = 128;
static constexpr int NORMALIZE_TARGET_STDDEV = 48;

// Reference noise statistics for adaptive threshold
static uint32_t g_reference_noise_accum = 0;
static uint16_t g_reference_noise_samples = 0;
static uint16_t g_reference_noise_pixels = 0;

static int g_last_adaptive_threshold = CHANGE_COUNT_THRESHOLD;

// ============================================================
//  Small utility helpers
// ============================================================
static inline int clampInt(int v, int lo, int hi)
{
  if (v < lo) return lo;
  if (v > hi) return hi;
  return v;
}

static inline int maxInt(int a, int b)
{
  return a > b ? a : b;
}

static inline int minInt(int a, int b)
{
  return a < b ? a : b;
}

static void discardOldFrames(uint8_t count = FLUSH_FRAMES_BEFORE_CAPTURE, uint16_t delayMs = FLUSH_DELAY_MS)
{
  for (uint8_t i = 0; i < count; i++) {
    camera_fb_t *fb = camera_capture();
    if (fb) {
      esp_camera_fb_return(fb);
    }
    delay(delayMs);
  }
}

static int countChangedPixels(const uint8_t *ref, const uint8_t *test, int pixelThreshold)
{
  int diff = 0;
  for (int i = 0; i < ROI_PIXELS; i++) {
    if (abs((int)ref[i] - (int)test[i]) > pixelThreshold) {
      diff++;
    }
  }
  return diff;
}

static void normalizeROI(uint8_t *roi)
{
  uint32_t sum = 0;
  uint32_t sumSq = 0;

  for (int i = 0; i < ROI_PIXELS; i++) {
    const uint8_t v = roi[i];
    sum += v;
    sumSq += (uint32_t)v * (uint32_t)v;
  }

  const float mean = (float)sum / (float)ROI_PIXELS;
  float variance = ((float)sumSq / (float)ROI_PIXELS) - (mean * mean);
  if (variance < 0.0f) variance = 0.0f;

  const float stddev = sqrtf(variance);

  // If the image is almost flat, skip normalization to avoid amplifying noise
  if (stddev < NORMALIZE_MIN_STDDEV) {
    return;
  }

  const float scale = (float)NORMALIZE_TARGET_STDDEV / stddev;

  for (int i = 0; i < ROI_PIXELS; i++) {
    float normalized = ((float)roi[i] - mean) * scale + NORMALIZE_TARGET_MEAN;
    int v = (int)lroundf(normalized);
    roi[i] = (uint8_t)clampInt(v, 0, 255);
  }
}

static int computeAdaptiveThreshold()
{
  // Adaptive threshold only moves upward from the base threshold.
  // This prevents the system from becoming too permissive.
  const int base = CHANGE_COUNT_THRESHOLD;
  const int noiseOffset = (int)g_reference_noise_pixels * 2; // simple, stable scaling

  int adaptive = base + noiseOffset;
  adaptive = clampInt(adaptive, base, ROI_PIXELS - 1);

  g_last_adaptive_threshold = adaptive;
  return adaptive;
}

// ============================================================
//  extractROI — centred square crop from grayscale frame
// ============================================================
void extractROI(camera_fb_t *fb, uint8_t *dest)
{
  const int w = fb->width;
  const int h = fb->height;

  const int cx = w / 2;
  const int cy = h / 2;

  int start_x = cx - ROI_SIZE / 2;
  int start_y = cy - ROI_SIZE / 2;

  // Keep ROI safely inside the frame
  if (start_x < 0) start_x = 0;
  if (start_y < 0) start_y = 0;
  if (start_x + ROI_SIZE > w) start_x = w - ROI_SIZE;
  if (start_y + ROI_SIZE > h) start_y = h - ROI_SIZE;

  int index = 0;

  for (int y = 0; y < ROI_SIZE; y++) {
    for (int x = 0; x < ROI_SIZE; x++) {
      const int px = start_x + x;
      const int py = start_y + y;

      if (px < 0 || px >= w || py < 0 || py >= h) {
        dest[index++] = 0;
      } else {
        dest[index++] = fb->buf[py * w + px];
      }
    }
  }
}

// ============================================================
//  smoothROI — 3x3 box blur (mean filter)
// ============================================================
void smoothROI(uint8_t *roi)
{
  static uint8_t temp[ROI_PIXELS];

  // Copy borders first
  memcpy(temp, roi, ROI_PIXELS);

  for (int y = 1; y < ROI_SIZE - 1; y++) {
    for (int x = 1; x < ROI_SIZE - 1; x++) {
      int sum = 0;
      for (int dy = -1; dy <= 1; dy++) {
        for (int dx = -1; dx <= 1; dx++) {
          sum += roi[(y + dy) * ROI_SIZE + (x + dx)];
        }
      }
      temp[y * ROI_SIZE + x] = (uint8_t)(sum / 9);
    }
  }

  memcpy(roi, temp, ROI_PIXELS);
}

// ============================================================
//  compareROI — pixel difference count
// ============================================================
int compareROI(uint8_t *ref, uint8_t *test)
{
  return countChangedPixels(ref, test, PIXEL_DIFF_THRESHOLD);
}

// ============================================================
//  createDiffHighlightImage — render test ROI + red defect border
// ============================================================
static void createDiffHighlightImage(uint8_t *ref, uint8_t *test, int pixelThreshold)
{
  const int roi_pixels = ROI_PIXELS;
  bool has_defect = false;

  int min_x = ROI_SIZE;
  int min_y = ROI_SIZE;
  int max_x = -1;
  int max_y = -1;

  for (int y = 0; y < ROI_SIZE; y++) {
    for (int x = 0; x < ROI_SIZE; x++) {
      const int idx = y * ROI_SIZE + x;
      if (abs((int)ref[idx] - (int)test[idx]) > pixelThreshold) {
        has_defect = true;
        if (x < min_x) min_x = x;
        if (y < min_y) min_y = y;
        if (x > max_x) max_x = x;
        if (y > max_y) max_y = y;
      }
    }
  }

  uint8_t *rgb = (uint8_t*)malloc(roi_pixels * 3);
  if (!rgb) {
    Serial.println("[ALG] Failed to allocate diff highlight buffer");
    return;
  }

  for (int i = 0; i < roi_pixels; i++) {
    const uint8_t gray = test[i];
    rgb[i * 3 + 0] = gray;
    rgb[i * 3 + 1] = gray;
    rgb[i * 3 + 2] = gray;
  }

  if (has_defect) {
    min_x = maxInt(0, min_x - 2);
    min_y = maxInt(0, min_y - 2);
    max_x = minInt(ROI_SIZE - 1, max_x + 2);
    max_y = minInt(ROI_SIZE - 1, max_y + 2);

    for (int y = min_y; y <= max_y; y++) {
      for (int x = min_x; x <= max_x; x++) {
        const bool border =
          (x - min_x < 2) || (max_x - x < 2) ||
          (y - min_y < 2) || (max_y - y < 2);

        if (!border) continue;

        const int idx = (y * ROI_SIZE + x) * 3;
        rgb[idx + 0] = 255;
        rgb[idx + 1] = 0;
        rgb[idx + 2] = 0;
      }
    }
  }

  if (state.diff_jpg) {
    free(state.diff_jpg);
    state.diff_jpg = nullptr;
    state.diff_len = 0;
  }

  if (!fmt2jpg(rgb, roi_pixels * 3, ROI_SIZE, ROI_SIZE, PIXFORMAT_RGB888, 80,
               &state.diff_jpg, &state.diff_len)) {
    Serial.println("[ALG] Failed to encode diff highlight image");
  } else {
    Serial.printf("[ALG] Diff highlight JPEG ready: %u bytes\n", (unsigned)state.diff_len);
  }

  free(rgb);
}

// ============================================================
//  captureReference — average REF_FRAMES into reference_roi
// ============================================================
void captureReference()
{
  state.busy = true;
  Serial.println("[ALG] Capture reference started");

  state.log_message    = "Capturing reference...";
  state.latest_result  = "Processing...";
  state.upload_status  = "Cloud upload idle";
  state.last_event_url  = "";
  g_reference_noise_accum = 0;
  g_reference_noise_samples = 0;
  g_reference_noise_pixels = 0;
  g_last_adaptive_threshold = CHANGE_COUNT_THRESHOLD;

  // Flush stale frames first so the first usable frame is fresh
  discardOldFrames();

  int frames_used = 0;

  for (int k = 0; k < REF_FRAMES; k++) {
    camera_fb_t *fb = camera_capture();
    if (!fb) {
      delay(BETWEEN_REF_FRAMES_DELAY_MS);
      continue;
    }

    extractROI(fb, state.temp_roi);
    smoothROI(state.temp_roi);
    normalizeROI(state.temp_roi);

    // Save the last valid frame as reference JPEG for UI display
    if (k == REF_FRAMES - 1) {
      if (state.ref_jpg) {
        free(state.ref_jpg);
        state.ref_jpg = nullptr;
        state.ref_len = 0;
      }

      if (!frame2jpg(fb, 80, &state.ref_jpg, &state.ref_len)) {
        Serial.println("[ALG] Failed to encode reference JPEG");
      } else {
        Serial.printf("[ALG] Reference JPEG ready: %u bytes\n", (unsigned)state.ref_len);
      }
    }

    // Running average
    if (frames_used == 0) {
      memcpy(state.reference_roi, state.temp_roi, ROI_PIXELS);
    } else {
      for (int i = 0; i < ROI_PIXELS; i++) {
        state.reference_roi[i] =
          (uint8_t)((state.reference_roi[i] * frames_used + state.temp_roi[i]) / (frames_used + 1));
      }

      // Measure reference noise against current accumulated template
      const int noise_pixels = countChangedPixels(
        state.reference_roi,
        state.temp_roi,
        maxInt(10, PIXEL_DIFF_THRESHOLD / 2)
      );

      g_reference_noise_accum += (uint32_t)noise_pixels;
      g_reference_noise_samples++;
    }

    frames_used++;

    esp_camera_fb_return(fb);
    delay(BETWEEN_REF_FRAMES_DELAY_MS);
  }

  if (frames_used == 0) {
    state.reference_ready = false;
    state.latest_result   = "Reference capture failed";
    state.log_message     = "No usable frames captured";
    Serial.println("[ALG] Reference capture failed");
    state.busy = false;
    return;
  }

  // Normalize final reference once more after averaging
  normalizeROI(state.reference_roi);

  if (g_reference_noise_samples > 0) {
    g_reference_noise_pixels = (uint16_t)(g_reference_noise_accum / g_reference_noise_samples);
  } else {
    g_reference_noise_pixels = 0;
  }

  g_last_adaptive_threshold = computeAdaptiveThreshold();

  state.reference_ready = true;
  state.latest_result   = "Reference captured";
  state.log_message     = "Reference stored — run test now";

  Serial.printf("[ALG] Reference complete. Noise baseline=%u, adaptive threshold=%d\n",
                g_reference_noise_pixels, g_last_adaptive_threshold);

  state.busy = false;
}

// ============================================================
//  runTest — average TEST_FRAMES and compare against reference
// ============================================================
void runTest()
{
  state.busy = true;
  Serial.println("[ALG] Test started");

  if (!state.reference_ready) {
    state.latest_result = "Capture reference first!";
    state.log_message   = "No reference stored";
    state.busy = false;
    return;
  }

  state.log_message   = "Running test...";
  state.latest_result  = "Processing...";

  // Flush stale frames first so the test uses a fresh capture
  discardOldFrames();

  int frames_used = 0;

  for (int k = 0; k < TEST_FRAMES; k++) {
    camera_fb_t *fb = camera_capture();
    if (!fb) {
      delay(BETWEEN_REF_FRAMES_DELAY_MS);
      continue;
    }

    extractROI(fb, state.temp_roi);
    smoothROI(state.temp_roi);
    normalizeROI(state.temp_roi);

    if (frames_used == 0) {
      memcpy(state.test_roi, state.temp_roi, ROI_PIXELS);
    } else {
      for (int i = 0; i < ROI_PIXELS; i++) {
        state.test_roi[i] =
          (uint8_t)((state.test_roi[i] * frames_used + state.temp_roi[i]) / (frames_used + 1));
      }
    }

    // Save the last valid frame as test JPEG for UI display
    if (k == TEST_FRAMES - 1) {
      if (state.test_jpg) {
        free(state.test_jpg);
        state.test_jpg = nullptr;
        state.test_len = 0;
      }

      if (!frame2jpg(fb, 80, &state.test_jpg, &state.test_len)) {
        Serial.println("[ALG] Failed to encode test JPEG");
      } else {
        Serial.printf("[ALG] Test JPEG ready: %u bytes\n", (unsigned)state.test_len);
      }
    }

    frames_used++;
    esp_camera_fb_return(fb);
    delay(BETWEEN_REF_FRAMES_DELAY_MS);
  }

  if (frames_used == 0) {
    state.latest_result = "Capture failed";
    state.log_message   = "Camera error";
    state.busy = false;
    return;
  }

  normalizeROI(state.test_roi);

  const int adaptiveThreshold = computeAdaptiveThreshold();
  const int diff = compareROI(state.reference_roi, state.test_roi);

  state.last_diff = diff;
  createDiffHighlightImage(state.reference_roi, state.test_roi, PIXEL_DIFF_THRESHOLD);

  Serial.printf("[ALG] Diff count: %d (adaptive threshold: %d, noise baseline: %u)\n",
                diff, adaptiveThreshold, g_reference_noise_pixels);

  if (diff > adaptiveThreshold) {
    state.latest_result = "DEFECT DETECTED";
    state.log_message   = "Hole missing / surface mismatch";
    uploadDefectEvent();
  } else {
    state.latest_result  = "OK";
    state.log_message    = "No defect found";
    state.upload_status  = "Cloud upload idle";
    state.last_event_url = "";
  }

  state.busy = false;
}
