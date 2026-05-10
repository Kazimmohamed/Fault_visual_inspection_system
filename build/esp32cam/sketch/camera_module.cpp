#line 1 "C:\\Users\\kazim\\OneDrive\\Documents\\Arduino\\ESP32_Inspection_System\\ESP32_Inspection_System\\camera_module.cpp"
// ============================================================
//  camera_module.cpp
//  Camera hardware init for AI-Thinker ESP32-CAM board.
//  Pin map is board-specific — do not change unless swapping boards.
// ============================================================

#include <Arduino.h>
#include <esp_camera.h>

#include "camera_module.h"
#include "config.h"

static void warmupCamera(uint8_t frames = 3, uint16_t delayMs = 40)
{
  for (uint8_t i = 0; i < frames; i++) {
    camera_fb_t *fb = esp_camera_fb_get();
    if (fb) {
      esp_camera_fb_return(fb);
    }
    delay(delayMs);
  }
}

bool camera_init()
{
  camera_config_t config;
  memset(&config, 0, sizeof(config));

  // ---- AI-Thinker pin map ----
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer   = LEDC_TIMER_0;

  config.pin_d0    = 5;
  config.pin_d1    = 18;
  config.pin_d2    = 19;
  config.pin_d3    = 21;
  config.pin_d4    = 36;
  config.pin_d5    = 39;
  config.pin_d6    = 34;
  config.pin_d7    = 35;

  config.pin_xclk  = 0;
  config.pin_pclk  = 22;
  config.pin_vsync = 25;
  config.pin_href  = 23;

  config.pin_sscb_sda = 26;
  config.pin_sscb_scl = 27;

  config.pin_pwdn  = 32;
  config.pin_reset = -1;   // no hardware reset pin on this board

  // ---- Timing & format ----
  config.xclk_freq_hz = CAMERA_XCLK_FREQ;
  config.pixel_format  = PIXFORMAT_GRAYSCALE;   // best for pixel-diff algorithm
  config.frame_size    = CAMERA_FRAME_SIZE;
  config.jpeg_quality  = CAMERA_JPEG_QUALITY;

  // Use PSRAM if available for better stability
  config.fb_count   = psramFound() ? 2 : 1;
  config.fb_location = psramFound() ? CAMERA_FB_IN_PSRAM : CAMERA_FB_IN_DRAM;
  config.grab_mode   = CAMERA_GRAB_LATEST;

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("[CAM] Init error 0x%x\n", err);
    return false;
  }

  sensor_t *s = esp_camera_sensor_get();
  if (s) {
    // Keep image stable for inspection
    s->set_brightness(s, 0);
    s->set_contrast(s, 0);
    s->set_saturation(s, 0);
    s->set_special_effect(s, 0);
    s->set_whitebal(s, 0);     // fixed white balance helps repeatability
    s->set_awb_gain(s, 0);
    s->set_gain_ctrl(s, 1);    // let sensor manage gain
    s->set_exposure_ctrl(s, 1); // let sensor manage exposure
    s->set_hmirror(s, 0);
    s->set_vflip(s, 0);
  }

  // Flush old frames so first test does not reuse stale buffer
  warmupCamera(3, 40);

  Serial.println("[CAM] Camera initialised OK");
  return true;
}

camera_fb_t* camera_capture()
{
  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) {
    Serial.println("[CAM] Frame capture failed");
  }
  return fb;
}