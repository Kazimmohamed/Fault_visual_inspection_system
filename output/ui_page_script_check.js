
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
