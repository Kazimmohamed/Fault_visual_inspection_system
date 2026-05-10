#line 1 "C:\\Users\\kazim\\OneDrive\\Documents\\Arduino\\ESP32_Inspection_System\\ESP32_Inspection_System\\algorithm.h"
// ============================================================
//  algorithm.h
//  Core image processing — ROI extraction, smoothing, comparison.
//
//  THIS IS THE FILE TO EDIT when improving the algorithm.
//  No camera code. No WiFi code. Pure image math only.
//
//  Current approach : pixel differencing (v1 — legacy baseline)
//  Next step        : swap compareROI() with SSIM for v2
// ============================================================

#pragma once
#include <stdint.h>
#include "config.h"
#include "esp_camera.h"

// ---- Step 1: Extract a centred square ROI from a grayscale frame ----
// fb   : raw grayscale camera frame
// dest : pre-allocated buffer of size ROI_SIZE*ROI_SIZE
void extractROI(camera_fb_t *fb, uint8_t *dest);

// ---- Step 2: 3x3 box blur to reduce noise and lighting variation ----
// roi  : in-place — buffer is smoothed and written back
void smoothROI(uint8_t *roi);

// ---- Step 3: Compare reference vs test ROI ----
// Returns the number of pixels that differ by more than PIXEL_DIFF_THRESHOLD.
// Replace this function body to upgrade to SSIM or other metric.
int compareROI(uint8_t *ref, uint8_t *test);

// ---- High-level actions (called by web server routes) ----
void captureReference();   // averages REF_FRAMES into state.reference_roi
void runTest();            // compares current frame to reference, updates state
