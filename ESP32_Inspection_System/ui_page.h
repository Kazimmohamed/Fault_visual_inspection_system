// ============================================================
//  ui_page.h
//  Full HTML/CSS/JS UI served by the web server.
//  Industrial dark-theme dashboard. Edit only this file for UI changes.
//  Images auto-refresh every 1.5s via JS polling.
// ============================================================

#pragma once

const char UI_PAGE[] PROGMEM = R"rawhtml(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>ESP32 Visual Inspection</title>
<style>
  @import url('https://fonts.googleapis.com/css2?family=Share+Tech+Mono&family=Barlow:wght@300;400;600;700&display=swap');

  *, *::before, *::after { box-sizing: border-box; margin: 0; padding: 0; }

  :root {
    --bg:       #0d0f12;
    --surface:  #161a20;
    --panel:    #1c2128;
    --border:   #2a3140;
    --accent:   #00d4ff;
    --pass:     #00e676;
    --fail:     #ff3d3d;
    --warn:     #ffb300;
    --text:     #e0e8f0;
    --muted:    #6a7a8a;
    --mono:     'Share Tech Mono', monospace;
    --sans:     'Barlow', sans-serif;
  }

  html, body {
    height: 100%;
    background: var(--bg);
    color: var(--text);
    font-family: var(--sans);
    font-size: 14px;
  }

  /* ---- Top bar ---- */
  .topbar {
    display: flex;
    align-items: center;
    justify-content: space-between;
    padding: 12px 24px;
    background: var(--surface);
    border-bottom: 1px solid var(--border);
  }

  .topbar-title {
    font-size: 13px;
    font-weight: 600;
    letter-spacing: 0.18em;
    text-transform: uppercase;
    color: var(--accent);
    font-family: var(--mono);
  }

  .topbar-tag {
    font-size: 11px;
    color: var(--muted);
    font-family: var(--mono);
    letter-spacing: 0.08em;
  }

  /* ---- Main layout ---- */
  .main {
    display: grid;
    grid-template-columns: 1fr 320px;
    grid-template-rows: auto 1fr;
    gap: 16px;
    padding: 16px 20px;
    height: calc(100vh - 49px);
  }

  /* ---- Status bar ---- */
  .status-bar {
    grid-column: 1 / -1;
    display: flex;
    align-items: center;
    gap: 20px;
    padding: 12px 20px;
    background: var(--surface);
    border: 1px solid var(--border);
    border-radius: 6px;
  }

  .status-label {
    font-size: 11px;
    color: var(--muted);
    text-transform: uppercase;
    letter-spacing: 0.12em;
    font-family: var(--mono);
    flex-shrink: 0;
  }

  .verdict {
    font-size: 22px;
    font-weight: 700;
    font-family: var(--mono);
    letter-spacing: 0.06em;
    transition: color 0.3s;
  }

  .verdict.ok   { color: var(--pass); }
  .verdict.fail { color: var(--fail); }
  .verdict.idle { color: var(--muted); }

  .divider { width: 1px; height: 32px; background: var(--border); flex-shrink: 0; }

  .meta-item { display: flex; flex-direction: column; gap: 2px; }
  .meta-key  { font-size: 10px; color: var(--muted); text-transform: uppercase; letter-spacing: 0.1em; font-family: var(--mono); }
  .meta-val  { font-size: 14px; font-family: var(--mono); color: var(--text); }

  .diff-bar-wrap {
    flex: 1;
    display: flex;
    flex-direction: column;
    gap: 4px;
  }

  .diff-bar-track {
    height: 6px;
    background: var(--panel);
    border-radius: 3px;
    overflow: hidden;
    border: 1px solid var(--border);
  }

  .diff-bar-fill {
    height: 100%;
    border-radius: 3px;
    transition: width 0.4s ease, background 0.4s;
    background: var(--pass);
  }

  /* ---- Images panel ---- */
  .images-panel {
    display: grid;
    grid-template-columns: repeat(3, minmax(0, 1fr));
    gap: 12px;
    align-content: start;
  }

  .img-card {
    background: var(--surface);
    border: 1px solid var(--border);
    border-radius: 8px;
    overflow: hidden;
    display: flex;
    flex-direction: column;
  }

  .img-card-header {
    display: flex;
    align-items: center;
    justify-content: space-between;
    padding: 8px 12px;
    border-bottom: 1px solid var(--border);
    background: var(--panel);
  }

  .img-card-title {
    font-size: 11px;
    font-weight: 600;
    text-transform: uppercase;
    letter-spacing: 0.14em;
    font-family: var(--mono);
    color: var(--accent);
  }

  .img-badge {
    font-size: 10px;
    font-family: var(--mono);
    padding: 2px 7px;
    border-radius: 3px;
    letter-spacing: 0.08em;
  }

  .img-badge.ref  { background: #1a2a3a; color: var(--accent); border: 1px solid #2a4a6a; }
  .img-badge.test { background: #2a1a1a; color: var(--warn);   border: 1px solid #5a3a1a; }

  .img-wrap {
    flex: 1;
    display: flex;
    align-items: center;
    justify-content: center;
    padding: 10px;
    min-height: 180px;
    background: #0a0c0e;
  }

  .img-wrap img {
    max-width: 100%;
    max-height: 240px;
    display: block;
    image-rendering: pixelated;
    border-radius: 2px;
  }

  .img-placeholder {
    color: var(--muted);
    font-family: var(--mono);
    font-size: 12px;
    text-align: center;
    line-height: 1.8;
  }

  /* ---- Controls sidebar ---- */
  .sidebar {
    display: flex;
    flex-direction: column;
    gap: 12px;
  }

  .card {
    background: var(--surface);
    border: 1px solid var(--border);
    border-radius: 8px;
    overflow: hidden;
  }

  .card-header {
    padding: 8px 14px;
    background: var(--panel);
    border-bottom: 1px solid var(--border);
    font-size: 10px;
    font-family: var(--mono);
    text-transform: uppercase;
    letter-spacing: 0.14em;
    color: var(--muted);
  }

  .card-body { padding: 14px; }

  /* ---- Buttons ---- */
  .btn {
    display: block;
    width: 100%;
    padding: 11px 16px;
    border: none;
    border-radius: 5px;
    font-family: var(--mono);
    font-size: 13px;
    font-weight: 600;
    letter-spacing: 0.1em;
    text-transform: uppercase;
    cursor: pointer;
    transition: opacity 0.15s, transform 0.1s;
    text-align: center;
    text-decoration: none;
  }

  .btn:active { transform: scale(0.98); }
  .btn:disabled { opacity: 0.45; cursor: not-allowed; }

  .btn-ref {
    background: #0a2a3a;
    color: var(--accent);
    border: 1px solid #1a4a6a;
    margin-bottom: 10px;
  }

  .btn-ref:hover:not(:disabled) { background: #0f3a4e; }

  .btn-test {
    background: #1a0a0a;
    color: var(--fail);
    border: 1px solid #5a1a1a;
  }

  .btn-test:hover:not(:disabled) { background: #2a1010; }

  /* ---- Log ---- */
  .log-box {
    font-family: var(--mono);
    font-size: 11px;
    color: var(--muted);
    line-height: 1.7;
    max-height: 140px;
    overflow-y: auto;
  }

  .log-line { padding: 2px 0; border-bottom: 1px solid #1e242c; }
  .log-line:last-child { color: var(--text); }
  .log-time { color: #3a5a7a; margin-right: 6px; }

  .cloud-status {
    margin-top: 10px;
    padding-top: 10px;
    border-top: 1px solid var(--border);
    font-family: var(--mono);
    font-size: 11px;
    color: var(--text);
    line-height: 1.6;
    word-break: break-word;
  }

  .cloud-label {
    color: var(--muted);
    text-transform: uppercase;
    letter-spacing: 0.08em;
  }

  /* ---- Params table ---- */
  .param-row {
    display: flex;
    justify-content: space-between;
    align-items: center;
    padding: 5px 0;
    border-bottom: 1px solid var(--border);
    font-family: var(--mono);
    font-size: 12px;
  }

  .param-row:last-child { border-bottom: none; }
  .param-key { color: var(--muted); }
  .param-val { color: var(--accent); }

  /* ---- Live indicator ---- */
  .live-dot {
    display: inline-block;
    width: 7px; height: 7px;
    border-radius: 50%;
    background: var(--pass);
    margin-right: 5px;
    animation: pulse 1.5s infinite;
  }

  @keyframes pulse {
    0%, 100% { opacity: 1; }
    50%       { opacity: 0.3; }
  }

  @media (max-width: 1180px) {
    .main {
      grid-template-columns: 1fr;
      grid-template-rows: auto auto auto;
      height: auto;
    }

    .images-panel {
      grid-template-columns: repeat(auto-fit, minmax(220px, 1fr));
    }
  }

  /* ---- Scrollbar ---- */
  ::-webkit-scrollbar { width: 4px; }
  ::-webkit-scrollbar-track { background: var(--surface); }
  ::-webkit-scrollbar-thumb { background: var(--border); border-radius: 2px; }
</style>
</head>
<body>

<!-- ===== TOP BAR ===== -->
<div class="topbar">
  <div class="topbar-title">&#9632; Visual Inspection System</div>
  <div class="topbar-tag"><span class="live-dot"></span>ESP32-CAM &bull; WiFi Connected</div>
</div>

<!-- ===== MAIN GRID ===== -->
<div class="main">

  <!-- STATUS BAR -->
  <div class="status-bar">
    <span class="status-label">Status</span>
    <span class="verdict idle" id="verdict">WAITING</span>

    <div class="divider"></div>

    <div class="meta-item">
      <span class="meta-key">Diff pixels</span>
      <span class="meta-val" id="diff-count">---</span>
    </div>

    <div class="divider"></div>

    <div class="meta-item">
      <span class="meta-key">Threshold</span>
      <span class="meta-val" id="threshold-val">1000</span>
    </div>

    <div class="divider"></div>

    <div class="diff-bar-wrap">
      <div style="display:flex;justify-content:space-between">
        <span class="meta-key">Diff level</span>
        <span class="meta-key" id="diff-pct">0%</span>
      </div>
      <div class="diff-bar-track">
        <div class="diff-bar-fill" id="diff-bar" style="width:0%"></div>
      </div>
    </div>

    <div class="divider"></div>

    <div class="meta-item">
      <span class="meta-key">Log</span>
      <span class="meta-val" id="log-inline" style="font-size:12px;color:var(--muted)">System ready</span>
    </div>
  </div>

  <!-- ===== IMAGES PANEL ===== -->
  <div class="images-panel">

    <!-- Reference image -->
    <div class="img-card">
      <div class="img-card-header">
        <span class="img-card-title">Reference</span>
        <span class="img-badge ref">GOOD PART</span>
      </div>
      <div class="img-wrap" id="ref-wrap">
        <div class="img-placeholder">No reference captured<br><small>Press Capture Reference</small></div>
      </div>
    </div>

    <!-- Test image -->
    <div class="img-card">
      <div class="img-card-header">
        <span class="img-card-title">Test</span>
        <span class="img-badge test">INSPECT PART</span>
      </div>
      <div class="img-wrap" id="test-wrap">
        <div class="img-placeholder">No test run yet<br><small>Press Run Test</small></div>
      </div>
    </div>

    <!-- Defect highlight image -->
    <div class="img-card">
      <div class="img-card-header">
        <span class="img-card-title">Defect Highlight</span>
        <span class="img-badge test">ROI BOX</span>
      </div>
      <div class="img-wrap" id="diff-wrap">
        <div class="img-placeholder">No defect map yet<br><small>Run Test to highlight changes</small></div>
      </div>
    </div>

  </div>

  <!-- ===== SIDEBAR ===== -->
  <div class="sidebar">

    <!-- Controls -->
    <div class="card">
      <div class="card-header">Controls</div>
      <div class="card-body">
        <button class="btn btn-ref" id="btn-ref" onclick="triggerAction('/capture','btn-ref','btn-test')">
          &#8857; Capture Reference
        </button>
        <button class="btn btn-test" id="btn-test" onclick="triggerAction('/test','btn-ref','btn-test')">
          &#9654; Run Test
        </button>
      </div>
    </div>

    <!-- Parameters -->
    <div class="card">
      <div class="card-header">Parameters</div>
      <div class="card-body" style="padding:10px 14px">
        <div class="param-row">
          <span class="param-key">ROI size</span>
          <span class="param-val">100 × 100 px</span>
        </div>
        <div class="param-row">
          <span class="param-key">Pixel threshold</span>
          <span class="param-val">60 grey levels</span>
        </div>
        <div class="param-row">
          <span class="param-key">Change threshold</span>
          <span class="param-val">1000 px</span>
        </div>
        <div class="param-row">
          <span class="param-key">Ref frames avg</span>
          <span class="param-val">5</span>
        </div>
        <div class="param-row">
          <span class="param-key">Test frames avg</span>
          <span class="param-val">3</span>
        </div>
        <div class="param-row">
          <span class="param-key">Frame size</span>
          <span class="param-val">QQVGA 160×120</span>
        </div>
        <div class="param-row">
          <span class="param-key">Algorithm</span>
          <span class="param-val">Adaptive Pixel Differencing</span>
        </div>
      </div>
    </div>

    <!-- Log -->
    <div class="card" style="flex:1">
      <div class="card-header">Event log</div>
      <div class="card-body" style="padding:8px 14px">
        <div class="log-box" id="log-box">
          <div class="log-line"><span class="log-time">--:--:--</span>System ready</div>
        </div>
        <div class="cloud-status">
          <div><span class="cloud-label">Cloud</span> <span id="cloud-status-text">Cloud upload idle</span></div>
          <div id="cloud-link-row" style="display:none">
            <span class="cloud-label">Event</span>
            <a id="cloud-link" href="#" target="_blank" rel="noopener noreferrer" style="color:var(--accent)">Open stored event</a>
          </div>
        </div>
      </div>
    </div>

  </div>
</div>

<script>
// ---- Constants ----
const MAX_DIFF   = 10000;   // ROI_SIZE * ROI_SIZE (worst case all pixels differ)
const THRESHOLD  = 1000;
const POLL_MS    = 1800;    // status poll interval (ms)
const IMG_MS     = 3500;    // image refresh interval (ms)

// ---- State ----
let refLoaded  = false;
let testLoaded = false;
let diffLoaded = false;
let latestStatus = { ref_ready: false, result: '', threshold: THRESHOLD };

// ---- Logging ----
function addLog(msg) {
  const box   = document.getElementById('log-box');
  const now   = new Date();
  const ts    = now.toTimeString().slice(0,8);
  const line  = document.createElement('div');
  line.className = 'log-line';
  line.innerHTML = `<span class="log-time">${ts}</span>${msg}`;
  box.appendChild(line);
  box.scrollTop = box.scrollHeight;
}

// ---- Status polling ----
function pollStatus() {
  return fetch('/status')
    .then(r => r.json())
    .then(d => {
      latestStatus = d;
      const el      = document.getElementById('verdict');
      const raw     = d.result || '';
      const diff    = parseInt(d.diff) || 0;
      const threshold = parseInt(d.threshold) || 1000;
      const pct = Math.min(
        100,
        Math.round(diff / threshold * 100)
      );
      const barFill = document.getElementById('diff-bar');
      const barPct  = document.getElementById('diff-pct');
      const btns = ['btn-ref', 'btn-test'];
      btns.forEach(id => {
        const b = document.getElementById(id);
        if (!b) return;
        b.disabled = !!d.busy;
        b.style.opacity = d.busy ? '0.5' : '';
      });

      // Verdict display
      document.getElementById('diff-count').textContent = diff;
      document.getElementById('threshold-val').textContent =
        d.threshold || '1000';
      document.getElementById('log-inline').textContent = d.log || '';
      document.getElementById('cloud-status-text').textContent = d.upload || 'Cloud upload idle';
      barFill.style.width = pct + '%';
      barPct.textContent  = pct + '%';

      const cloudRow = document.getElementById('cloud-link-row');
      const cloudLink = document.getElementById('cloud-link');
      if (d.event_url) {
        cloudLink.href = d.event_url;
        cloudRow.style.display = 'block';
      } else {
        cloudLink.href = '#';
        cloudRow.style.display = 'none';
      }

      if (raw.includes('DEFECT')) {
        el.textContent = 'DEFECT DETECTED';
        el.className   = 'verdict fail';
        barFill.style.background = 'var(--fail)';
      } else if (raw.includes('OK')) {
        el.textContent = 'OK — PASS';
        el.className   = 'verdict ok';
        barFill.style.background = diff > threshold * 0.6 ? 'var(--warn)' : 'var(--pass)';
      } else if (raw.includes('Reference')) {
        el.textContent = 'REFERENCE SET';
        el.className   = 'verdict idle';
        barFill.style.background = 'var(--accent)';
      } else {
        el.textContent = raw.toUpperCase() || 'WAITING';
        el.className   = 'verdict idle';
      }
    })
    .catch(() => {
      document.getElementById('log-inline').textContent = 'Connection lost...';
      document.getElementById('verdict').textContent = 'OFFLINE';
      document.getElementById('verdict').className = 'verdict fail';
    });
}

// ---- Image refresh ----
function refreshImages() {
  const ts = Date.now();

  if (latestStatus.ref_ready && !refLoaded) {
    const refImg = new Image();
    refImg.onload = () => {
      if (!refLoaded) { addLog('Reference image loaded'); refLoaded = true; }
      const wrap = document.getElementById('ref-wrap');
      wrap.innerHTML = '';
      wrap.appendChild(refImg);
    };
    refImg.src = '/ref.jpg?t=' + ts;
  }

  const resultText = latestStatus.result || '';
  const hasDefect = resultText.includes('DEFECT');
  const hasOk = resultText.includes('OK');
  const shouldRefreshTestImage =
    latestStatus.ref_ready &&
    (testLoaded || hasDefect || hasOk);

  if (shouldRefreshTestImage) {
    const testImg = new Image();
    testImg.onload = () => {
      if (!testLoaded) { addLog('Test image loaded'); testLoaded = true; }
      const wrap = document.getElementById('test-wrap');
      wrap.innerHTML = '';
      wrap.appendChild(testImg);
    };
    testImg.src = '/test.jpg?t=' + ts;
  }

  if (latestStatus.ref_ready && hasDefect) {
    const diffImg = new Image();
    diffImg.onload = () => {
      if (!diffLoaded) { addLog('Defect highlight image loaded'); diffLoaded = true; }
      const wrap = document.getElementById('diff-wrap');
      wrap.innerHTML = '';
      wrap.appendChild(diffImg);
    };
    diffImg.src = '/diff.jpg?t=' + ts;
  } else if (hasOk) {
    const wrap = document.getElementById('diff-wrap');
    wrap.innerHTML = '<div class="img-placeholder">No defect detected</div>';
    diffLoaded = false;
  }
}

// ---- Action buttons ----
function triggerAction(url, ...btnIds) {
  btnIds.forEach(id => {
    const b = document.getElementById(id);
    if (b) { b.disabled = true; b.style.opacity = '0.5'; }
  });

  if (url === '/capture') {
    refLoaded = false;
    latestStatus.ref_ready = false;
    const wrap = document.getElementById('ref-wrap');
    wrap.innerHTML = '<div class="img-placeholder">Capturing reference...</div>';
  } else if (url === '/test') {
    testLoaded = false;
    diffLoaded = false;
  }

  fetch(url).then(() => {
    addLog(url === '/capture' ? 'Reference capture triggered' : 'Test run triggered');
    pollStatus().then(refreshImages);
  }).catch(() => addLog('Request failed — check connection'));
  return false;
}

// ---- Start polling ----
setInterval(pollStatus,    POLL_MS);
setInterval(refreshImages, IMG_MS);

// Initial call
pollStatus();
setTimeout(refreshImages, 500);

addLog('Dashboard loaded — waiting for commands');
</script>
</body>
</html>
)rawhtml";
