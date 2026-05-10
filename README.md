# ESP32 Visual Inspection System
### Edge-Based Visual Verification for Metal Component Defect Detection

---

## File Structure

```
ESP32_Inspection_System/
│
├── ESP32_Inspection_System.ino   ← Entry point. Do not add logic here.
│
├── config.h                      ← ALL tunable parameters. Edit this first.
│
├── state.h / state.cpp           ← Shared global state (one struct, used by all modules)
│
├── camera_module.h / .cpp        ← Camera hardware init + raw frame capture only
│
├── algorithm.h / .cpp            ← CORE IMAGE PROCESSING (ROI, smooth, compare)
│                                    Edit this file to upgrade the algorithm.
│
├── web_server_module.h / .cpp    ← WiFi + HTTP routes + /status JSON endpoint
│
└── ui_page.h                     ← Complete HTML/CSS/JS dashboard UI
```

---

## How to Flash

1. Open `ESP32_Inspection_System/` folder in Arduino IDE
2. Board: **AI Thinker ESP32-CAM** (Tools → Board → ESP32 Arduino → AI Thinker ESP32-CAM)
3. Set **Upload Speed: 115200**
4. Set **Partition Scheme: Huge APP (3MB No OTA)**
5. Connect FTDI programmer, short **IO0 to GND** before uploading
6. Upload → disconnect IO0 from GND → press RST
7. Open Serial Monitor at 115200 baud — IP address will print
8. Open browser to that IP address

---

## WiFi Credentials

Edit `config.h`:
```cpp
#define WIFI_SSID     "your_network_name"
#define WIFI_PASSWORD "your_password"
```

---

## How to Use

1. Place **good reference part** under camera → Click **Capture Reference**
2. Place **test part** under camera → Click **Run Test**
3. Dashboard shows:
   - Both images side by side (auto-refresh every 2 seconds)
   - PASS / DEFECT DETECTED verdict
   - Diff pixel count + visual bar
   - Live event log

---

## How to Tune (if getting false results)

All in `config.h`:

| Parameter | Effect | Increase if... | Decrease if... |
|---|---|---|---|
| `PIXEL_DIFF_THRESHOLD` | Per-pixel sensitivity | Too many false positives | Missing real defects |
| `CHANGE_COUNT_THRESHOLD` | Overall sensitivity | Noise triggering fails | Holes not being caught |
| `ROI_SIZE` | Area inspected | Need wider coverage | Too slow / noisy |
| `REF_FRAMES` | Reference stability | Lighting is unstable | Takes too long |
| `TEST_FRAMES` | Test stability | Test readings are noisy | Takes too long |

---

## How to Upgrade the Algorithm (v2)

Open `algorithm.cpp` and replace the `compareROI()` function body:

```cpp
// Current v1 — pixel diff
int compareROI(uint8_t *ref, uint8_t *test) {
  int diff = 0;
  for (int i = 0; i < ROI_SIZE * ROI_SIZE; i++)
    if (abs((int)ref[i] - (int)test[i]) > PIXEL_DIFF_THRESHOLD)
      diff++;
  return diff;
}

// Future v2 — SSIM (run on Raspberry Pi, not ESP32)
// Move processing to RPi and call /capture endpoint instead
```

The algorithm is completely isolated — no other file needs to change.

---

## Web Endpoints

| Endpoint | Method | Description |
|---|---|---|
| `/` | GET | Full dashboard UI |
| `/capture` | GET | Trigger reference capture |
| `/test` | GET | Trigger defect test |
| `/ref.jpg` | GET | Last reference JPEG |
| `/test.jpg` | GET | Last test JPEG |
| `/diff.jpg` | GET | Last defect-highlight ROI image |
| `/status` | GET | JSON: result, log, diff count, ref_ready |

---

## Cloud Defect Storage (Supabase)

This repo now includes a tiny Node backend in `cloud-backend/server.js` that stores defect events in **Supabase Storage**.

The backend keeps:

- one processed defect image per event
- one readable JSON log per event
- a small JSON event manifest in the same bucket

### What it does

- ESP32 still performs inspection locally
- If result is `DEFECT DETECTED`, the ESP32:
  - creates a defect event on the backend
  - uploads the existing test image call for compatibility
  - uploads the defect-highlight image, which the backend stores as `defect.jpg`
  - marks the event as complete
- The backend stores the event in a clean Supabase folder structure and serves a simple history page

### Step 1: Configure backend environment variables

Copy `cloud-backend/.env.example` to `cloud-backend/.env` and fill in:

```env
PORT=8080
HOST=0.0.0.0
PUBLIC_BASE_URL=http://localhost:8080
SUPABASE_URL=https://YOUR_PROJECT.supabase.co
SUPABASE_SERVICE_ROLE_KEY=YOUR_SERVICE_ROLE_KEY
SUPABASE_STORAGE_BUCKET=defect-images
DEFAULT_DEVICE_ID=esp32-cam-01
INSPECTION_THRESHOLD=1000
INSPECTION_ROI_SIZE=80
INSPECTION_ALGORITHM=Pixel difference v1
```

Notes:

- `SUPABASE_URL` comes from your Supabase project settings
- `SUPABASE_SERVICE_ROLE_KEY` comes from your Supabase API keys
- keep the service role key **only on the backend**, never in ESP32 firmware
- the backend will create the storage bucket automatically if it does not exist
- metadata variables are written into each event's `log.json`

### Step 2: Install and run the backend

```powershell
cd cloud-backend
npm install
npm start
```

Default local address:

```text
http://localhost:8080
```

For ESP32 testing on the same WiFi, use your computer's LAN IP, for example:

```text
http://192.168.1.5:8080
```

### Step 3: Point the ESP32 to the backend

Edit `ESP32_Inspection_System/config.h`:

```cpp
#define DEVICE_ID         "esp32-cam-01"
#define CLOUD_UPLOAD_URL  "http://192.168.1.5:8080"
#define ENABLE_CLOUD_UPLOAD true
```

If you later deploy the backend publicly, replace that URL with the public backend URL.

### Step 4: Flash and test

1. Start the backend
2. Flash the ESP32 sketch
3. Capture reference
4. Run a defective sample
5. When a defect is detected, the ESP32 uploads:
   - the legacy test image request, accepted by the backend without storage
   - defect-highlight image, stored as `defect.jpg`

### Step 5: View events from anywhere

Open the backend root URL in a browser:

```text
http://192.168.1.5:8080/
```

That page reads the latest events from Supabase and displays the stored defect image, timestamp, device ID, and diff count.

### Supabase storage layout

Events are stored in the existing `defect-images` bucket:

```text
esp32-cam-01/2026-05-09/defect-20260509-170215/
  defect.jpg
  log.json
```

`log.json` contains readable event metadata such as `device_id`, `timestamp`, `result`, `diff_count`, `threshold`, `roi_size`, `algorithm`, and `image_file`.

### Backend API

| Endpoint | Method | Description |
|---|---|---|
| `/api/events/start` | POST | Create a new defect event in the cloud manifest |
| `/api/events/:id/test.jpg` | POST | Compatibility endpoint; accepted but not stored |
| `/api/events/:id/diff.jpg` | POST | Upload defect-highlight image as `defect.jpg` in Supabase Storage |
| `/api/events/:id/complete` | POST | Mark event complete in the cloud manifest |
| `/api/events` | GET | List stored events from Supabase Storage manifest |
| `/events/:id` | GET | View one event as JSON |

---

## Project Context

- **Target**: Tier-3/4 automotive MSME metal component inspection
- **Test objects**: Plain metal plate (reference) vs plate with holes (defective)
- **Algorithm v1**: Pixel differencing with 3x3 box blur smoothing
- **Algorithm v2 (next step)**: SSIM + Canny edges on Raspberry Pi
- **Validation dataset**: NEU Surface Defect Database
