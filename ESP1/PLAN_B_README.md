# ESP1 Plan B: link rescue + today's log kept on the website (to be injected soon, NOT flashed)

## 3 Dec 2026 (evening): RESERVOIR PROBE -- a low reservoir reading no longer refuses a run (host-tested; NOT on hardware)

Backup: `..\..\Firmware_Backup_before_res_probe_2026-12-03\`. `FW_VERSION` `web v.4 (2026-12-03c)`.
The owner: condensation fills the reservoir's ultrasonic head and it reads the tank empty, early mornings above all
(cleaning the head fixes it). *"Try and pump regardless, see if the water rises from the mix tank then continue pumping;
if the water stops rising then conclude the tank is empty."*
- **ESP1:** the three `reservoirLow()` refusals are gone -- `controlTick` (scheduled; logs `RES_LOW_PROBE`, no more
  `RES_LOW` Major/SMS), `forceTick` (logs `FORCE|RES_LOW_PROBE`), and the web `FORCE_RUN` ("reservoir too low"). The run
  starts. Report: `system.resProbe = true`.
- **ESP2 decides, with logic it already had:** while the reservoir reads in its filter zone (<= 18 %), a 10 s window in
  which the mixing tank does not rise 0.3 L ends the fill as `RES_EMPTY ... by=RES_EMPTY_WINDOW` (Major + SMS); if it
  rose, the next window opens. The transfer pump gives ~2 L per window, so a working fill passes easily.
- **ESP2, new (the owner's choice):** a fertigation whose MAIN fill ends `RES_EMPTY` skips dose, mix, EC/pH and the
  flush, and delivers the water that came in unfertilised (`woFillDry`, `INFO,DOSE_SKIPPED|by=RES_EMPTY|tank=<L>`).
  ESP1 then clears `wo.fertigate` / `run.fert`, so the column is NOT stamped fed today and a later run can feed it.
  This also covers a reservoir running out mid-fill, which used to get the full dose into less water.
- **Cost of a reservoir that IS empty:** the transfer pump runs dry a few seconds, once per service window (the run
  still marks its window serviced, so no retry loop). **Flash ESP1 and ESP2 together** (already required by bank power).
- **Edge:** ESP2's window only runs while the reservoir reads <= 18 %. If the pause has been raised above 18 % and a
  wrong reading sits between 18 % and the pause on a truly empty tank, the fill ends by the 20 s no-flow rule
  instead, which HOLDS for the operator (as any fill that moves nothing does).
- Website (`SITE_RELEASE 2026-12-03.1`): the reservoir warnings follow `system.resProbe` ("runs still start and check
  it") and keep the old wording for older firmware. Gate: `npm run test:probe` in `..\Website_Dev` (`probe-check.js`;
  the harness gained `nano fast on|off` and `run\esp2\pumps`).

## 3 Dec 2026 (late): GPIO4 off at idle, ESP2 never power-cycled (host-tested on JohnbPC; NOT on hardware)

Backup: `..\..\Firmware_Backup_before_bank_power_2026-12-03\`. `FW_VERSION` `web v.4 (2026-12-03b)` (now `03c`, the reservoir probe entry above).
- GPIO4 is `BANK_PWR_PIN`: the PCF8575 + relay board only, OFF in IDLE_STATE, ON only while used
  (`bankSetPower()`). ESP2 is on permanent power. Relay frames wait for ESP2's `BANK,UP` (`esp2Ready()`).
- ESP2 recovery is RESET_SELF → EN pulse (GPIO14) → `esp2HardReset()` (5 per episode) → COMM_LOST + one EN reset
  every 20 min. The power-cycle is gone. The EN pulse works with a plain wire or a 2N2222.
- **Flash ESP1 and ESP2 together.** Wiring: `WIRING_CHANGES_2026-12-03.txt`. Details: CLAUDE.md Rule 6c,
  reference §29.15.18. Gate: `npm run test:bank` in `..\Website_Dev`.

## 3 Dec 2026: cloud OTA plumbing + three device accounts (built and host-tested on JohnbPC; NOT on hardware)

Backup of everything before this: `..\..\Firmware_Backup_before_ota_plumbing_2026-12-03\`.

**Cloud OTA, the plumbing** (the policy in `include/ota_update.h` was done earlier on 3 Dec):
- `FW_UPDATE { version }` in `firebaseCommandTick()`, beside REBOOT. Judged at once on core 1 (`otaCondBlock` +
  someone-at-the-LCD), then handed to netTask through `otaReqQueue` (depth 1). Never polled: no command, no request.
- `otaJobStep()` on netTask, one step per pass beside the log job: manifest -> `otaWhyNot` with the heap measured now ->
  `Update.begin` + `setMD5` (the first erase) -> one chunk per pass, streamed through `OtaSink` (HTTP body -> `OtaBody`
  -> `otaB64Push` -> `Update.write`) -> `Update.end` (size + MD5, commit) -> core 1 reboots through the remote-reboot
  path once `rebootBusyReason()` is clear. The rig's gate is re-judged before every step from `otaLocal`, which core 1
  writes once a second (`otaLocalTick` in `telemetryCollect`).
- A chunk cut off mid-transfer is fetched again and RESUMED at the character it stopped at (`OtaBody.skip`), because
  `Update.write` cannot be taken back. One that comes back wrong (longer, shorter-but-closed, not a string, not base64)
  is fatal. 6 tries per step, 20 min per update, then `failed` with the reason on the command row.
- `FW_VERSION` (31 chars max, `"web v.4 (2026-12-02d)"`) is what updates are matched against; `FWID:` + it is compiled
  in for the publisher. The long `system.firmware` name is unchanged (its R2 regex too). Report: `system.fwVersion`,
  `diagnostics.ota.{version, runningSlot, slotBytes, state, target, chunk, chunks, bytes, of, last, rollback:false}`.
- `Website_Dev/ota-publish.js` (`npm run ota:publish`): firmware.bin -> `{manifest, blob}` for
  `firebase database:set /firmware` + the FW_UPDATE row for `database:push`. Output goes to the temp folder, never
  OneDrive (the image holds the AP password, PIN and owner number).
- Rules: unchanged. Their command `type` whitelist does not contain FW_UPDATE, so today only the owner's own CLI
  login (admin, bypasses rules) can queue one. A dashboard button later needs FW_UPDATE added there, owner-only.

**Three device accounts** (`include/fb_slots.h`): slot 1 = `fbEmail`/`fbPassword`/`fbRefresh` (now references into
`fbSlotMail/Pass/Ref[0]`, same NVS keys -- a provisioned board keeps its account); slots 2-3 = `fbmail2/3`,
`fbpass2/3`, `fbref2/3`. `fbEnsureToken()` tries the active slot then the others in order, moving on ONLY when Google
refused the slot (never on a network failure, never on a rules 401). Starts at slot 1 every boot. SMS
`FBASE,SLOT<n>,<email>,<password>` / `,FORGET` / `,CLEAR`; SoftAP forms for slots 2-3 (they never touch the API key
or the certificate setting); `FBASE,SIGNOUT` wipes all three; `FBASE,AUTH` = slot 1 and now signs in at once
(`fbForceSlot`). Report: `diagnostics.firebase.{accountSlot, accountSlots, deviceUid}`.

**Checks (JohnbPC, 3 Dec 2026), all RUN:** `pio run -e esp32dev` SUCCESS, 1,492,149 B = 75.9% of the slot (+16.1 KB,
the Update library), no warnings; the FWID marker is in the bin. `pio test -e native` **303/303** (test_ota_update 23,
test_fb_slots 8). `test:rules-emu` **66/66** (rules unchanged). `test:realfw` **30/30**, report fields 279 -> **288**
(new stubs: `Update.h`, `esp_ota_ops.h`, `Stream`, `HTTPClient::writeToStream`). `test:waterlearn` **33/33**.
`ota-publish.js` run on the real build: 61 chunks of 32,768, round trip and MD5 verified; it refuses a non-image, a bad
chunk size and a small file. NOT done: any update on a real board, and no harness scenario drives an FW_UPDATE end to
end yet (the stubs make that possible: `Update.image` holds what was written).

## 2 Dec 2026: link fix 2 grafted on, and the 401 that renewed the token for nothing -- FLASH THIS (it includes everything below)

Firmware name: **`web v.4 (2026-12-02 Plan B + link fix 2 + live, fixes 3, AC on)`**. NOT flashed yet. Backup of the
folder before the change: `..\..\Conflict_Resolution_Backup_2026-12-02`.

**Why this exists.** OneDrive could not merge two machines' edits, so from 27 Nov this folder held two firmwares: the
mainline (live watch -> bug hunt 2 -> inv on -> fixes 3 + quiet polls -> the default window) and a one-feature spur off
the 20 Nov state carrying **link fix 2** (`firebasePollSmall`). Promoting the mainline on 2 Dec was right -- it is six
days of work against one feature on a week-old base -- but it dropped link fix 2. This entry puts it back, on top of the
mainline, and brings with it the fix the spur had made first:

| change | what and why |
|---|---|
| **A 401 is classified now** (`fbDb401`, `fbDbDenied` in `fb_link.h`; all **10** sites that saw a 401) | Firebase answers 401 for a token it no longer takes AND for a request the rules refuse. Every 401 used to wipe the token and sign in again, so one path the deployed rules refused renewed the token every few seconds -- two TLS sessions each time -- until Google refused. A refusal now keeps the token, counts (`diagnostics.firebase.denied`) and logs at most every 10 min; a renewal for the token's own sake happens at most once a minute (`FB_401_RENEW_GAP_MS`). **This is the one to care about: it is what could have turned the rules deploy into an outage.** |
| **The four small nodes in ONE request** (`firebasePollSmall`, `FB_SMALL_QUERY`) | `logRequest`, `manual`, `testHold` and `viewer` in one keyed range over `irrigation`. Each poller is split into a fetch half and an `fbApply*` half so the same acting code serves either source. On 400/401 it falls back to the four separate reads and retries the single request every `FB_SMALL_RETRY_MS` (30 min); `diagnostics.firebase.smallReads` says which is in force. |
| **Cadence changed from the 27 Nov original** (`smallPollMs` in `live_watch.h`) | 27 Nov polled a flat 3 s, which cost MORE while idle (41/min) than the quiet polls it replaced (38/min). The combined read also carries `viewer`, so its cadence IS how fast ESP1 notices a page opening -- the quiet value is pinned to the old viewer poll's 6 s. The obvious 15 s would have stretched "live 3-7 s after the page opened" to 15 s; two host tests pin this. |

**Measured, not estimated** (`..\..\Website_Dev`, `npm run test:realfw`: this firmware built for the PC and run against
the Firebase emulator with the real rules and the real website):

| | before (30 Nov) | after |
|---|---|---|
| idle, nobody watching | ~38/min | **30.0/min**, 6.5 KB/min of bodies |
| a page open | ~62/min | **43-44/min**, 30.8 KB/min |

Idle breakdown: commands 19.5/min, the one combined read 9.5/min (the 6 s pace), report 1.0/min. Watched: combined and
commands 19.0/min each with a measured median gap of 3,062 ms, reports 5.0/min with 10.2 s gaps. `commands` stays at
3 s -- that is emergency-stop latency, not waste. The live pace was reached 4.5 s after the page opened, and the page's
first beat woke the combined read +531 ms after the previous one (the `fbPollNow*` wake: no cadence allows that, which
is what W0 now asserts). 0 firmware restarts during the run.

**It needs the rule on `irrigation` in `..\Websiteirebase-rules.json`**, which is merged but **not deployed yet**
(proved: the keyed query answers 401 with the device token). Until it is, ESP1 reads the four one by one exactly as the
30 Nov firmware did, so flashing this before the rules deploy is safe -- it just does not pay yet.

**Checks (2 Dec 2026):** `pio run -e esp32dev` SUCCESS, no warnings, RAM 79,752 B (24.3 %), Flash 1,447,925 B (46.0 %);
`pio test -e native` **212 of 212** (2 new cadence tests); `npm run test:rules-emu` **61 of 61**; `npm run test:realfw`
**30 of 30** -- L0, W0 and W5 had to be updated (they measured or injected on the per-node requests this change removes,
so they failed for the right reason), and Q4 was tightened: its old bounds were satisfied by zero once those requests
disappeared, so it was passing while guarding nothing. It now asserts the combined read IS there at the right pace and
the four per-node reads are NOT, so a silent fall back to four fails the suite.

## 30 Nov 2026: every zone's default watering time 6:00-8:00 AM

Firmware name then: **`web v.4 (2026-11-30 Plan B + link fix + live, fixes 3, AC on)`**. Backup of this folder
before the change: `..\..\Firmware_Backup_before_default_window_2026-11-30`.

The owner: *"change the default of every zone's schedule of watering. At automatic settings, in zone card, when it runs,
change the default time to 6:00 am - 8:00 am. Since i notice the zone B is different default time."*
`DEF_WIN_START` / `DEF_WIN_END`: column B 06:00-08:00 (it was 08:00-10:00), so all three are 06:00-08:00. ESP1 waters
one column at a time and a run is a few minutes (5 L, every stage capped at 3 min), so the three fit in the window; A
and C shared it already. Only a column on **Default** changes: a column's saved own times (NVS `ws`/`we`) are kept.
`COL_WIN_START/END` start values (before NVS is read) match. The website (release 2026-11-30.1) names the default a
column REPORTS, so with 18h still on the rig it shows B 8:00-10:00 AM until this is flashed.

**Checks (30 Nov 2026):** `pio run -e esp32dev` SUCCESS, Flash 1,446,181 B (46.0 %); `pio test -e native` 203 of 203;
this firmware on the PC (`..\Website_Dev`, `planb-real-check.js`, new check R6): every zone on the default reports
06:00-08:00 (`winStart` 360, `winEnd` 480, `windows` [[360,480]]), with the boot checks R1-R5 and L0. The website side:
`npm run test:defaultwin` (9) and every suite again.

## 26 Nov 2026: the final check before flashing (fixes 3 + quiet polls)

Firmware name then: **`web v.4 (2026-11-26 Plan B + link fix + live, fixes 3, AC on)`**. Backup of this folder
before the change: `..\..\Firmware_Backup_before_final_check_2026-11-26`. Every change is marked `BUG FIX 3` or
`QUIET POLLS (26 Nov 2026)`.

**How it was checked.** This firmware's own `main.cpp`, unedited, was built for a PC (`..\Website_Dev\real-firmware`,
`build-planb.ps1`) and run against the Firebase emulators with the real rules and the real website in Edge
(`..\Website_Dev\planb-real-check.js`, `npm run test:realfw`). So the website, Firebase and ESP1's actual code talked to
each other, and every request ESP1 made was counted. Measured on the PC (fixes 3, before the quiet polls): first report
60 s after the start; link ping answered in 2.9 s; Refresh answered in 1.3 s; live pace 6.8 s after a page opened, then a
report every 10.2 s; Manual/Test granted 5.9 s after opening the tab and given back 4.8 s after leaving it; Upload from
the rig done 14 s after asking; the watch ended about a minute after the page was hidden, with one report at the quiet
pace. An EMERGENCY_STOP queued long ago (outside the newest 10 rows) was refused as expired and did not stop the rig.

| | |
| --- | --- |
| BUG FIX 3: `firebasePollViewer()` | `irrigation/viewer` not there yet (a new or cleared database) returned before priming, so the first page's first beat only primed: the live pace came one beat (30 s) late, and the first Refresh went unanswered. Now "nothing stored" is a first read, as in `firebasePollManual()`. (The live database has the node, so the rig itself would not have shown it.) |
| BUG FIX 3: `firebasePollLogRequest()` | A FAILED first read primed too. After a restart whose first read was lost, the request left in Firebase (on 26 Nov: Upload from the rig for **18 Nov**) counted as new at the next read, and that whole day's log went up again. Reproduced on the PC (`HOST_FAIL_FIRST`), fixed: an error is not a first read. |
| BUG FIX 3: `uploadTick()` | An Upload from the rig that came in while the automatic sync of **today's** log ran was answered by that sync. But it had started before the ask, so the newest lines (a watering that just ended, say) waited for the next sync, up to an hour. Now the asked job runs right after it and sends only what is new (an append, `sync: "asked"`). Any other day: one copy still answers both, as before (a past day is sent whole, ~1 MB). Seen on the PC when the 5-minute sync and the ask met. |
| QUIET POLLS: `include\live_watch.h`, the three polls, `netTask()` | The owner's choice after the load was measured (56 small requests a minute with nobody on the website, every one of them answered fine): **"Quieter, commands stay fast"**. While no page watches, Manual/Test is read every 15 s (3 s), the hold-to-run node every 30 s (15 s) and Upload from the rig every 60 s (30 s): only an open page can ask for them. When a page starts watching, Manual/Test and Upload from the rig are read in that same pass. The command queue (emergency stop included) stays every 3 s and `irrigation/viewer` every 6 s. A Manual/Test hold that is on keeps the fast pace whoever watches; a request left by a browser that died no longer does (it is never granted without a new keep-alive anyway). Nothing changes while a page watches. 5 new host tests, one of them the whole netTask schedule over 20 minutes. |

**Checks (26 Nov 2026, not on hardware):** `pio run -e esp32dev` SUCCESS, Flash 1,446,181 B (46.0 %). `pio test -e
native`: **203 of 203** (5 new in `test_live_watch`). The real-firmware check (`..\Website_Dev`, `npm run test:realfw`)
on this exact build: **29 of 29**. With the quiet polls: **37-38 requests a minute** with nobody on the website
(commands 20, `viewer` 10, Manual/Test 4, hold-to-run 2, the report 1, log requests 1; was 56.5); while a page watches the
same pace as before (read gaps: Manual/Test and commands 3.0 s, hold-to-run 15.3 s, log requests 30.5 s; a report every
10.2 s); a page's first beat had Manual/Test and log requests read 0.5 s later, the live pace 3-7 s after the page
opened; the link ping answered in 1-3.5 s; an Upload from the rig asked during the automatic sync got its own append
right after it (index `sync`: auto, then asked).

**Flash it:** `FLASH_ESP1.cmd` in this folder (double-click; `FLASH_ESP1.cmd COM5` for another port than COM9). It
builds and uploads with PlatformIO and erases nothing: Wi-Fi, the Firebase sign-in and every setting stay. ESP1 only.
**After flashing:** `AFTER_FLASHING.txt` in this folder.

## 25 Nov 2026: AC on (the website says when an AC pump's motor is really running)

Firmware name: **`web v.4 (2026-11-25 Plan B + link fix + live, fixes 2, AC on)`**. NOT flashed. Backup of this folder
before the change: `..\..\Firmware_Backup_before_inv_on_2026-11-25`. Every change is marked `AC ON (25 Nov 2026)`.

The owner: *"add a reminder after each turning on the AC pumps, that this may take certain seconds, or detect if the
relay of the AC pumps is on, then remove the reminder and put the motor is now running. It is because of the servo motor
switching certain seconds before the AC pump on."*

`actuators.transferRunning` / `boosterRunning` follow the run's **stage name**, so they turn on 10-30 s before the motor
does (ESP2 switches the inverter off, the Nano's servo moves the selector, then the inverter comes on). ESP1 already knew
the real moment: ESP2's `PUMP,<TRANSFER|BOOSTER>,ON` .. `PUMP,OFF` (`levelWatch`, `levelWatchTransfer`), sent once the
inverter relay is on and, with the PZEM, its voltage confirmed. It just never published it.

| | |
| --- | --- |
| `TelemetrySnapshot`, `telemetryCollect()` | `acPump_` (0 none, 1 transfer, 2 booster) and `acOnForMs_`, copied from `levelWatch` on core 1 under the telemetry lock, like the rest. For runs, timed tests, holds and exercises alike. |
| `firebaseUploadLiveOnce()` | Publishes **`actuators.acPump`** (`"TRANSFER"`, `"BOOSTER"` or `"OFF"`) and, while on, **`actuators.acOnForMs`**. The website (25 Nov 2026) says "Starting the ... pump…" until it names that pump, then "The motor is now running."; firmware without the field gets the timed reminder only. |
| `include\live_watch.h` (`liveWatchSig`) | `acPump` is part of what a watching page is pushed at once (bits 23-24), so the page hears about the motor within a few seconds rather than at the next 10-15 s report. 1 new host test. |

**Checks (25 Nov 2026, not on hardware):** `pio run -e esp32dev` SUCCESS, RAM 79,728 B (24.3 %), Flash 1,445,989 B
(46.0 %). `pio test -e native`: **198 of 198** (1 new in `test_live_watch`). The website side: `..\Website_Dev`
`npm run test:ownerlist`, against a fake ESP1 that publishes `acPump` the same way (`ESP1_ACON=1`).

**After flashing, check:** Diagnostics says *Firmware: web v.4 (2026-11-25 Plan B + link fix + live, fixes 2, AC on)*; a
timed test of the Transfer pump on Manual/Test shows "Starting the transfer pump…", then "The motor is now running." a few
seconds later, then the result.

## 23 Nov 2026 (evening): bug hunt 2

Firmware name: **`web v.4 (2026-11-23 Plan B + link fix + live, fixes 2)`**. Still NOT flashed. Backup of this folder
before these changes: `..\..\Firmware_Backup_before_bug_hunt_2_2026-11-23`. Every change is marked `BUG FIX 2` in
`src\main.cpp` and `include\live_watch.h`.

| | |
| --- | --- |
| `firebasePollManual()`, `firebasePollTestHold()` | **Bug fixed: after a restart ESP1 acted on whatever the website last left in `irrigation/manual` and `irrigation/testHold`.** Both seq counters start at -1, so ANY stored seq counted as new. A `want:true` left by a browser that died (phone killed, tab crashed, link lost mid-press) gave the website Manual/Test for a minute after every restart (LCD banner, scheduled runs held, nobody at the page), and a left-over hold-to-run `want:true` started that relay for up to the 4 s browser timeout. With the link watchdog (15 min) restarts are now more frequent, so this would have happened more often. Now the first read after a start only records seq (an empty node counts as read); a page that really is asking sends a new seq anyway (every 20 s for Manual/Test, every 1.2 s during a hold). |
| `pulseTick()` | **Bug fixed: a website hold-to-run started without Manual/Test granted.** The website offers the hold buttons inside Manual/Test, but ESP1 never checked that it had granted the hold: a press before the grant arrived, after ESP1 restarted under an open page, or even just after the person at the rig took control back (LCD: UP+DOWN, interrupt web) ran a relay with no "web has control" banner on the LCD. A hold now arms only while `webManualHeld()`. |
| `include\live_watch.h` (`liveWatchLapse`), `netTask()` | **Bug fixed: a false "reports are late" after a watch.** Reports made while watched say `refreshMs` 10000; when the watch runs out the next regular report is 60 s away, so a page opened 40-60 s after the last live report showed "ESP1's reports are late" until ESP1 noticed it. Now one report goes out as the watch ends (at most one per watch, at least 5 s after the last), so Firebase always shows the pace in force. 3 new host tests. |
| `fbCmdKeyOk()`, `firebasePollCommands()` | **Bug fixed: a command row whose key isn't a normal push key.** Keys were cut short into 24- and 48-byte buffers: the status went to another path (a stray row), the real row stayed "queued", and `fbCmdSeen()` never matched it, so it was handed to core 1 on every poll (a `REBOOT esp1` under such a key restarted ESP1 over and over: the boot guard compared the cut-short id too). The website only writes `push()` keys (20 characters), so such a row is deliberate: it is now never run, refused or written to. |
| `firebaseUploadLiveOnce()`, `telemetryCollect()` | Small races fixed: a column's `restMin`, `fault.ackSecondsLeft` and `webManual.secondsLeft` read `millis()` twice, so a deadline passing in between published ~71,583 minutes / 4,294,967 s for one report; `diagnostics.logUpload.target` read `fbUrl` without the lock. |
| `fbNoteAuthError()`, `fbNoteAuthLocal()`, `firebaseLogTick()` | Small races fixed: the auth reason was copied for the SD log from `fbAuthErr` after the lock was given back (core 1's FBASE,SIGNOUT may be replacing it), and the auth and command-poll messages were cleared before core 1 copied them, so core 0 could rewrite one mid-copy. All three now work like `fbReplyLog` always did. |

**Checks (23 Nov 2026, not on hardware):** `pio run -e esp32dev` SUCCESS, RAM 79,720 B (24.3 %), Flash 1,445,477 B (46.0 %);
`-Wall -Wextra` build: the same 146 warnings as before, none new. `pio test -e native`: **197 of 197** (3 new in
`test_live_watch`). The priming and the hold-to-run interlock are in `main.cpp` (Arduino code), so they are
compile-checked, not host-tested.

**After flashing, check:** Diagnostics says *Firmware: web v.4 (2026-11-23 Plan B + link fix + live, fixes 2)*; Manual/Test
still opens within a few seconds of Proceed, and a hold-to-run still works once the page says "Manual mode active".

## 23 Nov 2026: live while watched + a 15 s handshake limit

Firmware name: **`web v.4 (2026-11-23 Plan B + link fix + live)`**. Still NOT flashed. Backup of this folder before the
change: `..\..\Firmware_Backup_before_live_watch_2026-11-23`. Every change is marked `LIVE (23 Nov 2026)` or `LINK FIX 2`
in `src\main.cpp`.

The owner: *"Verify the connectivity, that the ESP1 will send almost realtime, without making it heavy work for ESP1 ...
Must be realtime but possible that ESP1 can handle."*

| | |
| --- | --- |
| `include\live_watch.h`, `test\test_live_watch\` | **Live while watched.** A website page that is open and on screen writes `irrigation/viewer/at` (Firebase's time) every 30 s (Website, 23 Nov 2026). ESP1 already reads `irrigation/viewer` every 6 s; a CHANGE of `at` means someone watches, for 75 s. While watched: a report every **10 s** (**15 s** while it works on a watering), and soon after its state, the run phase, a pump, an armed forced run, a held fault, the pumps-and-valves switch or the manual hold changes (the existing push, never closer than 5 s to the last report). Nobody watching (pages closed or hidden, phone locked): **one a minute, exactly as before**. `meta.watched` says which; `meta.refreshMs` is the pace in force, so the website's "late" / "lost" follow by themselves. The first read after a start only primes, so an old `at` never counts. 7 host tests. |
| `fbApplyTls()` | **LINK FIX 2: TLS handshake limit 15 s** (`FB_HANDSHAKE_TIMEOUT_S`, `WiFiClientSecure::setHandshakeTimeout`). The core's default is **120 s**, and every request in one netTask pass that needed a new session waited it out in turn. The SD log of 18 Nov shows it: last report 21:32:09 at -87 dBm, then `FAULT WARN\|NET_STALL\|NETTASK` at 21:37:11 (netTask stood still over 5 minutes: no command read, no report), recovered 21:38:34. A handshake here takes ~1-3 s, ~10 s with a lost packet or two. Checked in the built binary: the call is there. |

**Bug hunt, same day (23 Nov 2026, second round):**

| | |
| --- | --- |
| `include\link_rescue.h`, `linkRescueTick()` | **Bug fixed: the link watchdog restarted ESP1 with Wi-Fi switched off on purpose.** It only asked whether Firebase was configured, so with Settings > WiFi off (or no network name, or the setup portal open) it restarted ESP1 after 15 min, 3 times in a row, then every 6 h, for nothing. And once Wi-Fi was back on, its 15 minutes were counted from the last success *before* Wi-Fi went off, so it could restart ESP1 before it had even reconnected (after the portal: possibly before the new Wi-Fi settings reached NVS). Now Firebase counts as wanted only with Wi-Fi on, a network name and the portal closed, and the 15 minutes start again when it is wanted again. `link_rescue.h` is host-tested now: `test\test_link_rescue` (8 tests; `LR_HOST_TEST` stubs `millis()` and `RTC_NOINIT_ATTR`). |
| `main.cpp` (pump exercise timeouts) | Hardening: the two `EX_NAME[k]` log lines checked only `k >= 0`; now `k < 3` too (cppcheck `arrayIndexOutOfBoundsCond`). The index is always 0-2 in practice. |

Also checked, nothing to fix: `-Wall -Wextra` (146 warnings, all LCD/date/time `snprintf` lengths the compiler can't prove, a
defensive `c < 3` and a harmless shadowed name), cppcheck (the rest is in ArduinoJson), the TLS pool against the core's
mbedTLS build, the SD-log sync's resume arithmetic, every `strcpy` (two, of "---"), parsed numbers used as indexes.
Build: RAM 79,720 B, Flash 1,444,989 B; **194 of 194** host tests.

**What it costs ESP1.** Idle, nobody watching: unchanged (~57 small requests a minute, one ~6.5 KB report). Watched: 5
more reports a minute on the connection ESP1 already holds (no new connection, no new memory: the report document is
static, its text needs one ~7.5 KB block, checked before asking). Each report is a few ms of CPU on core 0; the control
loop runs on core 1. Firebase: a page watching downloads ~6.5 KB every 10 s (~2.3 MB an hour).

**Checks (23 Nov 2026, not on hardware):** `pio run -e esp32dev` SUCCESS, no warnings, RAM 24.3 % (79,712 B), Flash 45.9 %
(1,444,893 B); the binary holds the `setHandshakeTimeout` call and the new name. `pio test -e native`: **186 of 186**
(7 new in `test_live_watch`). Website side: `Website_Dev` `npm run test:livewatch` (13): the rules, the page's beat, and
a poller with this file's rule ported line for line, reading `irrigation/viewer` as the device account every 6 s.

**After flashing, check:** Diagnostics says *Firmware: web v.4 (2026-11-23 Plan B + link fix + live)*; with the website
on screen the age line says *"every 10 s, live while the website is open"* within about a minute; leave every page
hidden or closed for 2 minutes and the next page to open first shows *"every 1 min"* again.

## 20 Nov 2026: link fix (the reason reports came every 30 min to hours instead of every minute)

Firmware name: **`web v.4 (2026-11-20 Plan B + link fix)`**. Still NOT flashed. Backup of this folder before the change:
`..\..\Firmware_Backup_before_link_fix_2026-11-20`.

**What was found (live report 20 Nov 00:45, rig on 18h, up 27 h):** 60 reports in 27 h (one a minute would be ~1,630),
`tlsSkips` 116,770, free memory 32,308 B with a largest block of 16,372 B, Wi-Fi -84 dBm. The SD log of 18 Nov shows the
same right after a start: heap=33,440..34,000, blk=16,372..18,420 *with a connection open*. Two causes:

1. **The memory check measured the wrong moment.** Every hour the sign-in renewal goes to `securetoken.googleapis.com`,
   another host. `fbBegin()` checked for memory while the database connection still held it (HTTPClient closes it only
   inside `begin()`, after the check), so the renewal was skipped again and again; and after a renewal, every database
   request was skipped while the renewal's own connection stayed open, until Google dropped it.
2. **A new connection needs two ~16.7 KB blocks** (core 2.0.17: 16,717 B record buffers, both directions, measured in
   the built binary). Once a connection ends, small allocations soon split the holes it leaves, and with ~33 KB free
   no two such blocks were found again for a long time.

**What changed (every change is marked `LINK FIX` in `src\main.cpp`):**

| | |
| --- | --- |
| `include\tls_pool.h`, `src\tls_pool.c` | **TLS buffer pool.** The two record buffers are reserved once, first thing in `setup()`, and mbedTLS's own allocator hook (`mbedtls_platform_set_calloc_free`) hands them out; everything else mbedTLS asks for comes from the heap exactly as before. A new connection then needs only its small pieces (~10-16 KB). Same memory a connection always held; it is just never fragmented. |
| `fbBegin()`, the report | A connection open to **another host is closed before measuring**; the floor is `fbTlsRoom()` (16 KB free, a 4 KB block with the pool; 18h's 24 KB / 17 KB without it). |
| Command poll | Asks Firebase only **whether** a command waits (`orderBy="status"&equalTo="queued"`, an index in the rules): 2 bytes instead of 2,300 every 3 s. Only when one waits does it fetch 18h's 10-row window and run from that, oldest first. Waiting rows **outside** the window are refused (`rejected`, "expired: waited too long, not run"): two EMERGENCY_STOPs of 18 Aug were still `queued` in Firebase, 18h never saw them and they must never fire. Without the index (rules not deployed yet) Firebase answers 400 and ESP1 uses 18h's window, trying the index again every 30 min. |
| Command poll | A command is **never handed to the controller twice** (the last 16 ids are remembered): 18h could do that when its "received" write failed and the next poll worked. |
| Hold-to-run poll | `irrigation/testHold` every **15 s** while Manual/Test is neither held nor asked for (the website shows its hold buttons only after ESP1 grants it), every 3 s / 1 s as before otherwise: 20 requests a minute less. |
| Report | `diagnostics.firebase` gains `reportWaits`, `tlsPool {slots, free, hits, misses, slotBytes}` and `netStackFree`. The website (20 Nov) shows them on Diagnostics. |

The report pace stays **one a minute** (and a Refresh within ~10 s), as the owner chose on 18 Nov.

**Requests a minute while idle:** 18h ~73 (commands 2.3 KB each), this build ~57 with commands at 2 bytes.

**Rules:** `Website\firebase-rules.json` gains `".indexOn": ["status"]` under `irrigation/commands` (NOT deployed when
written). Order doesn't matter: the firmware works without it, the index only makes the command poll lighter.

**Checks (20 Nov 2026, not on hardware):** `pio run -e esp32dev` SUCCESS, no warnings, RAM 24.3 % (79,688 B), Flash
45.9 %; the built binary was checked: `mbedtls_ssl_setup()` asks `mbedtls_calloc(1, 16717)`, `mbedtls_calloc` calls through
the hook, a pool slot is 16,973 B. `pio test -e native`: 179 of 179 (5 new in `test\test_tls_pool`). Against the Firebase
emulator with the real rules, as the device account: `Website_Dev` `npm run test:linkfix` (the status query, the oldest
first, the empty answer, the 18h window as fallback). Live database (read-only): the status query answers 400 "Index not
defined" today, exactly the fallback case.

**After flashing, check:** the SD card has `SYS,TLS,POOL|slots=2|bytes=16973|...` after each start; the website's
Diagnostics shows *Firmware: web v.4 (2026-11-20 Plan B + link fix)*, *Connection memory: Reserved at start (2 × 17 KB)*,
*Reports that waited* staying small, and reports arriving about once a minute.

---

Written 19 Nov 2026. **Nothing here is on the rig.** The rig still runs `web v.4 (2026-11-18h)` from `..\..\Firmware_ESP1_18h_rollback_2026-12-02\ESP1`, which was
not changed. This folder is the **latest firmware**: a separate, ready-to-build copy of 18h with Plan B added, plus the
drop-in files on their own so Plan B can be added to any other firmware version later. Firmware name:
`web v.4 (2026-11-19 Plan B)` (the website shows it on Diagnostics, so you can tell when it is on the rig).

| File | What it is |
| --- | --- |
| `include\link_rescue.h` | **Drop-in 1.** Link watchdog + the quiet ping answer. Self-contained; binds to any ESP1 version with one include and three hooks (below). |
| `include\log_sync.h` | **Drop-in 2.** The timing of the automatic SD-log sync and where an append sync resumes. Pure C++ (no Arduino calls), unit-tested on a PC: `test\test_log_sync`. |
| `src\main.cpp` | The 18h firmware **plus** both (about 150 lines differ from `..\..\Firmware_ESP1_18h_rollback_2026-12-02\ESP1\src\main.cpp`, every one marked `PLAN B`). |
| `test\test_log_sync\` | 8 host tests for `log_sync.h`. |
| `include\tls_pool.h`, `src\tls_pool.c`, `test\test_tls_pool\` | The 20 Nov link fix's TLS buffer pool and its 5 host tests (see the top of this file). |
| everything else | Copied unchanged from `..\..\Firmware_ESP1_18h_rollback_2026-12-02\ESP1` (platformio.ini, the other headers, the other unit tests). |

Backups: `..\..\Firmware_Backup_before_log_sync_2026-11-19` holds this folder's `main.cpp` and `link_rescue.h` as they
were before the log sync (Plan B part 1 only).

## Why (what was found on 19 Nov 2026)

- ESP1's last report reached Firebase at **00:19 (19 Nov)**, then nothing for almost two hours: no report, no answer to
  any command, and a Refresh at 01:01 went unanswered. It came back at 02:12 **without a restart** (uptime went on from
  10,041 s to 16,805 s) and was silent again by 02:22.
- Its reports showed **`tlsSkips` 7,900 → 15,800**, **32.5 KB free**, **largest free block 16,372 B**, Wi-Fi
  **-82 to -84 dBm**, on **battery**. Only 36 reports in 2.8 h of uptime (one a minute would be ~168).
- A new secure (TLS) connection needs **two ~16.7 KB buffers** (Arduino core 2.0.17: `MBEDTLS_SSL_MAX_CONTENT_LEN 16384`
  for both directions) plus handshake memory. 18h tries one only with a 17,000 B block and 24,000 B free. Whenever the
  open connection ends, ESP1 can be left unable to open another for a long time, and **nothing restarts it**:
  `netHealthTick()` only acts when netTask stalls, and a task that skips every request never stalls.
- Restarting ESP1 at the rig (power, or the LCD menu) clears it. Plan B makes ESP1 do that by itself, when idle.
- The SD log: 18h sends a day only when someone asks (Upload from the rig), and always the whole day again from the
  first byte (about 1.1 MB by night). The owner wanted today's log on the website by itself, "like OneDrive", every hour
  and after changes, light on ESP1.

## What Plan B does

1. **Link watchdog** (`link_rescue.h`). No Firebase success for **15 min** while the rig is idle -> ESP1 restarts itself
   the clean way (SD log flushed first, line `RESET,SELF|LINK_RESCUE|...` with the memory figures). Never during a run,
   an armed forced run, a held fault, a pump test, Manual/Test, or someone in an LCD menu: it waits. At most **3 in a
   row** without a success in between (Wi-Fi or Google may simply be down), then once every **6 h**.
2. **Link ping answer** (`link_rescue.h`). The website (19 Nov 2026) sends `RECOVER {action:"ping"}` to check that ESP1
   is connected. 18h already answers it by refusing it (that alone proves the link). Plan B answers `completed` with a
   short status: `pong|<state>|<manual mode>|<largest block>|<uptime s>`, e.g. `pong|IDLE_STATE|held|16372|10041`. The
   website then shows the Manual/Test hold and the rig's state from that ~100-byte answer when the ~5 KB report can't
   get through. No LCD, no SD row, no event, no report.
3. **Today's SD log, kept on the website by itself** (`log_sync.h` + `main.cpp`, the owner's choice "hourly + after
   events"):
   - **When:** every **hour**; **3 min after** a run's receipt or a fault (so the run's last lines are in), but never
     closer than **15 min** to the last sync; the first **5 min** after a start; **15 min** after a failed one. Only
     while the rig is idle, no watering is about to start (`linkBusyFlag`), the live report goes through (`fbLastOk`),
     the clock is good and the setup portal is closed. The upload itself still waits while the rig gets busy, one
     piece every 500 ms at most, with the same memory checks as before.
   - **What:** only the new bytes. The job reads how far the website's copy reaches (`logs/index/<day>.size` and
     `.chunks`), sends that copy's last, short piece again (it has grown since) and then the new ones: about **45 KB an
     hour** in 6 KB pieces instead of the whole day. A long first copy records its progress every **8 pieces**, so one cut
     short carries on from there next time. The index entry stays `state: "done"` the whole time (the website can
     download it while a sync runs) and gains `sync: "auto"` (or `"asked"` for Upload from the rig).
   - **Midnight:** just after, yesterday's last lines go up once and its copy becomes complete (`partial: false`); old
     days are swept (14 kept) only then, not on every hourly sync.
   - **Upload from the rig** for today also carries on from the website's copy now. Another day asked for is still sent
     whole, as before.
   - The website's **Download today's log** (Diagnostics) downloads that copy without asking the rig, and says how far it
     reaches and that ESP1 keeps it up to date.

All settings are `#define`s at the top of the two headers (`LR_NO_LINK_RESTART_MS`, `LR_MAX_IN_A_ROW`, `LR_BACKOFF_MS`,
`LS_EVERY_MS`, `LS_AFTER_EVENT_MS`, `LS_MIN_GAP_MS`, `LS_FIRST_MS`, `LS_RETRY_MS`, `LS_CHECKPOINT_PIECES`).

## How to bind the link rescue to another firmware version

Copy `include\link_rescue.h` into that version's `include\`, then:

0. **Include** it with the other headers in `src\main.cpp`:
   ```cpp
   #include "link_rescue.h"
   ```
1. **Hook 1, the link works (core 0).** In `firebasePollCommands()`, right after the commands GET's `fbHttp.end();`:
   ```cpp
   if (code == 200) linkRescueNoteOk();
   ```
2. **Hook 2, the watchdog (core 1).** Add this function after `netHealthTick()` (same idle test it uses, plus tests and
   Manual/Test), declare `void linkRescueTick();` with the other prototypes, and call `linkRescueTick();` in `loop()` next
   to `netHealthTick();`:
   ```cpp
   void linkRescueTick() {
     if (!linkRescueDue()) return;                     // every 10 s
     bool wanted;
     xSemaphoreTake(netMux, portMAX_DELAY); wanted = firebaseEnabled && fbUrl.length() >= 8; xSemaphoreGive(netMux);
     bool idle = sysState == IDLE_STATE && !wo.active && !pendingRun.active && !esp2Held && fcPhase == FP_NONE &&
                 uiMode == UI_DATA && !portalActive && !pendingExercise.active && puPhase == PU_NONE && !webManualHeld();
     if (!linkRescueShouldRestart(idle, wanted)) return;
     logEvent("ESP1", "RESET", String("SELF|LINK_RESCUE|no Firebase 15 min|in_a_row=") + linkRescueRestartsInARow() +
                               "|blk=" + heap8Block() + "|free=" + heap8Free() + "|tlsSkips=" + fbTlsSkips);
     logFlush(true);
     delay(60);
     bswForgetPending(); ESP.restart();
   }
   ```
   (Older versions without `heap8Block()` / `heap8Free()` / `fbTlsSkips`: use `ESP.getMaxAllocHeap()` / `ESP.getFreeHeap()`
   and drop `tlsSkips`. Without `bswForgetPending()`: leave it out.)
3. **Hook 3, the ping (core 1).** First thing inside the `while (xQueueReceive(fbCommandQueue, &c, 0) == pdTRUE) {` loop
   of `firebaseCommandTick()`:
   ```cpp
   if (linkRescueIsPing(c.type, c.arg)) {
     char pong[sizeof(((FirebaseCommandStatus *)0)->detail)];
     linkRescuePong(pong, sizeof(pong), stateLabel(sysState, actuationsDisabled), webManualState,
                    heap8Block(), millis() / 1000UL);
     firebaseQueueStatus(c.id, "completed", pong);
     continue;
   }
   ```
   (Older versions without `stateLabel()`: use `stateName(sysState)`.)

Then change the firmware name (`system["firmware"]`) so the website and the SD log show which build is on the rig.

## How the log sync is wired in (for a later version of `main.cpp`)

The log sync changes the SD upload job itself, so it is not a pure drop-in; every change in `src\main.cpp` is marked
`PLAN B` and is small. On a newer `main.cpp` with the same 17 Nov log job (`fbLogJob`, `fbLogJobStep()`, `uploadTick()`):

1. `#include "log_sync.h"`.
2. Next to `uploadReqPartial`: `volatile bool uploadReqAppend`, `volatile bool uploadReqAuto`, `LogSyncState lsState`.
3. First line of `logEvent()`: `if (!strcmp(type, "RECEIPT") || !strcmp(type, "FAULT")) logSyncNoteEvent(lsState, millis());`
4. `FbLogJob` gains `bool append, autoSync`; `fbLogJobBegin(stamp, path, partial, append, autoSync)` sets them; netTask
   passes `uploadReqAppend, uploadReqAuto`.
5. `fbLogIndexJson()` writes every index entry (adds `"sync"` for an append copy).
6. Phase 0 of `fbLogJobStep()`: an append job GETs `logs/index/<day>` and, through `logSyncResumeAt()`, starts at the copy's
   last short piece; otherwise it starts the day afresh as before.
7. Phase 1: an append copy PUTs its progress every `LS_CHECKPOINT_PIECES` pieces. Phase 2: the final entry through
   `fbLogIndexJson()`; old days are swept only when the copy is complete.
8. `uploadTick()`: `logSyncPick()` (before it) chooses yesterday's last lines once after midnight, else today on the
   `log_sync.h` timing; an automatic job that fails calls `logSyncFailed()` instead of counting toward the backoff of a
   day someone asked for, and its SD line says `|FIREBASE|AUTO`.

## Before flashing

- Build: `pio run -e esp32dev` in this folder.
- Unit tests: `pio test -e native` (needs a host compiler; WinLibs g++ is installed on this PC).
- Flash **ESP1 only**: ESP2 and the Nano don't change. Nothing in the website or the rules has to change for Plan B: the
  website already sends the ping, reads a `pong|...` answer, and downloads today's log from what ESP1 keeps there.
- After flashing, check on Diagnostics that the firmware reads `web v.4 (2026-11-19 Plan B)`, and within about 5 minutes
  that **Download today's log** says *ESP1 adds the new lines by itself*. (19 Nov text. The build to flash now is the
  26 Nov one at the top of this file: `FLASH_ESP1.cmd`, then `AFTER_FLASHING.txt`.)

## Checks done (19 Nov 2026, not on hardware)

- **Build:** `pio run -e esp32dev` (espressif32 6.9.0, Arduino core 2.0.17) on a scratch copy: **SUCCESS**, no warnings
  from the new code. RAM 24.1 % (78,864 of 327,680 B), Flash 45.8 % (1,440,641 of 3,145,728 B).
- **Unit tests:** `pio test -e native`: **174 of 174** pass (the 8 new `test_log_sync` ones included).
- **Website side:** against a simulated Plan B ESP1 (`Website_Dev\fake-esp1.js` with `ESP1_PLANB=1`: `npm run test:link`)
  and a seeded automatic copy of today's log (`npm run test:features`).
