#pragma once
#include <pgmspace.h>

const char WEB_UI_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="UTF-8" />
<meta name="viewport" content="width=device-width,initial-scale=1" />
<title>ESP32 墨水屏桌面摆件控制台</title>
<style>
  :root {
    --bg: #0b1120; --card: #131c31; --card2: #0f172a; --border: #26324d;
    --text: #f1f5f9; --muted: #94a3b8; --accent: #38bdf8; --ok: #10b981; --danger: #ef4444;
  }
  * { box-sizing: border-box; }
  body {
    margin: 0; padding: 14px; font-family: system-ui, -apple-system, "PingFang SC", "Microsoft YaHei", sans-serif;
    background: var(--bg); color: var(--text); max-width: 820px; margin-inline: auto; line-height: 1.45;
  }
  header { display: flex; align-items: center; justify-content: space-between; gap: 10px; flex-wrap: wrap; margin-bottom: 12px; }
  h1 { font-size: 1.2rem; margin: 0; letter-spacing: .3px; }
  .badge { font-size: .78rem; padding: 4px 10px; border-radius: 999px; background: #0c4a6e; color: var(--accent); font-weight: 600; }
  .card { background: var(--card); border: 1px solid var(--border); border-radius: 14px; padding: 14px; margin-bottom: 12px; }
  .card h2 { font-size: .95rem; margin: 0 0 10px; color: var(--accent); display: flex; justify-content: space-between; align-items: center; }
  .row { display: flex; gap: 8px; flex-wrap: wrap; align-items: center; margin-bottom: 8px; }
  .row:last-child { margin-bottom: 0; }
  label { font-size: .84rem; color: var(--muted); display: inline-flex; align-items: center; gap: 5px; }
  input[type=text], input[type=password], input[type=number], input[type=time], select {
    background: var(--card2); color: var(--text); border: 1px solid var(--border);
    border-radius: 8px; padding: 7px 10px; font-size: .88rem; min-width: 90px;
  }
  input[type=text].grow { flex: 1; min-width: 160px; }
  button {
    background: #0284c7; color: #fff; border: none; border-radius: 8px;
    padding: 7px 12px; font-size: .84rem; cursor: pointer; font-weight: 600; transition: opacity .15s;
  }
  button:hover { opacity: .9; }
  button.sec { background: #26324d; color: #e2e8f0; }
  button.active { background: var(--ok); }
  button.warn { background: #b45309; }
  button.del { background: #991b1b; padding: 5px 9px; font-size: .78rem; }
  .preview-box {
    display: flex; flex-direction: column; align-items: center; gap: 8px;
    background: #070b14; border: 1px solid var(--border); border-radius: 10px; padding: 12px;
  }
  canvas#epdPrev {
    width: 100%; max-width: 592px; aspect-ratio: 296 / 128;
    image-rendering: pixelated; border: 3px solid #334155; border-radius: 4px; background: #fff;
  }
  .meta-grid {
    display: grid; grid-template-columns: repeat(auto-fit, minmax(145px, 1fr)); gap: 8px; width: 100%;
    font-size: .82rem; color: var(--muted);
  }
  .meta-item { background: var(--card2); border: 1px solid var(--border); border-radius: 8px; padding: 6px 10px; }
  .meta-item b { color: var(--text); display: block; font-size: .9rem; }
  .list { display: flex; flex-direction: column; gap: 6px; margin-bottom: 8px; }
  .list-item {
    display: flex; align-items: center; justify-content: space-between; gap: 8px;
    background: var(--card2); border: 1px solid var(--border); border-radius: 8px; padding: 7px 10px; font-size: .86rem;
  }
  .list-item.done span.txt { text-decoration: line-through; color: var(--muted); }
  .pills { display: flex; flex-wrap: wrap; gap: 6px; margin-bottom: 8px; }
  .pill {
    background: var(--card2); border: 1px solid var(--border); color: var(--text);
    border-radius: 999px; padding: 4px 10px; font-size: .78rem; cursor: pointer;
  }
  .pill:hover { border-color: var(--accent); color: var(--accent); }
  .toast {
    position: fixed; bottom: 16px; right: 16px; background: var(--ok); color: #fff;
    padding: 8px 14px; border-radius: 8px; font-size: .85rem; opacity: 0; transition: opacity .2s; pointer-events: none; z-index: 99;
  }
  .toast.show { opacity: 1; }
  progress { width: 100%; height: 10px; }
</style>
</head>
<body>
  <header>
    <h1>ESP32 墨水屏桌面摆件</h1>
    <span class="badge" id="netBadge">连接中...</span>
  </header>

  <div class="card">
    <h2>
      <span>实时屏幕预览 (296×128)</span>
      <button class="sec" onclick="refreshPreview()">刷新画面</button>
    </h2>
    <div class="preview-box">
      <canvas id="epdPrev" width="296" height="128"></canvas>
      <div class="meta-grid" id="metaGrid"></div>
    </div>
    <div class="row" style="margin-top:10px;">
      <button id="p0" onclick="setPage(0)">天气时钟</button>
      <button id="p1" onclick="setPage(1)">极简看板</button>
      <button id="p2" onclick="setPage(2)">番茄专注</button>
      <button id="p3" onclick="setPage(3)">待办清单</button>
      <button id="p4" onclick="setPage(4)">图文相框</button>
      <button id="p5" onclick="setPage(5)">木鱼·闹钟</button>
      <button id="p6" onclick="setPage(6)">系统诊断</button>
    </div>
    <div class="row">
      <button class="sec" onclick="doAction('full_refresh')">全刷去残影</button>
      <button id="btnTheme" class="sec" onclick="toggleTheme()">白底/黑底切换</button>
      <button id="btnRot" class="sec" onclick="toggleRot()">旋转 180°</button>
      <button class="sec" onclick="doAction('beep')">蜂鸣器测试</button>
      <button class="sec" onclick="doAction('sync_weather')">立即同步天气</button>
      <button class="warn" onclick="if(confirm('确定重启摆件？')) doAction('reboot')">重启</button>
    </div>
  </div>

  <div class="card">
    <h2>桌面标语 &amp; 系统设置</h2>
    <div class="row">
      <label>顶部角标</label>
      <input type="text" id="deskBadge" maxlength="24" style="width:140px;" />
      <label>底部状态标语</label>
      <input type="text" class="grow" id="deskMotto" maxlength="48" placeholder="例如: 保持专注 · 稳步向前" />
    </div>
    <div class="row">
      <label><input type="checkbox" id="rotate180" /> 屏幕旋转 180°</label>
      <label><input type="checkbox" id="invertTheme" /> 黑底白字</label>
      <label><input type="checkbox" id="use24h" /> 24小时制</label>
      <label><input type="checkbox" id="buzzerEnabled" /> 蜂鸣器音效</label>
      <label><input type="checkbox" id="hourlyChime" /> 整点报时</label>
      <label><input type="checkbox" id="quietNight" /> 夜间免打扰</label>
      <input type="number" id="quietStartHour" min="0" max="23" style="width:62px;" />
      <label>时 ~</label>
      <input type="number" id="quietEndHour" min="0" max="23" style="width:62px;" />
      <label>时</label>
    </div>
    <div class="row">
      <label>自动全刷间隔(次)</label>
      <input type="number" id="fullRefreshEvery" min="0" max="100" style="width:72px;" />
      <button onclick="saveConfig()">保存设置</button>
    </div>
  </div>

  <div class="card">
    <h2>城市与天气设置</h2>
    <div class="pills">
      <span class="pill" onclick="pickCity('西安','34.3416','108.9398','101110101')">西安</span>
      <span class="pill" onclick="pickCity('北京','39.9042','116.4074','101010100')">北京</span>
      <span class="pill" onclick="pickCity('上海','31.2304','121.4737','101020100')">上海</span>
      <span class="pill" onclick="pickCity('深圳','22.5431','114.0579','101280601')">深圳</span>
      <span class="pill" onclick="pickCity('杭州','30.2741','120.1551','101210101')">杭州</span>
      <span class="pill" onclick="pickCity('成都','30.5728','104.0668','101270101')">成都</span>
      <span class="pill" onclick="pickCity('南京','32.0603','118.7969','101190101')">南京</span>
      <span class="pill" onclick="pickCity('武汉','30.5928','114.3055','101200101')">武汉</span>
    </div>
    <div class="row">
      <label>城市</label><input type="text" id="cityName" style="width:90px;" />
      <label>纬度</label><input type="text" id="cityLat" style="width:95px;" />
      <label>经度</label><input type="text" id="cityLon" style="width:95px;" />
      <label>国内码</label><input type="text" id="cnCityCode" style="width:105px;" />
      <button onclick="saveConfig(true)">保存并刷新天气</button>
    </div>
  </div>

  <div class="card">
    <h2>番茄专注 &amp; 闹钟管理</h2>
    <div class="row">
      <label>专注(分)</label><input type="number" id="pomoFocusMin" min="5" max="90" style="width:70px;" />
      <label>休息(分)</label><input type="number" id="pomoBreakMin" min="1" max="30" style="width:70px;" />
      <button onclick="pomoCmd('start')">开始</button>
      <button class="sec" onclick="pomoCmd('pause')">暂停</button>
      <button class="sec" onclick="pomoCmd('reset')">重置</button>
      <button class="sec" onclick="saveConfig()">保存时长</button>
    </div>
    <div class="list" id="alarmList" style="margin-top:8px;"></div>
    <div class="row"><button onclick="saveAlarms()">保存闹钟配置</button></div>
  </div>

  <div class="card">
    <h2>桌面待办清单 (最多 8 条)</h2>
    <div class="list" id="todoList"></div>
    <div class="row">
      <input type="text" class="grow" id="newTodoText" maxlength="40" placeholder="输入新的待办事项..." />
      <button onclick="addTodo()">添加待办</button>
      <button class="sec" onclick="clearDoneTodos()">清除已完成</button>
    </div>
  </div>

  <div class="card">
    <h2>图文相框推送 (自动缩放 + Floyd-Steinberg 黑白抖动)</h2>
    <div class="row">
      <input type="file" id="imgFile" accept="image/*" onchange="processUploadImg()" />
      <label><input type="checkbox" id="ditherChk" checked onchange="processUploadImg()" /> 抖动处理</label>
      <label>阈值 <input type="range" id="threshRange" min="40" max="215" value="128" oninput="processUploadImg()" /></label>
      <label><input type="checkbox" id="imgInvert" onchange="processUploadImg()" /> 反色</label>
    </div>
    <div class="row">
      <canvas id="imgOut" width="296" height="128" style="border:2px solid var(--border);background:#fff;max-width:100%;image-rendering:pixelated;"></canvas>
      <button onclick="pushImage()">推送到墨水屏并切换相框</button>
    </div>
  </div>

  <div class="card">
    <h2>多 Wi-Fi 自动配网 (最多 8 个 2.4GHz)</h2>
    <div class="list" id="wifiList"></div>
    <div class="row">
      <button class="sec" onclick="scanWifi()">扫描附近 Wi-Fi</button>
      <button class="sec" onclick="reconnectBest()">重连最佳信号</button>
    </div>
    <div class="pills" id="scanResults"></div>
    <div class="row">
      <input type="text" class="grow" id="wifiSsid" placeholder="输入或点选 SSID" />
      <input type="password" class="grow" id="wifiPass" placeholder="密码 (开放网络留空)" />
    </div>
    <div class="row">
      <button class="sec" onclick="addWifi(false)">仅保存</button>
      <button onclick="addWifi(true)">保存并连接</button>
    </div>
  </div>

  <div class="card">
    <h2>无线 OTA 固件升级 (无需短接 IO0)</h2>
    <div class="row">
      <input type="file" id="otaFile" accept=".bin" />
      <button class="warn" onclick="uploadOta()">上传 firmware.bin 并升级</button>
    </div>
    <progress id="otaProg" value="0" max="100" style="display:none;"></progress>
    <div id="otaMsg" style="font-size:.82rem;color:var(--muted);"></div>
  </div>

  <div class="toast" id="toast">已保存</div>

<script>
let stateData = null;
let loadedImg = null;
let ditherBytes = new Uint8Array(4736);

function toast(msg, isErr = false) {
  const el = document.getElementById('toast');
  el.innerText = msg;
  el.style.background = isErr ? '#dc2626' : '#10b981';
  el.classList.add('show');
  setTimeout(() => el.classList.remove('show'), 2200);
}

async function apiJson(url, body = null) {
  const opt = body ? { method: 'POST', headers: {'Content-Type':'application/json'}, body: JSON.stringify(body) } : {};
  const r = await fetch(url, opt);
  const d = await r.json();
  if (!r.ok) throw new Error(d.error || '请求失败');
  return d;
}

async function refreshPreview() {
  try {
    const r = await fetch('/api/screen.bin?t=' + Date.now());
    const buf = new Uint8Array(await r.arrayBuffer());
    if (buf.length !== 4736) return;
    const cv = document.getElementById('epdPrev');
    const ctx = cv.getContext('2d');
    const img = ctx.createImageData(296, 128);
    const inv = stateData && stateData.invertTheme;
    for (let y = 0; y < 128; y++) {
      for (let x = 0; x < 296; x++) {
        const bit = (buf[y * 37 + (x >> 3)] >> (7 - (x & 7))) & 1;
        const isBlack = inv ? !bit : !!bit;
        const v = isBlack ? 18 : 246;
        const p = (y * 296 + x) * 4;
        img.data[p] = v; img.data[p+1] = v; img.data[p+2] = v; img.data[p+3] = 255;
      }
    }
    ctx.putImageData(img, 0, 0);
  } catch (e) {}
}

async function fetchStatus() {
  try {
    const d = await apiJson('/api/status');
    stateData = d;
    document.getElementById('netBadge').innerText = d.apMode ? `AP ${d.ip}` : `${d.ssid} (${d.ip})`;
    for (let i = 0; i < 7; i++) {
      const b = document.getElementById('p' + i);
      if (b) b.classList.toggle('active', i === d.page);
    }
    document.getElementById('btnRot').classList.toggle('active', !!d.rotate180);
    document.getElementById('btnTheme').classList.toggle('active', !!d.invertTheme);
    const mg = document.getElementById('metaGrid');
    const ind = d.ahtReady ? `${d.indoorTemp.toFixed(1)}°C / ${d.indoorHum.toFixed(0)}%` : '未检测到';
    const outW = d.weatherValid ? `${d.weatherTemp.toFixed(1)}°C ${d.weatherLabel}` : '获取中/离线';
    const pwr = `${d.batMv}mV (${d.batPct}%) ${d.charging ? '充电中' : (d.usbPlugged ? 'USB' : '电池')}`;
    mg.innerHTML =
      `<div class="meta-item"><span>时间 / 同步</span><b>${d.time} (${d.ntpSynced?'已同步':'未同步'})</b></div>` +
      `<div class="meta-item"><span>室内 AHT20</span><b>${ind}</b></div>` +
      `<div class="meta-item"><span>${d.cityName} 天气</span><b>${outW}</b></div>` +
      `<div class="meta-item"><span>电源状态</span><b>${pwr}</b></div>`;

    if (document.activeElement.tagName !== 'INPUT') {
      document.getElementById('deskBadge').value = d.deskBadge || '';
      document.getElementById('deskMotto').value = d.deskMotto || '';
      document.getElementById('rotate180').checked = d.rotate180;
      document.getElementById('invertTheme').checked = d.invertTheme;
      document.getElementById('use24h').checked = d.use24h;
      document.getElementById('buzzerEnabled').checked = d.buzzerEnabled;
      document.getElementById('hourlyChime').checked = d.hourlyChime;
      document.getElementById('quietNight').checked = d.quietNight;
      document.getElementById('quietStartHour').value = d.quietStartHour;
      document.getElementById('quietEndHour').value = d.quietEndHour;
      document.getElementById('fullRefreshEvery').value = d.fullRefreshEvery;
      document.getElementById('cityName').value = d.cityName;
      document.getElementById('cityLat').value = d.cityLat;
      document.getElementById('cityLon').value = d.cityLon;
      document.getElementById('cnCityCode').value = d.cnCityCode;
      document.getElementById('pomoFocusMin').value = d.pomoFocusMin;
      document.getElementById('pomoBreakMin').value = d.pomoBreakMin;
    }
    refreshPreview();
  } catch (e) {}
}

async function setPage(p) {
  await apiJson('/api/config', { page: p });
  toast('已切换页面');
  fetchStatus();
}

async function doAction(act) {
  await apiJson('/api/action', { action: act });
  toast('已执行');
  setTimeout(fetchStatus, 500);
}

async function toggleTheme() {
  if (!stateData) return;
  await apiJson('/api/config', { invertTheme: !stateData.invertTheme });
  toast('已切换主题');
  setTimeout(fetchStatus, 400);
}

async function toggleRot() {
  if (!stateData) return;
  await apiJson('/api/config', { rotate180: !stateData.rotate180 });
  toast('已旋转屏幕');
  setTimeout(fetchStatus, 400);
}

function pickCity(n, lat, lon, code) {
  document.getElementById('cityName').value = n;
  document.getElementById('cityLat').value = lat;
  document.getElementById('cityLon').value = lon;
  document.getElementById('cnCityCode').value = code;
}

async function saveConfig(syncWeather = false) {
  await apiJson('/api/config', {
    deskBadge: document.getElementById('deskBadge').value,
    deskMotto: document.getElementById('deskMotto').value,
    rotate180: document.getElementById('rotate180').checked,
    invertTheme: document.getElementById('invertTheme').checked,
    use24h: document.getElementById('use24h').checked,
    buzzerEnabled: document.getElementById('buzzerEnabled').checked,
    hourlyChime: document.getElementById('hourlyChime').checked,
    quietNight: document.getElementById('quietNight').checked,
    quietStartHour: Number(document.getElementById('quietStartHour').value),
    quietEndHour: Number(document.getElementById('quietEndHour').value),
    fullRefreshEvery: Number(document.getElementById('fullRefreshEvery').value),
    cityName: document.getElementById('cityName').value,
    cityLat: document.getElementById('cityLat').value,
    cityLon: document.getElementById('cityLon').value,
    cnCityCode: document.getElementById('cnCityCode').value,
    pomoFocusMin: Number(document.getElementById('pomoFocusMin').value),
    pomoBreakMin: Number(document.getElementById('pomoBreakMin').value)
  });
  if (syncWeather) await apiJson('/api/action', { action: 'sync_weather' });
  toast('设置已保存');
  setTimeout(fetchStatus, 500);
}

async function pomoCmd(cmd) {
  await apiJson('/api/pomodoro', { cmd });
  toast('番茄钟已更新');
  setTimeout(fetchStatus, 400);
}

async function loadTodos() {
  const d = await apiJson('/api/todos');
  const box = document.getElementById('todoList');
  box.innerHTML = '';
  if (!d.items.length) {
    box.innerHTML = '<div style="font-size:.82rem;color:var(--muted);">暂无待办事项</div>';
    return;
  }
  d.items.forEach((it, idx) => {
    const row = document.createElement('div');
    row.className = 'list-item' + (it.done ? ' done' : '');
    const left = document.createElement('label');
    left.style.color = 'var(--text)';
    const cb = document.createElement('input');
    cb.type = 'checkbox'; cb.checked = it.done;
    cb.onchange = () => toggleTodo(idx);
    const sp = document.createElement('span');
    sp.className = 'txt'; sp.textContent = it.text;
    left.appendChild(cb); left.appendChild(sp);
    const del = document.createElement('button');
    del.className = 'del'; del.innerText = '删除';
    del.onclick = () => deleteTodo(idx);
    row.appendChild(left); row.appendChild(del);
    box.appendChild(row);
  });
}

async function addTodo() {
  const inp = document.getElementById('newTodoText');
  const text = inp.value.trim();
  if (!text) return;
  await apiJson('/api/todos', { op: 'add', text });
  inp.value = '';
  toast('已添加待办');
  loadTodos();
  setTimeout(refreshPreview, 400);
}
async function toggleTodo(idx) {
  await apiJson('/api/todos', { op: 'toggle', idx });
  loadTodos();
  setTimeout(refreshPreview, 400);
}
async function deleteTodo(idx) {
  await apiJson('/api/todos', { op: 'del', idx });
  loadTodos();
  setTimeout(refreshPreview, 400);
}
async function clearDoneTodos() {
  await apiJson('/api/todos', { op: 'clear_done' });
  loadTodos();
  setTimeout(refreshPreview, 400);
}

async function loadAlarms() {
  const d = await apiJson('/api/alarms');
  const box = document.getElementById('alarmList');
  box.innerHTML = '';
  d.alarms.forEach((a, i) => {
    const row = document.createElement('div');
    row.className = 'list-item';
    const hh = String(a.hour).padStart(2, '0'), mm = String(a.minute).padStart(2, '0');
    row.innerHTML = `<label><input type="checkbox" id="ae${i}" ${a.enabled?'checked':''}/> 闹钟${i+1}</label>` +
      `<input type="time" id="at${i}" value="${hh}:${mm}"/>` +
      `<input type="text" id="al${i}" maxlength="12" value="${a.label}" style="width:110px;"/>`;
    box.appendChild(row);
  });
}

async function saveAlarms() {
  const arr = [];
  for (let i = 0; i < 3; i++) {
    const t = document.getElementById('at' + i).value.split(':');
    arr.push({
      enabled: document.getElementById('ae' + i).checked,
      hour: Number(t[0] || 8),
      minute: Number(t[1] || 0),
      label: document.getElementById('al' + i).value || '闹钟'
    });
  }
  await apiJson('/api/alarms', { alarms: arr });
  toast('闹钟已保存');
  setTimeout(fetchStatus, 400);
}

function processUploadImg() {
  const f = document.getElementById('imgFile').files[0];
  if (f && (!loadedImg || loadedImg._file !== f)) {
    const img = new Image();
    img.onload = () => { loadedImg = img; loadedImg._file = f; renderDither(); };
    img.src = URL.createObjectURL(f);
    return;
  }
  if (loadedImg) renderDither();
}

function renderDither() {
  const cv = document.getElementById('imgOut');
  const ctx = cv.getContext('2d');
  ctx.fillStyle = '#fff';
  ctx.fillRect(0, 0, 296, 128);
  const scale = Math.max(296 / loadedImg.width, 128 / loadedImg.height);
  const w = loadedImg.width * scale, h = loadedImg.height * scale;
  ctx.drawImage(loadedImg, (296 - w)/2, (128 - h)/2, w, h);

  const im = ctx.getImageData(0, 0, 296, 128);
  const gray = new Float32Array(296 * 128);
  for (let i = 0; i < 296 * 128; i++) {
    gray[i] = 0.299 * im.data[i*4] + 0.587 * im.data[i*4+1] + 0.114 * im.data[i*4+2];
  }
  const useDither = document.getElementById('ditherChk').checked;
  const th = Number(document.getElementById('threshRange').value);
  const inv = document.getElementById('imgInvert').checked;
  ditherBytes.fill(0);

  for (let y = 0; y < 128; y++) {
    for (let x = 0; x < 296; x++) {
      const idx = y * 296 + x;
      const old = gray[idx];
      const nw = old < th ? 0 : 255;
      if (useDither) {
        const err = old - nw;
        if (x + 1 < 296) gray[idx + 1] += err * 7 / 16;
        if (y + 1 < 128) {
          if (x > 0) gray[idx + 296 - 1] += err * 3 / 16;
          gray[idx + 296] += err * 5 / 16;
          if (x + 1 < 296) gray[idx + 296 + 1] += err * 1 / 16;
        }
      }
      const ink = inv ? (nw === 255) : (nw === 0);
      const pv = ink ? 0 : 255;
      im.data[idx*4] = pv; im.data[idx*4+1] = pv; im.data[idx*4+2] = pv; im.data[idx*4+3] = 255;
      if (ink) ditherBytes[y * 37 + (x >> 3)] |= (1 << (7 - (x & 7)));
    }
  }
  ctx.putImageData(im, 0, 0);
}

async function pushImage() {
  if (!loadedImg) return toast('请先选择图片', true);
  let hex = '';
  for (let i = 0; i < ditherBytes.length; i++) hex += ditherBytes[i].toString(16).padStart(2, '0');
  await apiJson('/api/image', { hex });
  toast('图片已推送至相框');
  setTimeout(fetchStatus, 500);
}

async function fetchWifiList() {
  const d = await apiJson('/api/wifi/list');
  const box = document.getElementById('wifiList');
  box.innerHTML = '';
  if (!d.networks.length) {
    box.innerHTML = '<div style="font-size:.82rem;color:var(--muted);">暂未保存 Wi-Fi</div>';
    return;
  }
  d.networks.forEach(n => {
    const row = document.createElement('div');
    row.className = 'list-item';
    const act = (stateData && !stateData.apMode && stateData.ssid === n.ssid);
    row.innerHTML = `<span style="color:${act?'#10b981':'var(--text)'}">${n.ssid}${act?' [已连]':''}</span>`;
    const del = document.createElement('button');
    del.className = 'del'; del.innerText = '删除';
    del.onclick = async () => { await apiJson('/api/wifi/delete', { ssid: n.ssid }); fetchWifiList(); };
    row.appendChild(del); box.appendChild(row);
  });
}

async function scanWifi() {
  const box = document.getElementById('scanResults');
  box.innerHTML = '<span style="font-size:.82rem;color:var(--muted);">扫描中...</span>';
  const d = await apiJson('/api/wifi/scan');
  box.innerHTML = '';
  d.results.forEach(net => {
    const p = document.createElement('span');
    p.className = 'pill';
    p.textContent = `${net.ssid} (${net.rssi}dBm)`;
    p.onclick = () => { document.getElementById('wifiSsid').value = net.ssid; };
    box.appendChild(p);
  });
}

async function addWifi(connectNow) {
  const ssid = document.getElementById('wifiSsid').value.trim();
  const pass = document.getElementById('wifiPass').value;
  if (!ssid) return toast('请输入 SSID', true);
  await apiJson('/api/wifi/add', { ssid, pass, connectNow });
  document.getElementById('wifiPass').value = '';
  toast(connectNow ? '正在连接...' : '已保存');
  fetchWifiList();
}

async function reconnectBest() {
  await apiJson('/api/wifi/connect', {});
  toast('正在重扫连接...');
}

function uploadOta() {
  const f = document.getElementById('otaFile').files[0];
  if (!f) return toast('请先选择 firmware.bin', true);
  const prog = document.getElementById('otaProg');
  const msg = document.getElementById('otaMsg');
  prog.style.display = 'block';
  const xhr = new XMLHttpRequest();
  xhr.open('POST', '/api/ota');
  xhr.upload.onprogress = e => {
    if (e.lengthComputable) {
      const pct = Math.round(e.loaded * 100 / e.total);
      prog.value = pct; msg.innerText = `上传中 ${pct}%...`;
    }
  };
  xhr.onload = () => {
    if (xhr.status === 200) {
      msg.innerText = '升级成功，设备即将重启...';
      toast('OTA 升级成功！');
    } else {
      msg.innerText = '升级失败: ' + xhr.responseText;
      toast('OTA 失败', true);
    }
  };
  const fd = new FormData();
  fd.append('firmware', f);
  xhr.send(fd);
}

fetchStatus().then(() => { fetchWifiList(); loadTodos(); loadAlarms(); });
setInterval(fetchStatus, 8000);
</script>
</body>
</html>
)HTML";
