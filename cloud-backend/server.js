const http = require('http');
const fs = require('fs');
const path = require('path');
const { URL } = require('url');
const { createClient } = require('@supabase/supabase-js');

loadEnvFile(path.join(__dirname, '.env'));

const PORT = Number(process.env.PORT || 8080);
const HOST = process.env.HOST || '0.0.0.0';
const PUBLIC_BASE_URL = process.env.PUBLIC_BASE_URL || `http://localhost:${PORT}`;
const SUPABASE_URL = process.env.SUPABASE_URL || '';
const SUPABASE_SERVICE_ROLE_KEY = process.env.SUPABASE_SERVICE_ROLE_KEY || '';
const SUPABASE_STORAGE_BUCKET = process.env.SUPABASE_STORAGE_BUCKET || 'defect-images';
const MANIFEST_PATH = 'index/events.json';
const DEFECT_IMAGE_FILE = 'defect.jpg';
const EVENT_LOG_FILE = 'log.json';
const DEFAULT_DEVICE_ID = process.env.DEFAULT_DEVICE_ID || 'esp32-cam-01';
const INSPECTION_THRESHOLD = Number(process.env.INSPECTION_THRESHOLD || 1000);
const INSPECTION_ROI_SIZE = Number(process.env.INSPECTION_ROI_SIZE || 100);
const INSPECTION_ALGORITHM = process.env.INSPECTION_ALGORITHM || 'Pixel difference v1';
let manifestCache = [];

if (!SUPABASE_URL || !SUPABASE_SERVICE_ROLE_KEY) {
  throw new Error(
    'Missing Supabase configuration. Set SUPABASE_URL and SUPABASE_SERVICE_ROLE_KEY in cloud-backend/.env'
  );
}

const supabase = createClient(SUPABASE_URL, SUPABASE_SERVICE_ROLE_KEY, {
  auth: {
    persistSession: false,
    autoRefreshToken: false,
  },
});

function loadEnvFile(envPath) {
  if (!fs.existsSync(envPath)) return;

  const lines = fs.readFileSync(envPath, 'utf8').split(/\r?\n/);
  for (const line of lines) {
    const trimmed = line.trim();
    if (!trimmed || trimmed.startsWith('#')) continue;

    const splitIndex = trimmed.indexOf('=');
    if (splitIndex === -1) continue;

    const key = trimmed.slice(0, splitIndex).trim();
    const value = trimmed.slice(splitIndex + 1).trim();

    if (!process.env[key]) {
      process.env[key] = value;
    }
  }
}

function sendJson(res, statusCode, payload) {
  const body = JSON.stringify(payload);
  res.writeHead(statusCode, {
    'Content-Type': 'application/json',
    'Content-Length': Buffer.byteLength(body),
    'Access-Control-Allow-Origin': '*',
  });
  res.end(body);
}

function sendText(res, statusCode, body, contentType = 'text/plain; charset=utf-8') {
  res.writeHead(statusCode, {
    'Content-Type': contentType,
    'Content-Length': Buffer.byteLength(body),
  });
  res.end(body);
}

function notFound(res) {
  sendJson(res, 404, { error: 'Not found' });
}

function readBody(req) {
  return new Promise((resolve, reject) => {
    const chunks = [];
    req.on('data', (chunk) => chunks.push(chunk));
    req.on('end', () => resolve(Buffer.concat(chunks)));
    req.on('error', reject);
  });
}

function padNumber(value, size = 2) {
  return String(value).padStart(size, '0');
}

function getLocalTimestampParts(date = new Date()) {
  const year = date.getFullYear();
  const month = padNumber(date.getMonth() + 1);
  const day = padNumber(date.getDate());
  const hours = padNumber(date.getHours());
  const minutes = padNumber(date.getMinutes());
  const seconds = padNumber(date.getSeconds());

  return {
    dateFolder: `${year}-${month}-${day}`,
    compactDate: `${year}${month}${day}`,
    compactTime: `${hours}${minutes}${seconds}`,
  };
}

function sanitizePathSegment(value, fallback) {
  const cleaned = String(value || '')
    .trim()
    .toLowerCase()
    .replace(/[^a-z0-9_-]+/g, '-')
    .replace(/^-+|-+$/g, '');

  return cleaned || fallback;
}

function buildReadableEventId(date = new Date()) {
  const { compactDate, compactTime } = getLocalTimestampParts(date);
  const baseId = `defect-${compactDate}-${compactTime}`;
  const duplicateCount = manifestCache.filter((event) =>
    String(event.id || '').startsWith(baseId)
  ).length;

  return duplicateCount === 0 ? baseId : `${baseId}-${padNumber(duplicateCount + 1, 3)}`;
}

function buildEventStorageLayout(deviceId, eventId, date = new Date()) {
  const safeDeviceId = sanitizePathSegment(deviceId, DEFAULT_DEVICE_ID);
  const { dateFolder } = getLocalTimestampParts(date);
  const eventFolder = `${safeDeviceId}/${dateFolder}/${eventId}`;

  return {
    deviceId: safeDeviceId,
    dateFolder,
    eventFolder,
    defectImagePath: `${eventFolder}/${DEFECT_IMAGE_FILE}`,
    logPath: `${eventFolder}/${EVENT_LOG_FILE}`,
  };
}

function getEventStorageLayout(event) {
  if (event.storage) return event.storage;

  const createdAt = event.createdAt ? new Date(event.createdAt) : new Date();
  return buildEventStorageLayout(event.deviceId, event.id, createdAt);
}

function getPublicStorageUrl(storagePath) {
  const { data } = supabase.storage
    .from(SUPABASE_STORAGE_BUCKET)
    .getPublicUrl(storagePath);
  return data.publicUrl;
}

async function ensureBucketExists() {
  const { data, error } = await supabase.storage.listBuckets();
  if (error) throw error;

  const exists = (data || []).some((bucket) => bucket.name === SUPABASE_STORAGE_BUCKET);
  if (exists) return;

  const { error: createError } = await supabase.storage.createBucket(
    SUPABASE_STORAGE_BUCKET,
    { public: true }
  );

  if (createError) throw createError;
}

async function readManifest() {
  const { data, error } = await supabase.storage
    .from(SUPABASE_STORAGE_BUCKET)
    .download(MANIFEST_PATH);

  if (error) {
    if (error.message && error.message.toLowerCase().includes('not found')) {
      return [];
    }
    throw error;
  }

  const text = await data.text();
  if (!text.trim()) return [];

  try {
    return JSON.parse(text);
  } catch {
    return [];
  }
}

async function writeManifest(events) {
  const body = Buffer.from(JSON.stringify(events, null, 2), 'utf8');
  const { error } = await supabase.storage
    .from(SUPABASE_STORAGE_BUCKET)
    .upload(MANIFEST_PATH, body, {
      contentType: 'application/json',
      upsert: true,
    });

  if (error) throw error;
}

async function uploadJson(storagePath, payload) {
  const body = Buffer.from(JSON.stringify(payload, null, 2), 'utf8');
  const { error } = await supabase.storage
    .from(SUPABASE_STORAGE_BUCKET)
    .upload(storagePath, body, {
      contentType: 'application/json',
      upsert: true,
    });

  if (error) throw error;
}

function buildEventLog(event) {
  return {
    device_id: event.deviceId,
    timestamp: event.createdAt,
    result: event.result,
    diff_count: event.diff,
    threshold: event.threshold,
    roi_size: event.roiSize,
    algorithm: event.algorithm,
    image_file: DEFECT_IMAGE_FILE,
  };
}

async function writeEventLog(event) {
  const storage = getEventStorageLayout(event);
  await uploadJson(storage.logPath, buildEventLog(event));
  return getPublicStorageUrl(storage.logPath);
}

async function fetchEvents() {
  return [...manifestCache].sort((a, b) => new Date(b.createdAt) - new Date(a.createdAt));
}

async function fetchEvent(eventId) {
  return manifestCache.find((event) => event.id === eventId) || null;
}

async function updateManifest(eventId, updater) {
  const index = manifestCache.findIndex((event) => event.id === eventId);
  if (index === -1) return null;

  manifestCache[index] = updater(manifestCache[index]);
  await writeManifest(manifestCache);
  return manifestCache[index];
}

async function createEvent(payload) {
  const createdAt = new Date();
  const deviceId = String(payload.deviceId || DEFAULT_DEVICE_ID).trim() || DEFAULT_DEVICE_ID;
  const eventId = buildReadableEventId(createdAt);
  const storage = buildEventStorageLayout(deviceId, eventId, createdAt);

  const event = {
    id: eventId,
    deviceId,
    diff: Number(payload.diff || 0),
    result: payload.result || 'DEFECT DETECTED',
    status: 'pending',
    createdAt: createdAt.toISOString(),
    completedAt: null,
    threshold: Number(payload.threshold || INSPECTION_THRESHOLD),
    roiSize: Number(payload.roiSize || INSPECTION_ROI_SIZE),
    algorithm: payload.algorithm || INSPECTION_ALGORITHM,
    imageFile: DEFECT_IMAGE_FILE,
    defectImageUrl: '',
    logUrl: '',
    storage,
  };

  event.logUrl = await writeEventLog(event);
  manifestCache.unshift(event);
  await writeManifest(manifestCache);
  console.log('[API] Created event', eventId, 'device=', event.deviceId, 'diff=', event.diff);
  return event;
}

async function uploadImage(eventId, kind, buffer) {
  const event = await fetchEvent(eventId);
  if (!event) {
    throw new Error(`Event ${eventId} not found before image upload`);
  }

  if (kind === 'test') {
    console.log('[API] Received compatibility test image for', eventId, '-', buffer.length, 'bytes');
    return event;
  }

  const storage = getEventStorageLayout(event);
  console.log('[API] Uploading defect image for', eventId, '-', buffer.length, 'bytes');

  const { error } = await supabase.storage
    .from(SUPABASE_STORAGE_BUCKET)
    .upload(storage.defectImagePath, buffer, {
      contentType: 'image/jpeg',
      upsert: true,
    });

  if (error) throw error;

  const publicUrl = getPublicStorageUrl(storage.defectImagePath);
  let updated = await updateManifest(eventId, (existingEvent) => ({
    ...existingEvent,
    imageFile: DEFECT_IMAGE_FILE,
    defectImageUrl: publicUrl,
  }));

  if (!updated) {
    throw new Error(`Event ${eventId} not found after image upload`);
  }

  const logUrl = await writeEventLog(updated);
  updated = await updateManifest(eventId, (existingEvent) => ({
    ...existingEvent,
    logUrl,
  }));

  console.log('[API] Uploaded defect image for', eventId);
  return updated;
}

function escapeHtml(value) {
  return String(value)
    .replace(/&/g, '&amp;')
    .replace(/</g, '&lt;')
    .replace(/>/g, '&gt;')
    .replace(/"/g, '&quot;')
    .replace(/'/g, '&#39;');
}

function buildEventPage(events) {
  const cards = events.map((event) => {
    const defectImageUrl = event.defectImageUrl || event.diffImageUrl || '';
    const defectImage = defectImageUrl
      ? `<img src="${escapeHtml(defectImageUrl)}" alt="Defect highlight image">`
      : '<div class="placeholder">Pending defect image</div>';
    const deviceId = event.deviceId || 'unknown-device';
    const diffCount = Number(event.diff || 0);

    const eventLink = `${PUBLIC_BASE_URL}/events/${encodeURIComponent(event.id)}`;

    return `
      <article class="card">
        <div class="card-head">
          <div>
            <div class="eyebrow">${escapeHtml(deviceId)}</div>
            <h2>${escapeHtml(event.id)}</h2>
          </div>
          <span class="badge ${event.status === 'complete' ? 'ok' : 'pending'}">${escapeHtml(event.status)}</span>
        </div>
        <div class="meta">
          <span>Timestamp: ${new Date(event.createdAt).toLocaleString()}</span>
          <span>Device ID: ${escapeHtml(deviceId)}</span>
          <span>Diff Count: ${escapeHtml(diffCount)}</span>
          <span>Verdict: ${escapeHtml(event.result)}</span>
        </div>
        <div class="images single">
          <div class="img-card">
            <div class="img-title">Defect Highlight</div>
            ${defectImage}
          </div>
        </div>
        <a class="event-link" href="${eventLink}">Open event JSON</a>
      </article>
    `;
  }).join('');

  return `<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>ESP32 Defect Events</title>
  <style>
    :root {
      --bg: #f2f5f8;
      --surface: #ffffff;
      --text: #102030;
      --muted: #5f7285;
      --line: #d5dfe8;
      --accent: #005fcc;
      --danger: #cf2e2e;
      --ok: #0d8a43;
    }
    * { box-sizing: border-box; }
    body {
      margin: 0;
      font-family: "Segoe UI", sans-serif;
      background: linear-gradient(180deg, #edf3f8 0%, #f7fafc 100%);
      color: var(--text);
    }
    .shell {
      max-width: 1200px;
      margin: 0 auto;
      padding: 24px;
    }
    .hero {
      margin-bottom: 20px;
      padding: 24px;
      border: 1px solid var(--line);
      background: rgba(255,255,255,0.88);
      border-radius: 18px;
    }
    .hero h1 {
      margin: 0 0 8px;
      font-size: 32px;
    }
    .hero p {
      margin: 0;
      color: var(--muted);
    }
    .grid {
      display: grid;
      gap: 16px;
    }
    .card {
      background: var(--surface);
      border: 1px solid var(--line);
      border-radius: 18px;
      padding: 18px;
      box-shadow: 0 10px 30px rgba(16,32,48,0.06);
    }
    .card-head {
      display: flex;
      justify-content: space-between;
      align-items: start;
      gap: 12px;
      margin-bottom: 10px;
    }
    .eyebrow {
      font-size: 12px;
      letter-spacing: 0.08em;
      text-transform: uppercase;
      color: var(--muted);
    }
    .card h2 {
      margin: 4px 0 0;
      font-size: 22px;
    }
    .badge {
      padding: 6px 10px;
      border-radius: 999px;
      font-size: 12px;
      font-weight: 600;
      text-transform: uppercase;
    }
    .badge.ok {
      background: rgba(13,138,67,0.12);
      color: var(--ok);
    }
    .badge.pending {
      background: rgba(207,46,46,0.12);
      color: var(--danger);
    }
    .meta {
      display: flex;
      flex-wrap: wrap;
      gap: 10px 18px;
      margin-bottom: 16px;
      color: var(--muted);
      font-size: 14px;
    }
    .images {
      display: grid;
      grid-template-columns: repeat(auto-fit, minmax(260px, 1fr));
      gap: 14px;
    }
    .images.single {
      grid-template-columns: minmax(260px, 520px);
    }
    .img-card {
      border: 1px solid var(--line);
      border-radius: 14px;
      overflow: hidden;
      background: #fafcfe;
    }
    .img-title {
      padding: 10px 12px;
      border-bottom: 1px solid var(--line);
      font-size: 12px;
      font-weight: 700;
      text-transform: uppercase;
      letter-spacing: 0.08em;
      color: var(--muted);
    }
    .img-card img,
    .placeholder {
      display: block;
      width: 100%;
      min-height: 220px;
      object-fit: contain;
      background: #0f151a;
      color: #cdd9e5;
    }
    .placeholder {
      display: flex;
      align-items: center;
      justify-content: center;
      padding: 16px;
      text-align: center;
    }
    .event-link {
      display: inline-block;
      margin-top: 14px;
      color: var(--accent);
      text-decoration: none;
      font-weight: 600;
    }
  </style>
</head>
<body>
  <main class="shell">
    <section class="hero">
      <h1>ESP32 Defect Event History</h1>
      <p>Failed inspections are stored in Supabase Storage and can be viewed from anywhere the backend is reachable.</p>
    </section>
    <section class="grid">
      ${cards || '<article class="card"><p>No defect events uploaded yet.</p></article>'}
    </section>
  </main>
</body>
</html>`;
}

async function routeRequest(req, res) {
  const requestUrl = new URL(req.url, PUBLIC_BASE_URL);
  const pathname = requestUrl.pathname;

  if (req.method === 'OPTIONS') {
    res.writeHead(204, {
      'Access-Control-Allow-Origin': '*',
      'Access-Control-Allow-Headers': 'Content-Type',
      'Access-Control-Allow-Methods': 'GET,POST,OPTIONS',
    });
    res.end();
    return;
  }

  if (req.method === 'GET' && pathname === '/') {
    const body = buildEventPage(await fetchEvents());
    sendText(res, 200, body, 'text/html; charset=utf-8');
    return;
  }

  if (req.method === 'GET' && pathname === '/api/events') {
    sendJson(res, 200, { events: await fetchEvents() });
    return;
  }

  if (req.method === 'GET' && pathname.startsWith('/events/')) {
    const eventId = pathname.split('/')[2];
    const event = await fetchEvent(eventId);
    if (!event) {
      notFound(res);
      return;
    }
    sendJson(res, 200, event);
    return;
  }

  if (req.method === 'POST' && pathname === '/api/events/start') {
    const payload = JSON.parse((await readBody(req)).toString('utf8') || '{}');
    const event = await createEvent(payload);
    sendJson(res, 201, {
      eventId: event.id,
      eventUrl: `${PUBLIC_BASE_URL}/events/${event.id}`,
    });
    return;
  }

  const uploadMatch = pathname.match(/^\/api\/events\/([^/]+)\/(test|diff)\.jpg$/);
  if (req.method === 'POST' && uploadMatch) {
    const eventId = uploadMatch[1];
    const kind = uploadMatch[2];
    const event = await fetchEvent(eventId);
    if (!event) {
      notFound(res);
      return;
    }

    const buffer = await readBody(req);
    const updated = await uploadImage(eventId, kind, buffer);
    sendJson(res, 200, updated);
    return;
  }

  const completeMatch = pathname.match(/^\/api\/events\/([^/]+)\/complete$/);
  if (req.method === 'POST' && completeMatch) {
    const eventId = completeMatch[1];
    let updated = await updateManifest(eventId, (event) => ({
      ...event,
      status: 'complete',
      completedAt: new Date().toISOString(),
    }));

    if (!updated) {
      notFound(res);
      return;
    }

    const logUrl = await writeEventLog(updated);
    updated = await updateManifest(eventId, (event) => ({
      ...event,
      logUrl,
    }));

    console.log('[API] Completed event', eventId);
    sendJson(res, 200, updated);
    return;
  }

  notFound(res);
}

async function bootstrap() {
  await ensureBucketExists();

  const events = await readManifest();
  manifestCache = Array.isArray(events) ? events : [];
  if (!Array.isArray(events)) {
    await writeManifest(manifestCache);
  }
}

bootstrap()
  .then(() => {
    const server = http.createServer((req, res) => {
      routeRequest(req, res).catch((error) => {
        console.error(error);
        sendJson(res, 500, { error: error.message || 'Internal server error' });
      });
    });

    server.listen(PORT, HOST, () => {
      console.log(`Defect backend listening on ${PUBLIC_BASE_URL}`);
    });
  })
  .catch((error) => {
    console.error('Backend bootstrap failed:', error);
    process.exit(1);
  });
