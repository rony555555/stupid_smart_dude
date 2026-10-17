const {test, before, after, beforeEach, afterEach} = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const http = require('node:http');
const {chromium} = require(process.env.PLAYWRIGHT_MODULE || 'playwright');

const ui = fs.readFileSync(path.join(__dirname, '..', 'stupid_smart_dude', 'src', 'web', 'ui.h'), 'utf8');
const asset = marker => {
  const match = ui.match(new RegExp(`R"${marker}\\(([\\s\\S]*?)\\)${marker}"`));
  assert.ok(match, `Missing embedded ${marker} asset`);
  return match[1];
};
const assets = {
  '/': ['text/html', asset('HTML')],
  '/app.css': ['text/css', asset('CSS')],
  '/app.js': ['application/javascript', asset('JS')]
};
const accessKey = 'test-only-access-key-not-a-real-secret';
let browser, context, page, server, base, fixture, writes, offline, loseReply, events, historyReads, historyFailure;
const errors = [];

function newFixture() {
  return {
    state: 'idle', timerRevision: 'boot-0', scheduleRevision: 'boot-0', remainingSeconds: 0,
    bootId: 'boot', activityLatestId: 0,
    epoch: 1792234800, clock: '2026-10-17 12:00:00', endsAt: '', timezone: 'IST-2IDT,M3.4.4/26,M10.5.0',
    lastSync: 1792234700, timeError: '', storageReady: true, storageError: '', deviceError: '',
    ip: '192.168.1.100', rssi: -52, uptimeSeconds: 3600, otaReady: true,
    nextSchedule: {label: 'Sun 18 Oct, 07:00', duration: 30},
    schedules: [{index: 0, time: '07:00', duration: 30, enabled: true}]
  };
}

function addEvent(message, notify = false, level = 'info', time = '2026-10-17 12:00:00') {
  events.unshift({id: ++fixture.activityLatestId, time, uptimeSeconds: fixture.uptimeSeconds, message, notify, level});
  events = events.slice(0, 100);
}

before(async () => {
  browser = await chromium.launch({headless: true});
  server = http.createServer(async (req, res) => {
    if (assets[req.url]) {
      res.setHeader('Content-Type', assets[req.url][0]);
      res.setHeader('Content-Security-Policy', "default-src 'self'; script-src 'self'; style-src 'self'; connect-src 'self'; frame-ancestors 'none'; base-uri 'none'; form-action 'self'");
      res.end(assets[req.url][1]);
      return;
    }
    res.setHeader('Content-Type', 'application/json');
    const send = (code, data) => { res.statusCode = code; res.end(JSON.stringify(data)); };
    if (req.headers['x-app-key'] !== accessKey) return send(401, {error: 'Incorrect access key'});
    if (offline) { req.socket.destroy(); return; }
    if (req.method === 'GET' && req.url === '/api/status') return send(200, fixture);
    if (req.method === 'GET' && req.url === '/api/history') {
      ++historyReads;
      if (historyFailure) return send(503, {error: 'History temporarily unavailable'});
      return send(200, {bootId: fixture.bootId, latestId: fixture.activityLatestId, events});
    }
    let body = '';
    for await (const chunk of req) body += chunk;
    writes.push({url: req.url, headers: req.headers, body});
    const form = Object.fromEntries(new URLSearchParams(body));
    const isTimer = req.url.startsWith('/api/timer/');
    if (form.revision !== fixture[isTimer ? 'timerRevision' : 'scheduleRevision']) return send(409, {error: 'Device state changed. Refresh and review before trying again.'});
    let result;
    if (req.url === '/api/timer/start') {
      const duration = Number(form.duration);
      if (!Number.isInteger(duration) || duration < 1 || duration > 120) return send(400, {error: 'Invalid duration'});
      if (fixture.state === 'active' && duration * 60 <= fixture.remainingSeconds) {
        result = 'unchanged';
      } else {
        result = fixture.state === 'active' ? 'extended' : 'started';
        fixture.state = 'active';
        fixture.remainingSeconds = duration * 60;
        fixture.timerRevision += 'x';
      }
    } else if (req.url === '/api/timer/cancel') {
      result = 'cancelled'; fixture.state = 'returning'; fixture.remainingSeconds = 0; fixture.timerRevision += 'x';
    } else if (req.url === '/api/schedules/add') {
      fixture.schedules.push({index: fixture.schedules.length, time: form.time, duration: Number(form.duration), enabled: form.enabled === '1'});
      result = 'saved';
    } else if (req.url === '/api/schedules/update') {
      fixture.schedules[Number(form.index)] = {index: Number(form.index), time: form.time, duration: Number(form.duration), enabled: form.enabled === '1'};
      result = 'saved';
    } else if (req.url === '/api/schedules/delete') {
      fixture.schedules.splice(Number(form.index), 1);
      fixture.schedules.forEach((item, index) => { item.index = index; });
      result = 'saved';
    } else return send(404, {error: 'Unknown route'});
    if (!isTimer) fixture.scheduleRevision += 'x';
    addEvent(isTimer ? `Timer ${result}` : 'Routine changes saved to device flash.');
    if (loseReply) { offline = true; req.socket.destroy(); return; }
    send(200, {result});
  });
  await new Promise(resolve => server.listen(0, '127.0.0.1', resolve));
  base = `http://127.0.0.1:${server.address().port}`;
});

after(async () => {
  if (browser) await browser.close();
  if (server) { server.closeAllConnections(); await new Promise(resolve => server.close(resolve)); }
});
beforeEach(async () => {
  fixture = newFixture(); writes = []; offline = false; loseReply = false; errors.length = 0;
  events = []; historyReads = 0; historyFailure = false;
  context = await browser.newContext({viewport: {width: 390, height: 844}, isMobile: true, deviceScaleFactor: 1});
  page = await context.newPage();
  page.on('pageerror', error => errors.push(error.message));
  await page.goto(base);
});
afterEach(async () => {
  await context.close();
  assert.deepEqual(errors, [], 'Uncaught browser errors');
});

async function text(selector, value, target = page) {
  await target.waitForFunction(({selector, value}) => document.querySelector(selector)?.textContent.includes(value), {selector, value});
}
async function login(target = page) {
  await target.locator('#access-key').fill(accessKey);
  await target.locator('#unlock').click();
  await target.locator('#app').waitFor({state: 'visible'});
}
async function screenshot(name) {
  if (process.env.UI_SCREENSHOT_DIR) {
    fs.mkdirSync(process.env.UI_SCREENSHOT_DIR, {recursive: true});
    await page.screenshot({path: path.join(process.env.UI_SCREENSHOT_DIR, name + '.png'), fullPage: true});
  }
}

test('login, local-only assets, responsive layout and in-memory credentials', async () => {
  await page.locator('#access-key').fill('wrong');
  await page.locator('#unlock').click();
  await text('#login-error', 'Incorrect');
  await login();
  assert.equal(await page.locator('#countdown').textContent(), 'Ready');
  assert.deepEqual(await page.evaluate(() => [localStorage.length, sessionStorage.length, document.cookie]), [0, 0, '']);
  assert.equal(await page.locator('#access-key').inputValue(), '');
  assert.ok(await page.evaluate(() => performance.getEntriesByType('resource').every(item => new URL(item.name).origin === location.origin)));
  for (const width of [320, 390, 1280]) {
    await page.setViewportSize({width, height: 900});
    assert.ok(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth), `Overflow at ${width}px`);
    await screenshot(`dashboard-${width}`);
  }
  await page.locator('#lock').click();
  await page.locator('#login').waitFor({state: 'visible'});
  assert.equal(await page.locator('#app').isVisible(), false);
});

test('timer limits, exact POST shape, shorter requests and cancellation', async () => {
  await login();
  await page.locator('#duration').fill('121');
  await page.locator('#start').click();
  assert.equal(writes.length, 0);
  assert.equal(await page.locator('#duration').evaluate(node => node.validity.rangeOverflow), true);
  await page.locator('[data-minutes="60"]').click();
  await page.locator('#start').click();
  await text('#state', 'Timer active');
  await text('#message', 'Timer started');
  assert.equal(writes[0].url, '/api/timer/start');
  assert.equal(writes[0].headers['content-type'], 'application/x-www-form-urlencoded');
  assert.deepEqual(Object.fromEntries(new URLSearchParams(writes[0].body)), {duration: '60', revision: 'boot-0'});
  await page.locator('#duration').fill('15');
  await page.locator('#start').click();
  await text('#message', 'No change');
  assert.equal(fixture.remainingSeconds, 3600);
  page.once('dialog', dialog => dialog.accept());
  await page.locator('#cancel-timer').click();
  await text('#state', 'Returning');
  assert.equal(await page.locator('#start').isDisabled(), true);
  assert.equal(await page.locator('#cancel-timer').isDisabled(), true);
  for (const width of [320, 390]) {
    await page.setViewportSize({width, height: 844});
    const fits = await page.locator('#countdown').evaluate(node => node.scrollWidth <= node.clientWidth);
    assert.ok(fits, `Returning label must fit at ${width}px`);
  }
  await screenshot('returning-mobile');
});

test('schedule create, edit, disable, delete and intentionally empty list', async () => {
  await login();
  await page.locator('#add-schedule').click();
  await page.locator('#schedule-time').fill('17:45');
  await page.locator('#schedule-duration').fill('75');
  await page.locator('#schedule-form button[type=submit]').click();
  await text('#schedules', '17:45');
  assert.equal(fixture.schedules.length, 2);
  await page.getByRole('button', {name: 'Edit 17:45 routine', exact: true}).click();
  await page.locator('#schedule-duration').fill('70');
  await page.locator('#schedule-form button[type=submit]').click();
  await text('#schedules', '70 min');
  await page.getByRole('button', {name: 'Disable 17:45 routine', exact: true}).click();
  await page.getByRole('button', {name: 'Enable 17:45 routine', exact: true}).waitFor();
  assert.equal(fixture.schedules[1].enabled, false);
  for (const time of ['17:45', '07:00']) {
    page.once('dialog', dialog => dialog.accept());
    await page.getByRole('button', {name: `Delete ${time} routine`, exact: true}).click();
    await page.getByRole('button', {name: `Delete ${time} routine`, exact: true}).waitFor({state: 'detached'});
  }
  await page.locator('#empty-schedules').waitFor({state: 'visible'});
  assert.equal(fixture.schedules.length, 0);
});

test('two phones cannot silently overwrite an open schedule edit', async () => {
  await login();
  await page.getByRole('button', {name: 'Edit 07:00 routine', exact: true}).click();
  await page.locator('#schedule-duration').fill('45');
  const second = await context.newPage();
  await second.goto(base); await login(second);
  await second.getByRole('button', {name: 'Disable 07:00 routine', exact: true}).click();
  await page.locator('#edit-conflict').waitFor({state: 'visible'});
  assert.equal(await page.locator('#schedule-duration').inputValue(), '45');
  assert.equal(await page.locator('#schedule-form button[type=submit]').isDisabled(), true);
  assert.equal(fixture.schedules[0].duration, 30);
  await screenshot('edit-conflict-mobile');
});

test('lost command response disables controls, reports uncertainty and never retries the write', async () => {
  await login();
  loseReply = true;
  await page.locator('#start').click();
  await text('#message', 'result is unknown');
  await page.locator('#offline').waitFor({state: 'visible'});
  assert.equal(await page.locator('#start').isDisabled(), true);
  assert.equal(await page.locator('#countdown').textContent(), '--:--');
  assert.equal(writes.length, 1);
  offline = false; loseReply = false;
  await text('#connection', 'Connected');
  await text('#state', 'Timer active');
  assert.equal(writes.length, 1);
});

test('invalid clock, storage faults, stale data and malformed status are explicit', async () => {
  fixture.epoch = 0; fixture.lastSync = 0; fixture.clock = ''; fixture.nextSchedule = null;
  fixture.storageReady = false; fixture.storageError = 'Cannot open schedule storage';
  await login();
  await text('#health-warning', 'Manual timers work');
  await text('#health-warning', 'Cannot open schedule storage');
  assert.equal(await page.locator('#add-schedule').isDisabled(), true);
  assert.equal(await page.locator('#start').isDisabled(), false);
  fixture.remainingSeconds = -1;
  await page.locator('#offline').waitFor({state: 'visible'});
  await text('#offline', 'invalid status');
  assert.equal(await page.locator('#start').isDisabled(), true);
});

test('history is collapsed below health, shared between phones, and not downloaded on unchanged polls', async () => {
  addEvent('Device booted.', false, 'info', '');
  addEvent('Routine saved.');
  await login();
  assert.equal(await page.locator('#activity-widget').evaluate(node => node.open), false);
  assert.ok(await page.locator('.activity-card').evaluate(node => node.previousElementSibling.classList.contains('health-card')));
  assert.equal(historyReads, 1);
  await page.locator('#activity-widget summary').click();
  assert.deepEqual(await page.locator('#history-list li span').allTextContents(), ['Routine saved.', 'Device booted.']);
  await text('#history-list', 'clock not synchronized');
  const second = await context.newPage();
  await second.goto(base); await login(second);
  await second.locator('#activity-widget summary').click();
  assert.deepEqual(await second.locator('#history-list li span').allTextContents(), ['Routine saved.', 'Device booted.']);
  await page.waitForResponse(response => response.url().endsWith('/api/status'));
  assert.equal(historyReads, 2, 'Each phone fetches once, not on every status poll');
  addEvent('New device event.');
  await text('#history-list', 'New device event.');
  await text('#history-list', 'New device event.', second);
  for (const width of [320, 390, 1280]) {
    await page.setViewportSize({width, height: 900});
    assert.ok(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth));
  }
  await screenshot('activity-history');
});

test('notifications are new-event-only, dismissible, bounded and survive repeated polling without replay', async () => {
  addEvent('Old completion before login.', true);
  await login();
  assert.equal(await page.locator('#event-notice').isVisible(), false);
  addEvent('Timer completed; programmed return sequence finished.', true);
  await text('#event-notifications', 'Timer completed');
  await page.waitForResponse(response => response.url().endsWith('/api/status'));
  assert.equal(await page.locator('#event-notifications li').count(), 1);
  await page.locator('#dismiss-events').click();
  await page.waitForResponse(response => response.url().endsWith('/api/status'));
  assert.equal(await page.locator('#event-notice').isVisible(), false);
  addEvent('Cancelled timer: programmed return sequence finished.', false);
  await page.waitForFunction(() => document.querySelector('#history-list').textContent.includes('Cancelled timer'));
  assert.equal(await page.locator('#event-notice').isVisible(), false);
  for (let i = 0; i < 8; ++i) addEvent(`Schedule save failed ${i}`, true, 'error');
  await text('#event-notifications', 'Schedule save failed 7');
  assert.equal(await page.locator('#event-notifications li').count(), 5);
  assert.equal(await page.locator('#event-notifications').textContent().then(value => value.includes('Schedule save failed 0')), false);
  await screenshot('activity-notifications');
  await page.locator('#lock').click(); await login();
  assert.equal(await page.locator('#event-notice').isVisible(), false);
});

test('history resets across device reboot without replaying boot alerts', async () => {
  await login();
  addEvent('Schedule skipped before reboot.', true, 'warning');
  await text('#event-notifications', 'Schedule skipped');
  fixture.bootId = 'second-boot'; fixture.activityLatestId = 0; events = [];
  addEvent('Schedules paused at boot.', true, 'warning', '');
  await page.waitForFunction(() => document.querySelector('#history-list').textContent.includes('paused at boot'));
  assert.equal(await page.locator('#event-notice').isVisible(), false);
  assert.equal(await page.locator('#history-list li').count(), 1);
  assert.equal(await page.locator('#history-list').textContent().then(value => value.includes('before reboot')), false);
  addEvent('A new schedule save failed.', true, 'error');
  await text('#event-notifications', 'new schedule save failed');
});

test('history failures are visible and retried without disabling valid controls', async () => {
  historyFailure = true;
  await login();
  await text('#history-error', 'temporarily unavailable');
  assert.equal(await page.locator('#start').isDisabled(), false);
  historyFailure = false;
  addEvent('History recovered.');
  await page.waitForFunction(() => document.querySelector('#history-list').textContent.includes('History recovered'));
  assert.equal(await page.locator('#history-error').isVisible(), false);
});

test('overwritten events are reported and only the newest 100 entries are displayed', async () => {
  await login();
  for (let i = 0; i < 105; ++i) addEvent(`Event ${i}`);
  await text('#history-error', 'overwritten');
  await page.locator('#activity-widget summary').click();
  assert.equal(await page.locator('#history-list li').count(), 100);
  assert.equal(await page.locator('#history-list li span').first().textContent(), 'Event 104');
  assert.equal(await page.locator('#history-list li span').last().textContent(), 'Event 5');
});
