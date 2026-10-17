#pragma once
#include <Arduino.h>

const char APP_HTML[] PROGMEM = R"HTML(<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width,initial-scale=1">
  <meta name="theme-color" content="#183f36">
  <title>Smart Dude | Home control</title>
  <link rel="stylesheet" href="/app.css">
  <script src="/app.js" defer></script>
</head>
<body>
<div class="shell">
  <header class="topbar">
    <a class="brand" href="/" aria-label="Smart Dude home"><span class="brand-icon" aria-hidden="true">sd.</span><span>smart dude<span class="brand-caption">A little smarter. A little simpler.</span></span></a>
    <div class="connection"><span id="connection" class="badge">Not connected</span><button id="lock" class="quiet" hidden>Lock</button></div>
  </header>
  <main>
    <section id="login" class="login card">
      <span class="eyebrow">YOUR HOME, AT YOUR FINGERTIPS</span>
      <h1>Welcome home.</h1>
      <p>Simple controls. Familiar routines.<br>Everything runs right here on your device.</p>
      <form id="login-form">
        <label for="access-key">Device access key</label>
        <input id="access-key" type="password" autocomplete="current-password" required maxlength="96" placeholder="Enter your private access key">
        <button id="unlock" class="primary" type="submit">Connect to my device <span aria-hidden="true">&rarr;</span></button>
      </form>
      <p id="login-error" class="error" role="alert"></p>
      <p class="fine-print">Use your trusted home Wi-Fi. Your key stays in this page's memory, not browser storage.</p>
    </section>
    <div id="app" hidden>
      <section class="page-heading"><div><span class="eyebrow">YOUR EVERYDAY, SIMPLIFIED</span><h1>Make yourself at home.</h1><p>Your timer and routines, all in one place.</p></div><span class="local-label">LOCAL DEVICE CONTROL</span></section>
      <div id="offline" class="notice warning" role="alert" hidden>Connection lost. Values may be out of date and controls are paused. The device keeps running independently.</div>
      <div id="message" class="notice" role="status" hidden></div>
      <div id="event-notice" class="notice" role="status" aria-live="polite" hidden><div class="card-heading"><strong>Device updates</strong><button id="dismiss-events" class="quiet" type="button">Dismiss</button></div><ul id="event-notifications"></ul></div>
      <div id="health-warning" class="notice warning" role="alert" hidden></div>
      <div class="dashboard">
        <section class="timer-card card">
          <div class="card-heading"><h2>Right now</h2><span id="state" class="badge">Loading</span></div>
          <div class="timer-face"><span id="timer-label" class="eyebrow">READY WHEN YOU ARE</span><div id="countdown" class="countdown">--:--</div><p id="timer-detail">Waiting for device state</p></div>
          <form id="timer-form">
            <fieldset id="timer-fields" disabled>
              <label for="duration">Run for</label>
              <div class="duration-input"><input id="duration" type="number" min="1" max="120" step="1" value="30" required inputmode="numeric"><span>minutes</span></div>
              <div class="presets" aria-label="Quick durations"><button type="button" data-minutes="15">15 min</button><button type="button" data-minutes="30">30 min</button><button type="button" data-minutes="60">60 min</button><button type="button" data-minutes="120">120 min</button></div>
              <button id="start" type="submit" class="primary wide">Start timer</button>
            </fieldset>
          </form>
          <button id="cancel-timer" class="return-button wide" disabled>Cancel &amp; return home</button>
          <p class="fine-print">Already running? A longer request extends the time remaining. A shorter request leaves it unchanged.</p>
          <p class="fine-print state-note">Status reflects commands, not a position sensor.</p>
        </section>
        <section class="schedule-card card">
          <div class="card-heading"><div><h2>Your routines</h2><p>Daily schedules, saved on the device.</p></div><button id="add-schedule" class="secondary" disabled>+ Add</button></div>
          <div class="up-next"><span class="eyebrow">UP NEXT</span><p id="next-schedule">Waiting for device time</p></div>
          <p id="empty-schedules" class="empty" hidden>No routines yet.<br><span>Add a schedule and let your device take it from here.</span></p>
          <ul id="schedules" class="schedules" aria-label="Daily schedules"></ul>
          <form id="schedule-form" class="editor" hidden>
            <div class="card-heading"><h3 id="editor-title">New routine</h3><button type="button" id="close-editor" class="quiet">Close</button></div>
            <p id="edit-conflict" class="error" role="alert" hidden>Schedules changed on the device. Close and reopen this editor to review the latest version. Your unsaved changes have not been applied.</p>
            <fieldset id="schedule-fields">
              <div class="editor-grid"><div><label for="schedule-time">Device-local time</label><input id="schedule-time" type="time" required></div><div><label for="schedule-duration">Minutes</label><input id="schedule-duration" type="number" min="1" max="120" step="1" value="30" required inputmode="numeric"></div></div>
              <label class="checkbox-label"><input id="schedule-enabled" type="checkbox" checked> Enabled every day</label>
              <button class="primary wide" type="submit">Save routine</button>
            </fieldset>
          </form>
          <p class="fine-print">Up to 32 daily routines. Simultaneous routines use the longest duration. Missed times are not replayed.</p>
        </section>
        <section class="health-card card">
          <div class="card-heading"><h2>A quick check-in</h2><span class="eyebrow">DEVICE HEALTH</span></div>
          <dl class="health-grid">
            <div><dt>Device clock</dt><dd id="device-clock">--</dd></div>
            <div><dt>Last confirmed time sync</dt><dd id="last-sync">--</dd></div>
            <div><dt>Wi-Fi signal</dt><dd id="signal">--</dd></div>
            <div><dt>Local address</dt><dd id="address">--</dd></div>
            <div><dt>Uptime</dt><dd id="uptime">--</dd></div>
            <div><dt>Firmware updates</dt><dd id="ota">--</dd></div>
          </dl>
          <details><summary>Timezone &amp; operating notes</summary><p id="timezone"></p><p>Timers continue if your phone disconnects. Daily routines need a valid device clock. Interrupted timers do not restart after reboot. Power loss returns the mechanism by spring; software cannot verify its position.</p></details>
        </section>
        <section class="health-card card activity-card">
          <details id="activity-widget">
            <summary>Activity history <span id="history-count" class="badge">Loading</span></summary>
            <p class="fine-print">Latest 100 device events, newest first. Stored in RAM and cleared on every device restart. Shared by both phones; no position sensor verification.</p>
            <p id="history-empty" class="fine-print" hidden>No activity recorded yet.</p>
            <ol id="history-list" class="history-list" aria-label="Device activity"></ol>
          </details>
          <p id="history-error" class="error" role="status" hidden></p>
        </section>
      </div>
    </div>
  </main>
  <footer><span>Small device. One less thing to think about.</span><span>Designed for home &middot; No cloud required</span></footer>
</div>
</body>
</html>)HTML";

const char APP_CSS[] PROGMEM = R"CSS(
:root{color-scheme:light;--paper:#f5f4ef;--ink:#233c34;--muted:#68776e;--green:#214f40;--line:#e2e6de;--soft:#edf2e8;--amber:#f0d49a;--radius:24px}
*{box-sizing:border-box}body{margin:0;background:var(--paper);color:var(--ink);font:15px/1.55 system-ui,-apple-system,BlinkMacSystemFont,"Segoe UI",sans-serif}button,input{font:inherit}button{cursor:pointer;min-height:44px;border:1px solid transparent;border-radius:12px;padding:10px 16px;font-weight:650;transition:background .15s,transform .15s}button:active:not(:disabled){transform:translateY(1px)}button:disabled{opacity:.45;cursor:not-allowed}button:focus-visible,input:focus-visible,a:focus-visible,summary:focus-visible{outline:3px solid #bd882b;outline-offset:3px}input{width:100%;min-height:48px;border:1px solid #cbd4c9;border-radius:10px;padding:10px 12px;color:var(--ink);background:#fff}input[type=checkbox]{width:20px;min-height:20px;accent-color:var(--green)}fieldset{margin:0;padding:0;border:0;min-width:0}label{display:block;font-size:13px;font-weight:650;margin-bottom:8px}h1,h2,h3,p{margin-top:0}h1{font-size:clamp(28px,4vw,42px);font-weight:600;letter-spacing:-1.8px;line-height:1.2;margin:10px 0 12px}h2{font-size:20px;font-weight:650;letter-spacing:-.5px;margin-bottom:0}h3{font-size:17px;margin:0}p{color:var(--muted)}[hidden]{display:none!important}.shell{max-width:1120px;margin:auto;padding:0 32px}.topbar{min-height:112px;display:flex;justify-content:space-between;align-items:center;gap:16px;border-bottom:1px solid var(--line)}.brand{display:flex;align-items:center;gap:12px;text-decoration:none;color:var(--ink);font-size:23px;font-weight:750;letter-spacing:-1px}.brand-icon{width:49px;height:49px;background:var(--green);border-radius:16px;color:#fff;text-align:center;line-height:49px;font-size:26px}.brand-caption{display:block;font-size:11px;font-weight:450;letter-spacing:0;color:var(--muted)}.connection{display:flex;align-items:center;gap:8px}.badge{display:inline-flex;align-items:center;gap:7px;background:var(--soft);border-radius:20px;padding:6px 11px;font-size:11px;font-weight:700;letter-spacing:.3px;white-space:nowrap}.badge:before{content:"";width:6px;height:6px;border-radius:50%;background:#90a28d}.badge.online:before{background:#438e5e}.badge.active{background:#f7e9c7}.badge.active:before{background:#b38027}.page-heading{display:flex;justify-content:space-between;align-items:flex-end;padding:42px 0 28px;gap:20px}.page-heading p{margin-bottom:0}.eyebrow{font-size:10px;font-weight:750;letter-spacing:1.6px;color:var(--muted)}.local-label{font-size:10px;letter-spacing:1.3px;color:var(--muted);padding-bottom:5px}.dashboard{display:grid;grid-template-columns:1fr 1.15fr;gap:22px;align-items:start}.card{background:#fff;border:1px solid var(--line);border-radius:var(--radius);padding:28px;box-shadow:0 8px 28px #1b342604}.card-heading{display:flex;justify-content:space-between;align-items:center;gap:12px;margin-bottom:22px}.card-heading p{font-size:12px;margin:5px 0 0}.timer-card{background:linear-gradient(150deg,#fff 50%,#f5f8ef)}.timer-face{text-align:center;padding:32px 8px 24px;margin:12px 0 24px;background:#f0f4e9;border-radius:20px;overflow:hidden}.countdown{font-size:clamp(54px,7vw,76px);font-weight:450;letter-spacing:-4px;font-variant-numeric:tabular-nums;line-height:1.2;margin:8px 0}.timer-face p{font-size:12px;margin:10px 0 0}.duration-input{position:relative}.duration-input input{padding-right:90px;font-size:20px}.duration-input span{position:absolute;right:15px;top:14px;font-size:13px;color:var(--muted)}.presets{display:grid;grid-template-columns:repeat(4,1fr);gap:7px;margin:10px 0 20px}.presets button{padding:8px 2px;background:#fff;border-color:var(--line);color:var(--green);font-size:12px}.presets button:hover{background:var(--soft)}.primary{background:var(--green);color:#fff}.primary:hover:not(:disabled){background:#163b2e}.primary span{margin-left:18px}.secondary{background:var(--soft);color:var(--green);white-space:nowrap}.quiet{background:transparent;color:var(--muted);font-size:12px;padding:8px}.wide{width:100%}.return-button{background:transparent;border-color:#d8dfd5;color:var(--green);margin-top:10px}.fine-print{font-size:11px;line-height:1.7;margin:18px 0 0}.state-note{font-size:10px;padding-top:12px;margin-top:12px;border-top:1px solid var(--line)}.up-next{border-left:3px solid #cba567;background:#faf6ed;border-radius:0 12px 12px 0;padding:13px 16px;margin-bottom:20px}.up-next p{font-size:13px;color:var(--ink);margin:4px 0 0}.schedules{padding:0;margin:0;list-style:none}.schedule-row{display:flex;align-items:center;justify-content:space-between;gap:12px;padding:17px 0;border-bottom:1px solid var(--line)}.schedule-row:first-child{padding-top:5px}.schedule-info{min-width:90px}.schedule-time{display:block;font-size:25px;font-weight:600;letter-spacing:-.7px;font-variant-numeric:tabular-nums}.schedule-meta{display:block;color:var(--muted);font-size:11px}.schedule-row.paused .schedule-time{color:var(--muted)}.row-actions{display:flex;gap:2px;align-items:center}.row-actions button{font-size:11px;padding:8px;min-width:40px}.toggle{background:var(--soft);color:var(--green);min-width:49px!important}.toggle[aria-pressed=false]{background:#f0f0ed;color:var(--muted)}.delete{color:#9b4c3b}.empty{text-align:center;padding:35px 10px;font-size:18px;color:var(--ink)}.empty span{font-size:12px;color:var(--muted)}.editor{background:var(--paper);padding:18px;border-radius:16px;margin-top:20px}.editor .card-heading{margin-bottom:12px}.editor-grid{display:grid;grid-template-columns:1fr 1fr;gap:12px}.checkbox-label{display:flex;align-items:center;gap:10px;margin:15px 0}.health-card{grid-column:1/-1}.health-grid{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:24px;margin:0}.health-grid dt{font-size:11px;color:var(--muted);margin-bottom:5px}.health-grid dd{margin:0;font-size:13px;overflow-wrap:anywhere}details{border-top:1px solid var(--line);margin-top:24px;padding-top:16px;font-size:12px;color:var(--muted)}summary{cursor:pointer}details p{margin:12px 0 0;overflow-wrap:anywhere}.notice{padding:14px 18px;border-radius:12px;margin-bottom:20px;background:var(--soft);font-size:13px}.warning{background:#fff0d2;color:#714e16}.notice.error,.error{color:#943e2e}.notice.error{background:#fae7df}.error{font-size:12px}.login{max-width:460px;margin:70px auto;padding:36px}.login h1{font-size:38px}.login p{font-size:14px}.login form{margin-top:28px}.login .primary{width:100%;margin-top:16px}.login .fine-print{font-size:11px}.login .error{margin:12px 0 0}footer{display:flex;justify-content:space-between;gap:15px;font-size:10px;color:var(--muted);padding:28px 0 34px}
@media(max-width:720px){.shell{padding:0 18px}.topbar{min-height:88px}.brand{font-size:21px}.brand-caption,.local-label{display:none}.page-heading{padding:30px 0 22px}.page-heading h1{letter-spacing:-1px}.dashboard{grid-template-columns:1fr;gap:18px}.card{padding:22px}.health-grid{grid-template-columns:repeat(2,minmax(0,1fr));gap:20px}.timer-face{padding:25px 8px 22px}.countdown{font-size:68px}.login{margin:36px auto}.connection{gap:0}.badge{font-size:10px;padding:6px 8px}footer{flex-direction:column;gap:5px}.row-actions button{padding:8px 7px}.health-card .eyebrow{font-size:8px;letter-spacing:1px}}
@media(prefers-reduced-motion:reduce){button{transition:none}}
.countdown.word{font-size:clamp(34px,5vw,54px);letter-spacing:-2px}.brand-icon{flex-shrink:0}
.activity-card details{border:0;margin:0;padding:0}.activity-card summary{font-size:17px;color:var(--ink);font-weight:650}.activity-card summary .badge{margin-left:8px}.history-list{list-style:none;padding:0;max-height:380px;overflow-y:auto}.history-list li{padding:12px 0;border-bottom:1px solid var(--line);overflow-wrap:anywhere}.history-list time{display:block;font-size:11px;color:var(--muted);margin-bottom:4px}.history-list .event-warning{color:#714e16}.history-list .event-error{color:#943e2e}#event-notice .card-heading{margin-bottom:0}#event-notifications{margin:4px 0;padding-left:20px}
@media(max-width:360px){.brand{font-size:17px;gap:8px;white-space:nowrap}.brand-icon{width:38px;height:42px;line-height:42px}.connection .badge{font-size:9px}}
)CSS";

const char APP_JS[] PROGMEM = R"JS(
'use strict';
const $ = id => document.getElementById(id);
let accessKey = '';
let snapshot = null;
let receivedAt = 0;
let online = false;
let busy = false;
let editor = null;
let pollTimer = null;
let session = 0;
let renderedRevision = '';
let snapshotRequest = 0;
let polling = false;
let activityBoot = '';
let activitySeen = 0;
let historyLatest = -1;
let eventNotifications = [];

class ApiError extends Error {
  constructor(message, status = 0) { super(message); this.status = status; }
}

async function api(path, fields) {
  const controller = new AbortController();
  const timeout = setTimeout(() => controller.abort(), 5000);
  try {
    const headers = {'X-App-Key': accessKey};
    const options = {headers, signal: controller.signal, cache: 'no-store'};
    if (fields !== undefined) {
      headers['Content-Type'] = 'application/x-www-form-urlencoded';
      options.method = 'POST';
      options.body = new URLSearchParams(fields).toString();
    }
    const response = await fetch(path, options);
    const data = await response.json();
    if (!response.ok) throw new ApiError(data.error || `Device returned HTTP ${response.status}`, response.status);
    return data;
  } catch (error) {
    if (error instanceof ApiError) throw error;
    throw new ApiError(error.name === 'AbortError' ? 'Device request timed out.' : 'Cannot read a valid response from the device.');
  } finally {
    clearTimeout(timeout);
  }
}

function validateStatus(data) {
  const states = ['idle', 'preparing', 'moving', 'active', 'returning', 'settling', 'fault'];
  const textFields = ['timerRevision', 'scheduleRevision', 'clock', 'endsAt', 'timezone', 'timeError', 'storageError', 'deviceError', 'ip', 'bootId'];
  if (!data || !states.includes(data.state) || !textFields.every(key => typeof data[key] === 'string') ||
      !Number.isFinite(data.remainingSeconds) || data.remainingSeconds < 0 || data.remainingSeconds > 7200 ||
      !['epoch', 'lastSync', 'rssi', 'uptimeSeconds'].every(key => Number.isFinite(data[key])) ||
      typeof data.storageReady !== 'boolean' || typeof data.otaReady !== 'boolean' ||
      !Number.isInteger(data.activityLatestId) || data.activityLatestId < 0 || data.activityLatestId > 4294967295 ||
      !(data.nextSchedule === null || (typeof data.nextSchedule?.label === 'string' && Number.isInteger(data.nextSchedule.duration))) ||
      !Array.isArray(data.schedules) || data.schedules.length > 32 ||
      !data.schedules.every((item, index) => item.index === index && typeof item.time === 'string' &&
        /^([01]\d|2[0-3]):[0-5]\d$/.test(item.time) && Number.isInteger(item.duration) &&
        item.duration >= 1 && item.duration <= 120 && typeof item.enabled === 'boolean')) {
    throw new ApiError('The device returned an invalid status. Controls have been paused.');
  }
  return data;
}

function message(text, error = false) {
  $('message').textContent = text;
  $('message').className = error ? 'notice error' : 'notice';
  $('message').hidden = !text;
}

function setOnline(value, reason = 'Connection lost.') {
  online = value;
  $('connection').textContent = value ? 'Connected' : accessKey ? 'Disconnected' : 'Not connected';
  $('connection').className = value ? 'badge online' : 'badge';
  $('offline').hidden = value || !accessKey;
  const offlineText = `${reason} Values may be out of date and controls are paused. The device keeps running independently; this page cannot tell whether the device lost power or the network is unavailable.`;
  if ($('offline').textContent !== offlineText) $('offline').textContent = offlineText;
  updateControls();
  updateCountdown();
}

function renderEventNotifications() {
  const list = $('event-notifications');
  list.replaceChildren();
  for (const event of eventNotifications) {
    const item = document.createElement('li');
    item.textContent = event.message;
    list.append(item);
  }
  $('event-notice').className = eventNotifications.some(event => event.level !== 'info') ? 'notice warning' : 'notice';
  $('event-notice').hidden = eventNotifications.length === 0;
}

function resetActivity(boot = '', baseline = 0) {
  activityBoot = boot;
  activitySeen = baseline;
  historyLatest = -1;
  eventNotifications = [];
  renderEventNotifications();
  $('history-list').replaceChildren();
  $('history-count').textContent = 'Loading';
  $('history-empty').hidden = true;
  $('history-error').hidden = true;
}

function validateHistory(data) {
  if (!data || typeof data.bootId !== 'string' || !Number.isInteger(data.latestId) || data.latestId < 0 ||
      data.latestId > 4294967295 || !Array.isArray(data.events) ||
      data.events.length !== Math.min(data.latestId, 100) ||
      !data.events.every((event, index) => event.id === data.latestId - index &&
        typeof event.time === 'string' && (event.time === '' || /^\d{4}-\d\d-\d\d \d\d:\d\d:\d\d$/.test(event.time)) &&
        Number.isSafeInteger(event.uptimeSeconds) && event.uptimeSeconds >= 0 &&
        ['info', 'warning', 'error'].includes(event.level) && typeof event.notify === 'boolean' &&
        typeof event.message === 'string' && event.message.length > 0 && event.message.length < 160)) {
    throw new ApiError('Invalid activity history received; previously displayed history may be out of date.');
  }
  return data;
}

async function refreshActivity(currentSession, request) {
  if (activityBoot !== snapshot.bootId) resetActivity(snapshot.bootId, snapshot.activityLatestId);
  if (historyLatest === snapshot.activityLatestId) return;
  const boot = activityBoot;
  try {
    const data = validateHistory(await api('/api/history'));
    if (currentSession !== session || request !== snapshotRequest || boot !== activityBoot) return;
    if (data.bootId !== boot || data.latestId < activitySeen) {
      throw new ApiError('Device history changed during refresh; waiting for a fresh device status.');
    }
    const missed = data.events.length > 0 && data.events[data.events.length - 1].id > activitySeen + 1;
    const alerts = data.events.filter(event => event.id > activitySeen && event.notify);
    if (alerts.length) {
      eventNotifications = [...alerts, ...eventNotifications].slice(0, 5);
      renderEventNotifications();
    }
    activitySeen = data.latestId;
    historyLatest = data.latestId;
    $('history-list').replaceChildren();
    for (const event of data.events) {
      const item = document.createElement('li');
      item.className = `event-${event.level}`;
      const time = document.createElement('time');
      time.textContent = event.time ? `${event.time} (device time)` : `Uptime ${Math.floor(event.uptimeSeconds / 3600)}h ${Math.floor(event.uptimeSeconds / 60) % 60}m ${event.uptimeSeconds % 60}s (clock not synchronized)`;
      const description = document.createElement('span');
      description.textContent = event.message;
      item.append(time, description);
      $('history-list').append(item);
    }
    $('history-count').textContent = `${data.events.length} / 100`;
    $('history-empty').hidden = data.events.length !== 0;
    $('history-error').textContent = missed ? 'Some events were overwritten while this page was disconnected. Only the latest 100 are available.' : '';
    $('history-error').hidden = !missed;
  } catch (error) {
    if (currentSession !== session || request !== snapshotRequest) return;
    if (error.status === 401) throw error;
    $('history-error').textContent = `${error.message} History will retry on the next refresh.`;
    $('history-error').hidden = false;
  }
}

function updateControls() {
  const available = online && !busy && snapshot;
  $('timer-fields').disabled = !available || !['idle', 'active'].includes(snapshot.state);
  $('cancel-timer').disabled = !available || snapshot.state !== 'active';
  $('add-schedule').disabled = !available || !snapshot.storageReady || snapshot.schedules.length >= 32;
  const conflict = editor && snapshot && editor.revision !== snapshot.scheduleRevision;
  $('edit-conflict').hidden = !conflict;
  $('schedule-fields').disabled = !available || !snapshot.storageReady || !!conflict;
  document.querySelectorAll('#schedules button').forEach(button => { button.disabled = !available || !snapshot.storageReady; });
}

function formatCountdown(seconds) {
  return `${Math.floor(seconds / 60).toString().padStart(2, '0')}:${(seconds % 60).toString().padStart(2, '0')}`;
}

function updateCountdown() {
  $('countdown').classList.toggle('word', !!snapshot && ['returning', 'settling'].includes(snapshot.state));
  if (!snapshot || !online) { $('countdown').textContent = '--:--'; return; }
  if (snapshot.state === 'idle') { $('countdown').textContent = 'Ready'; return; }
  if (snapshot.state === 'fault') { $('countdown').textContent = 'Check'; return; }
  if (['returning', 'settling'].includes(snapshot.state)) { $('countdown').textContent = 'Returning'; return; }
  const elapsed = snapshot.state === 'active' ? Math.floor((performance.now() - receivedAt) / 1000) : 0;
  $('countdown').textContent = formatCountdown(Math.max(0, snapshot.remainingSeconds - elapsed));
}

function rowButton(label, className, action) {
  const button = document.createElement('button');
  button.type = 'button';
  button.className = className;
  button.textContent = label;
  button.addEventListener('click', action);
  return button;
}

function renderSchedules() {
  if (renderedRevision === snapshot.scheduleRevision) return;
  renderedRevision = snapshot.scheduleRevision;
  $('schedules').replaceChildren();
  const revision = snapshot.scheduleRevision;
  for (const item of snapshot.schedules) {
    const row = document.createElement('li');
    row.className = item.enabled ? 'schedule-row' : 'schedule-row paused';
    const info = document.createElement('div');
    info.className = 'schedule-info';
    const time = document.createElement('span');
    time.className = 'schedule-time'; time.textContent = item.time;
    const meta = document.createElement('span');
    meta.className = 'schedule-meta'; meta.textContent = `${item.duration} min / Every day`;
    info.append(time, meta);
    const actions = document.createElement('div');
    actions.className = 'row-actions';
    const toggle = rowButton(item.enabled ? 'On' : 'Off', 'toggle', () => mutate('/api/schedules/update',
      {revision, index: item.index, time: item.time, duration: item.duration, enabled: item.enabled ? '0' : '1'}));
    toggle.setAttribute('aria-pressed', String(item.enabled));
    toggle.setAttribute('aria-label', `${item.enabled ? 'Disable' : 'Enable'} ${item.time} routine`);
    const edit = rowButton('Edit', 'quiet', () => openEditor(item, revision));
    edit.setAttribute('aria-label', `Edit ${item.time} routine`);
    const remove = rowButton('Delete', 'quiet delete', () => {
      if (confirm(`Delete the daily ${item.time} routine? This does not cancel an active timer.`)) {
        mutate('/api/schedules/delete', {revision, index: item.index});
      }
    });
    remove.setAttribute('aria-label', `Delete ${item.time} routine`);
    actions.append(toggle, edit, remove);
    row.append(info, actions);
    $('schedules').append(row);
  }
  $('empty-schedules').hidden = snapshot.schedules.length !== 0;
}

function render() {
  const stateLabels = {idle: 'Idle', preparing: 'Preparing', moving: 'Moving out', active: 'Timer active', returning: 'Returning', settling: 'Settling', fault: 'Motor fault'};
  $('state').textContent = stateLabels[snapshot.state];
  $('state').className = ['idle', 'fault'].includes(snapshot.state) ? 'badge' : 'badge active';
  $('timer-label').textContent = snapshot.state === 'active' ? 'TIME REMAINING' : snapshot.state === 'idle' ? 'READY WHEN YOU ARE' : 'DEVICE IS WORKING';
  $('timer-detail').textContent = snapshot.state === 'idle' ? 'Start a timer or let your next routine take over.' :
    snapshot.state === 'active' ? (snapshot.endsAt ? `Returns at ${snapshot.endsAt} (device time).` : 'Returns when the timer ends; wall-clock time is unavailable.') :
    snapshot.state === 'fault' ? 'Check hardware and serial logs before restarting.' : 'Controls unlock when this movement is complete.';
  $('start').textContent = snapshot.state === 'active' ? 'Set remaining time' : 'Start timer';
  $('next-schedule').textContent = !snapshot.epoch ? 'Waiting for time sync; schedules are paused' :
    snapshot.nextSchedule ? `${snapshot.nextSchedule.label} / ${snapshot.nextSchedule.duration} min` : 'No upcoming enabled routines';
  $('device-clock').textContent = snapshot.clock || 'Not synchronized';
  const syncAge = Math.max(0, snapshot.epoch - snapshot.lastSync);
  $('last-sync').textContent = snapshot.lastSync ? (syncAge < 60 ? 'Less than a minute ago' : `${Math.floor(syncAge / 60)} minutes ago`) : 'Waiting for NTP';
  $('signal').textContent = `${snapshot.rssi} dBm`;
  $('address').textContent = snapshot.ip;
  $('uptime').textContent = `${Math.floor(snapshot.uptimeSeconds / 3600)}h ${Math.floor(snapshot.uptimeSeconds / 60) % 60}m`;
  $('ota').textContent = snapshot.otaReady ? 'Available while idle' : 'Unavailable during operation';
  $('timezone').textContent = `Stored POSIX timezone: ${snapshot.timezone}`;
  const warnings = [snapshot.deviceError, snapshot.storageError, snapshot.timeError];
  if (!snapshot.epoch) warnings.push('No valid device clock. Manual timers work, but daily schedules are paused.');
  if (snapshot.lastSync && syncAge > 12 * 3600) warnings.push('Time sync is older than 12 hours. The local clock is still running.');
  if (snapshot.timezone === 'IST-2IDT,M3.5.0/2,M10.5.0/2') warnings.push('Your legacy timezone uses an incorrect Israel daylight-saving start rule. See the setup notes before changing it.');
  $('health-warning').textContent = warnings.filter(Boolean).join(' ');
  $('health-warning').hidden = !warnings.some(Boolean);
  renderSchedules();
  updateControls();
  updateCountdown();
}

async function refresh(currentSession) {
  const request = ++snapshotRequest;
  let data;
  try {
    data = validateStatus(await api('/api/status'));
  } catch (error) {
    if (currentSession !== session || request !== snapshotRequest) return;
    throw error;
  }
  if (currentSession !== session || request !== snapshotRequest) return;
  snapshot = data;
  receivedAt = performance.now();
  setOnline(true);
  render();
  await refreshActivity(currentSession, request);
}

function schedulePoll() {
  clearTimeout(pollTimer);
  if (accessKey) pollTimer = setTimeout(poll, 2000);
}

async function poll() {
  const currentSession = session;
  if (!accessKey || busy || polling) { schedulePoll(); return; }
  polling = true;
  try {
    await refresh(currentSession);
  } catch (error) {
    if (currentSession !== session) return;
    setOnline(false, error.message);
    if (error.status === 401) { lock(); $('login-error').textContent = error.message; }
  } finally {
    if (currentSession === session) { polling = false; schedulePoll(); }
  }
}

async function mutate(path, fields, closeOnSuccess = false) {
  if (!online || busy || !snapshot) return;
  const currentSession = session;
  ++snapshotRequest;
  busy = true;
  clearTimeout(pollTimer);
  updateControls();
  let accepted = false;
  try {
    const result = await api(path, fields);
    if (currentSession !== session) return;
    accepted = true;
    const labels = {started: 'Timer started.', extended: 'Timer extended.', unchanged: 'No change: the existing remaining time is already long enough, or the timer is idle.', cancelled: 'Returning home now.', saved: 'Routine changes saved on the device.'};
    if (!Object.hasOwn(labels, result.result)) throw new ApiError('Unexpected command response. Refresh before trying again.');
    message(labels[result.result]);
    if (closeOnSuccess) closeEditor();
    await refresh(currentSession);
  } catch (error) {
    if (currentSession !== session) return;
    message(error.message + (error.status === 0 ? (accepted ? ' The command was acknowledged, but live state is unavailable.' : ' The result is unknown; refresh device state before trying again. Do not blindly repeat the command.') : ''), true);
    if (error.status === 0) setOnline(false);
    if (error.status === 409) {
      try { await refresh(currentSession); }
      catch (refreshError) { if (currentSession === session) { setOnline(false); message(`${error.message} ${refreshError.message}`, true); } }
    }
    if (error.status === 401) { lock(); $('login-error').textContent = error.message; }
  } finally {
    if (currentSession === session) { busy = false; updateControls(); schedulePoll(); }
  }
}

function openEditor(item = null, revision = snapshot.scheduleRevision) {
  editor = {index: item ? item.index : null, revision};
  $('editor-title').textContent = item ? 'Edit routine' : 'New routine';
  $('schedule-time').value = item ? item.time : '07:00';
  $('schedule-duration').value = item ? item.duration : 30;
  $('schedule-enabled').checked = item ? item.enabled : true;
  $('schedule-form').hidden = false;
  updateControls();
  $('schedule-time').focus();
}

function closeEditor() { editor = null; $('schedule-form').hidden = true; }

function lock() {
  ++session;
  accessKey = '';
  snapshot = null;
  busy = false;
  polling = false;
  renderedRevision = '';
  resetActivity();
  clearTimeout(pollTimer);
  closeEditor();
  $('app').hidden = true;
  $('login').hidden = false;
  $('lock').hidden = true;
  $('access-key').value = '';
  $('login-error').textContent = '';
  message('');
  setOnline(false);
}

$('login-form').addEventListener('submit', async event => {
  event.preventDefault();
  if ($('unlock').disabled) return;
  accessKey = $('access-key').value;
  const currentSession = ++session;
  $('unlock').disabled = true;
  $('login-error').textContent = '';
  try {
    await refresh(currentSession);
    if (currentSession !== session) return;
    $('login').hidden = true;
    $('app').hidden = false;
    $('lock').hidden = false;
    $('access-key').value = '';
    schedulePoll();
  } catch (error) {
    if (currentSession === session) { accessKey = ''; setOnline(false); $('login-error').textContent = error.message; }
  } finally { $('unlock').disabled = false; }
});
$('lock').addEventListener('click', lock);
$('dismiss-events').addEventListener('click', () => {
  eventNotifications = [];
  renderEventNotifications();
});
$('timer-form').addEventListener('submit', event => {
  event.preventDefault();
  mutate('/api/timer/start', {duration: $('duration').value, revision: snapshot.timerRevision});
});
document.querySelectorAll('[data-minutes]').forEach(button => {
  button.addEventListener('click', () => { $('duration').value = button.dataset.minutes; });
});
$('cancel-timer').addEventListener('click', () => {
  if (confirm('Cancel this timer and run the return-home movement now?')) mutate('/api/timer/cancel', {revision: snapshot.timerRevision});
});
$('add-schedule').addEventListener('click', () => openEditor());
$('close-editor').addEventListener('click', closeEditor);
$('schedule-form').addEventListener('submit', event => {
  event.preventDefault();
  if (!editor) return;
  const fields = {revision: editor.revision, time: $('schedule-time').value, duration: $('schedule-duration').value, enabled: $('schedule-enabled').checked ? '1' : '0'};
  if (editor.index !== null) fields.index = editor.index;
  mutate(editor.index === null ? '/api/schedules/add' : '/api/schedules/update', fields, true);
});
document.addEventListener('visibilitychange', () => {
  if (!document.hidden && accessKey && !busy) { clearTimeout(pollTimer); poll(); }
});
setInterval(() => {
  if (online && performance.now() - receivedAt > 6000) setOnline(false);
  updateCountdown();
}, 250);
)JS";
