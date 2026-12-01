# Stupid Smart Dude

An ESP32-S3 motor scheduler with a mobile-friendly, device-hosted web app.
No home server, cloud account, external fonts, or internet-hosted frontend assets
are needed for local use. Internet access is needed to establish the clock using
NTP after boot.

## Local setup

1. Copy [secrets.example.h](stupid_smart_dude/secrets.example.h) to
   `stupid_smart_dude/secrets.h`. The latter is gitignored.
2. Set your Wi-Fi name/password, a random **24-96 character ASCII app access key**,
   and a **different random OTA password of at least 16 characters**. Use a password
   manager. Share the app key privately with your spouse; it grants full app access.
   Credentials are never printed by the app.
3. Generate the local HTTPS certificate once with `powershell -ExecutionPolicy Bypass -File .\tools\generate-tls.ps1`
   (requires OpenSSL on PATH). This creates gitignored `certificates/` and
   `stupid_smart_dude/tls_secrets.h`. If they already exist, keep them.
   Install and trust `certificates/stupid-smart-dude-ca.cer` on both phones
   using the instructions below.
4. Open [the sketch](stupid_smart_dude/stupid_smart_dude.ino) in Arduino IDE.
   Select **ESP32S3 Dev Module**, with the flash size matching your actual board
   and an OTA-capable partition scheme. The firmware is build-tested with
   **Arduino ESP32 core 3.3.3**, the default partition, and **Adafruit NeoPixel**.
   The default build assumes 4 MB flash; verify your module rather than guessing.
5. Upload over USB for initial setup. The existing wiring/calibration is retained:
   servo signal GPIO 17, active-high enable GPIO 20, NeoPixel GPIO 48;
   clockwise/neutral/counterclockwise PWM is 1350/1500/1650 microseconds.
   Confirm this against your board and mechanism before operating it.
6. At 115200 baud, Serial Monitor prints `Web app: https://stupid-smart-dude.local`.
   Open that address from either phone on the same home network. mDNS must work
   between the phone and the ESP32. HTTP port 80 is not served or redirected.
7. Enter the app access key. It stays only in the page's memory; reloading the
   page or selecting **Lock** requires entering it again.

Without a configured secrets file, the sketch still compiles, but **does not
connect or operate the motor**. Serial Monitor explains the required setup.
Do not upload an unconfigured build as if it were ready to operate.

Both initial connection and reconnection now use DHCP. A DHCP reservation in your
router is recommended for a stable address. Phones on an isolated guest network
may not be able to reach the ESP32.

### Local network security

The device serves **HTTPS on port 443** using ESP-IDF's HTTPS server. The app
access key still authenticates every API request; TLS encrypts the connection.
Use `https://stupid-smart-dude.local` after trusting your generated local CA.
For the requested remote access, forward only external TCP 51743 to internal TCP 443 as described below. Never forward OTA.

Every API request requires `X-App-Key`. Mutations use POST, strict field
validation, a revision token, and a body limit of 256 bytes. Foreign browser
origins are rejected, CORS is not enabled, and accepted Host values are the
device IP, `stupid-smart-dude.local`, and the generated `TLS_PUBLIC_HOST`
(default `sdude555.servehttp.com`), optionally with `:443`. The public hostname
also accepts `:51743` for router forwarding, with that exact port required in
the Origin. Other ports and local hostnames on port 51743 are rejected. Origins must
use HTTPS and match the request host, treating explicit port 443 as equivalent
to the default port. The server uses four client sockets with LRU eviction,
two-second socket timeouts, and a five-second TLS handshake timeout. The HTTPS
server retains its default 10 KB task stack. TLS uses additional RAM; verify
simultaneous use from both phones on the device. The access key is not a URL
parameter or cookie. ArduinoOTA remains a separate password-protected service.

### Trusting and renewing the HTTPS certificate

Only transfer `certificates/stupid-smart-dude-ca.cer` to your phones. This is
public. Never transfer `ca-key.pem`, `server-key.pem`, or `tls_secrets.h` to them
or commit those files. Protect the certificate directory and its backups: the CA
private key can issue certificates trusted by devices where you install this CA.
This workspace is on Google Drive, so Git exclusions do not prevent cloud sync.

- **iPhone/iPad:** install the certificate profile, then open Settings > General >
  About > Certificate Trust Settings and enable full trust for **Stupid Smart
  Dude Local CA**. See [Apple's instructions](https://support.apple.com/en-us/102390).
- **Android:** use Settings to install a **CA certificate**, selecting the `.cer`
  file. Menu names vary by phone; see [Google's instructions](https://support.google.com/pixelphone/answer/2844832?hl=en).

The generated server certificate is valid for 365 days and the local CA for ten
years. Before the server certificate expires, run:

```powershell
powershell -ExecutionPolicy Bypass -File .\tools\generate-tls.ps1 -Renew
```

Then rebuild and upload while the motor is idle. Renewal reuses the existing CA,
so phones do not need a new trust installation. Keep a secure backup of the CA
key and certificate. A fresh CA requires updating trust on every phone. Missing
TLS credentials cause a clear compile error; there is no fallback to HTTP.

The default certificate covers both `stupid-smart-dude.local` and
`sdude555.servehttp.com`. The generator accepts `-PublicHostname` to change the
public hostname; this also sets the firmware allowlist entry. Pass that option
on future renewals if you change it from the default. For access by IP, reserve
an address in your router, then run the generator with `-Renew -DeviceIP 192.168.1.50`
(substitute the reserved address) and rebuild/upload. This includes both the
hostname and the IP in the certificate. Repeat `-DeviceIP` during future renewals
if IP access is needed. Changing IP addresses without reissuing causes certificate
name errors; use the hostname instead. Do not bypass browser certificate warnings.

After uploading, verify both phones can load the page without certificate warnings,
log in, read status/history, and edit a schedule. Check a one-minute timer, Wi-Fi
reconnection, and OTA while idle. These hardware checks cannot be replaced by a
successful compile or the host test suite.

Earlier project versions contained Wi-Fi credentials in source. Removing them
from current files does **not** remove them from Git history or old firmware:
rotate those credentials if the repository or files were shared. This change
does not rewrite your history.

## App behavior

- Live commanded state, countdown, expected return time when the clock is valid,
  and the next enabled daily routine.
- Start a manual timer for **1-120 whole minutes**. Zero is invalid, not cancellation.
- During an active countdown, a request longer than the remaining time extends
  the deadline to that many minutes from now. A shorter/equal request does nothing.
- **Cancel & return home** runs the same clockwise return movement as expiry.
  Start/extend/cancel requests are rejected during preparation, outward movement,
  return, and settling. Cancel is not an emergency stop.
- Add, edit, delete, enable, and disable up to **32 daily schedules**.
  Two phones cannot silently overwrite each other's edits. A conflict requires
  reviewing the latest state; unsaved form input is retained.
- Simultaneous schedules use the longest duration. A due schedule encountered
  while the motor is moving/faulted is skipped and reported in the dashboard.
- Missed schedule minutes are not replayed. The boot/initial-sync minute is
  skipped. A civil-time high-water mark suppresses repeats after a backward
  clock change, including the repeated daylight-saving hour. Scheduling resumes
  once local time passes the previously observed minute.
- Empty schedule lists remain empty after reboot. No test schedules are created.
- Wi-Fi/time/storage/PWM faults and disconnected or stale UI state are visible.
  Controls are disabled when state becomes stale; uncertain command outcomes are
  not automatically retried.

### Activity history and in-page notifications

**Activity history**, below Device Health, is collapsed by default and shows the
newest **100 device events**. Both phones read the same ESP32-owned history.
Entries include boot, timer starts/extensions/cancellation, countdown/return
completion, saved schedule changes, save/load failures, scheduling pauses/skips,
clock synchronization, device Wi-Fi transitions, PWM faults and update activity.
Starts mean the firmware accepted the operation, not that a sensor confirmed
movement. Changes are logged as saved only after a successful flash write.

History is a bounded RAM ring buffer (about 19 KB), not a flash log. It clears on
every device restart/firmware update; schedules still persist in flash. Once full,
the oldest event is replaced. Entries retain their event time or, if the clock was
not synchronized, uptime. Clock adjustments do not reorder the event IDs or
invent timestamps for older entries. Passwords and access keys are never logged.
Phone-only connection trouble stays in the local connection banner, since the
ESP32 cannot know whether a particular phone has lost connectivity.

Silent, dismissible **Device updates** report new schedule save/load failures,
scheduling pauses/skips, and **normal timer completion after the programmed
return sequence finishes**. Cancellation is a different history event and does
not trigger a normal-completion notification. Existing ongoing clock/storage/PWM
warnings and the connection-loss banner remain visible as appropriate.
An isolated skipped schedule is historical, not a permanent motor-fault warning.

Up to five latest event notifications are shown together; older ones remain in
history until evicted. Each phone tracks notification IDs independently while the
page is open. Repeated polls and dismissals do not replay notifications. Logging
in or observing a new device boot establishes a baseline without replaying old
alerts; current fault banners still show existing problems. After a temporary
disconnect, unseen retained events can be shown when polling resumes. If more than
100 events have elapsed, the UI reports a history gap rather than claiming it has
every event.

These are **in-page alerts only**: no sound, browser notification permission,
push service, background delivery guarantee, or remote access is added. A sleeping
phone or background browser tab may suspend polling. Loss of connection does not
identify whether the ESP32 lost power or the network failed.

`GET /api/status` includes `bootId` and `activityLatestId`. The UI fetches
authenticated `GET /api/history` on first connection and when that ID changes,
not on every unchanged status poll. The response contains `bootId`, `latestId`,
and at most 100 newest-first events with `id`, `time`, `uptimeSeconds`, `level`,
`notify`, and `message`. Failed history reads show an explicit error and retry
without disabling controls whose separate live status remains valid.

After updating firmware, reload the page. Verify a saved routine appears on both
phones, a one-minute timer notifies only after return, cancellation does not
notify as normal completion, and an idle reboot clears history but not schedules.
Native tests cover the ring buffer and real timer/completion tracking; browser
tests use the actual UI with a simulated API for cross-phone history, suppression,
errors, eviction and mobile layout. Physical hardware behavior still requires
these checks on your ESP32.

### Motor and failure behavior

Motor phases are nonblocking: enable and settle for 1000 ms, outward for 1300 ms,
count down, return for 1400 ms, settle for 1020 ms, then disable. These are the
existing movement timings, not position measurements. The UI never claims a
sensor-verified home position.

Each movement arms a **2-second cutoff** before sending movement PWM. An
ESP-IDF timer-task callback lowers GPIO 20 independently of the Arduino main
loop, so a blocked LED, network, logging, or PWM call in that loop cannot by
itself keep motor power enabled indefinitely. Further movement commands do not
extend this deadline. The cutoff remains armed until a neutral PWM write
completes; a late stop is a fault, not successful completion. The usual neutral,
powered countdown and movement timings are unchanged.

Timeout, safety-timer setup/control failure, and PWM failure cut the enable
output and latch a motor fault **until reboot**. Once the main loop can run
again, it reports the fault in status, history, Serial, and device updates;
it does not announce successful completion or automatically retry. LED
heartbeat updates are suspended throughout preparation, movement, countdown,
and settling, avoiding the NeoPixel driver's unbounded wait while powered.
The LED can remain lit until the sequence ends.

This is a software timer on a separate high-priority task, **not a hard
real-time hardware power interlock**. Dispatch can be delayed if the timer
task/CPU cannot run; it cannot protect against a total controller hang,
failed power switch, or a servo that moves despite neutral PWM. Use an
independent hardware cutoff where uncontrolled movement could cause harm.
Activity history is still RAM-only and is lost when power is removed.

The user-described spring returns the mechanism after loss of power. Software
reboot and PWM/output failures must also be checked on the real mechanism.
On detected PWM failure, the enable output is disabled and further starts are
blocked until reboot. The app is not a substitute for mechanical safeguards or
an independent physical power switch.

Closing the browser or losing Wi-Fi does not stop an active timer. Schedules
continue after internet loss if the clock has already synchronized. Cold boot
without NTP pauses schedules, but manual duration timers remain available once
the phone can reach the app. Interrupted timers are **not resumed after reboot**.

HTTP runs on a separate ESP-IDF task. It passes validated requests to the device
loop through a queue; only the device loop accesses schedules and motor state.
Slow HTTP clients therefore do not hold the control loop while receiving/sending
network data. NVS writes and hardware/library latency still require real-device
timing verification; this is not a hard-real-time safety guarantee.

### Persistence and timezone

Existing `data_store` entries (`count`, `s0`, ...) are loaded and validated.
The first successful edit writes the complete list to one NVS value,
`schedules_v1`; legacy keys are retained for recovery. A failed write does not
replace the in-memory list or advance its revision. Corrupt/oversized saved data
disables schedule management with an explicit error rather than overwriting it.

The stored timezone is retained. New installations default to Israel:
`IST-2IDT,M3.4.4/26,M10.5.0`. The earlier sketch's
`IST-2IDT,M3.5.0/2,M10.5.0/2` starts summer time on the wrong day; the dashboard
warns if that legacy setting is present. To explicitly change it, add
`Time.configureTimezone("IST-2IDT,M3.4.4/26,M10.5.0");` immediately after
`Time.begin();` in setup and upload while idle. It persists and does not rewrite
flash when unchanged. Use a verified POSIX timezone rule for other locations;
there is no timezone editor or automatic timezone database in this version.

NTP starts without blocking. The last-sync timestamp is updated only by an actual
SNTP synchronization callback. Resynchronization is requested at a six-hour
interval; the dashboard warns when the last confirmed sync is older than 12 hours.

## Firmware updates

ArduinoOTA is included in the ESP32 board package and is password-protected using
`OTA_PASSWORD`. Use Arduino IDE's network port, or Arduino CLI's network upload
with the OTA password. If discovery is unavailable, use the printed IP.
Keep OTA support and an OTA-capable partition in future firmware.

The OTA listener is stopped during non-idle motor phases, not just hidden in the
UI. Updates pause schedule handling, reboot the board, and do not resume an
interrupted timer. Upload while idle with no schedule about to start. The app may
temporarily show disconnected during an upload. Verify failed/interrupted update
recovery on the device. Never expose OTA to the internet.

## Build and tests

With Arduino CLI on PATH and the ESP32 board package/NeoPixel library installed:

```powershell
arduino-cli compile --fqbn esp32:esp32:esp32s3 .\stupid_smart_dude
```

No extra firmware web/JSON libraries or filesystem upload are needed. The generated
`tls_secrets.h` must exist before compiling, including builds without app secrets.
[ui.h](stupid_smart_dude/src/web/ui.h) embeds the HTML, CSS, and JavaScript in
program flash. Building without secrets validates the same implementation, but
produces the setup-required, non-operating firmware described above.

Optional Windows host tests use an isolated Python environment to supply Zig's
C++ compiler and Playwright's Chromium/Node runtime:

```powershell
python -m venv .\build\test-venv
.\build\test-venv\Scripts\python.exe -m pip install -r .\tests\requirements.txt
.\build\test-venv\Scripts\python.exe -m playwright install chromium
.\tests\run.ps1 -Python .\build\test-venv\Scripts\python.exe
```

Use your organization's approved script-signing/execution policy to run the test
launcher. It does not change machine policy. The commands inside the launcher
can also be run individually in PowerShell.

- Native C++ tests exercise the actual timer, input/form parsing, schedule-clock,
  and data-manager code. Fake Arduino/NVS adapters allow deterministic clock,
  reboot, corruption and write-failure scenarios; they do not simulate physical flash.
- Motor tests compile the actual motor driver with fake GPIO/PWM and ESP timers.
  They cover normal movement/countdown, independent power cutoff at 2 seconds
  without main-loop servicing, late/blocked stops, stale callbacks, latched
  restart rejection, and PWM/timer failures. They do not prove physical cutoff
  timing or that GPIO 20 actually interrupts your motor's supply.
- Browser tests serve the **actual embedded UI** with a simulated device API.
  They cover mobile/desktop layout, access-key handling, command shapes, schedule
  CRUD, two-phone conflicts, uncertain writes, unavailable time/storage, and
  disconnected/invalid state. They do not prove the ESP32 HTTP transport works on
  real Wi-Fi.

### Hardware acceptance before regular use

Verify both phones on home Wi-Fi; 1-minute and 120-minute limits; extension and
cancel; simultaneous routines; empty-list persistence; response during motor
movement and slow HTTP requests; disconnect/reconnect; NTP unavailable at boot;
actual expiry/return timings; spring return on power loss; software reboot;
and authenticated idle-only OTA, including failed upload recovery.
With motor power disconnected and the enable output observed using suitable
test equipment, verify a deliberately stalled main loop during either movement
lowers GPIO 20 at approximately 2 seconds and rejects subsequent starts until
reboot. Verify the real power-switch circuit separately before reconnecting the
mechanism. Host tests cannot certify this physical behavior.
Confirm `https://stupid-smart-dude.local/api/status` without the key is rejected.
No automatic deployment or physical actuation is part of the host tests.

## Remote access with router DDNS

The firmware supports both addresses with the same app access key:

- Local Wi-Fi: `https://stupid-smart-dude.local`
- Remote: `https://sdude555.servehttp.com:51743`

The generated certificate covers both names and is signed by your existing local
CA. Phones already trusting `certificates/stupid-smart-dude-ca.cer` do not need
to reinstall it. New phones must trust it before using either address. This is
not a publicly trusted certificate.

Keep No-IP DDNS updates on the router. No DDNS credentials belong in the ESP.
Verify the No-IP hostname resolves to your current public IPv4. Reserve the ESP's
LAN address, upload this firmware while idle, then forward external **TCP 51743**
to that reserved address on **TCP 443**. Do not forward port 80 or OTA port 3232,
or enable DMZ. The router rule is configured manually, not by this firmware.

Test local access first, then disable phone Wi-Fi and test the public hostname
using cellular. Check login, status, and schedule operations on both addresses.
Accessing the public hostname from home may require router NAT loopback; the
local hostname remains available without it. HTTPS Origins must match the
request Host; cross-origin calls between the two addresses are still rejected.

Direct forwarding exposes the ESP's HTTPS service to internet traffic, including
unauthenticated connections. TLS and the app key do not prevent connection
exhaustion. Keep firmware maintained and never expose OTA. A VPN gateway remains
an alternative if direct exposure is no longer desired.

Renew before certificate expiry using `tools/generate-tls.ps1 -Renew`, then
rebuild and upload. Both default hostnames are retained during renewal. No-IP
free hostnames also require periodic account confirmation independently of TLS.
