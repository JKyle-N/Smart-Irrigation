# Smart Irrigation website: the complete reference

**Pinamungahan Automated Farm · CIT-U Electrical Engineering capstone · web v.4 ("pure ultrasonic")**

> **Written 19 Nov 2026**, from the code itself: the website (`web v.4 pure ultrasonic\Website`: `index.html`,
> `style.css`, `script.js`, `firebase-rules.json`), its simulator (`Website_Dev`) and the ESP1 firmware it talks to
> (`ESP1` = build *18h*, the one on the rig; `ESP1` = the next build, **not flashed yet**).
> It is for anyone: a teammate, a panel member, a future maintainer, and AI assistants (ChatGPT, Claude, …) before they
> change anything. The older `Sugian Firm\WEBSITE_REFERENCE_for_ChatGPT.md` (18 Nov) is kept for its drawings of the
> Simple screens and its firmware history; **where the two differ, this file is the current one.**
>
> **Line numbers drift with every edit.** Search for an element's **id** or a **function name** instead. Appendices
> A–G at the end are generated from the files and list every function, constant, Firebase path, database rule, element
> id, timer, stored setting and Help entry.

## How to read this

| If you want to… | Read |
|---|---|
| know what the site is and how the pieces fit together | §1 What it is · §2 Architecture · §3 Files |
| look up a word used on the site or in the code | §4 Definitions |
| know who can see and do what | §5 Accounts and access |
| understand how the page runs, and how it talks to the rig | §6 Life of the page · §7 The link to ESP1 |
| find a screen, a panel or a button | §8 The screens, tab by tab · Appendix E (every id) |
| know the data, the commands and the security rules | §9 Data · §10 Commands · §11 Rules · Appendices C, D |
| change the look | §12 Design system |
| test or publish a change | §14 Testing · §15 Publishing |
| know what must match the firmware | §16 Firmware relationship |
| avoid the known traps | §17 Gotchas · §18 Cookbook |
| see what changed when | §19 History · §20 Open items |

---

## 0. Ground rules for anyone who changes this website

1. **It controls real hardware.** The site sends commands that start AC pumps, dosing pumps and valves on a live rig.
   A bug can overflow a tank or spray corrosive pH adjuster. Never remove a safety gate (rig lock, online check, confirm
   dialog, dead-man hold, cooldown, idle checks) to "simplify" code.
2. **The Firebase rules are the real security boundary**, not hidden buttons. Every permission the page enforces is
   enforced again in `firebase-rules.json`. Change **both** together and test the rules in the emulator (§14).
3. **Never weaken the rules.** Anyone on the internet can create an account (it starts as *pending*). The rules must
   assume a hostile signed-in user.
4. **Escape everything stored before it goes into HTML**: `escapeHtml()`, or `textContent`. Status lines and toasts
   already use `textContent`.
5. **No build step, framework or bundler.** Plain `index.html` + `style.css` + `script.js`. Keep it that way unless the
   team decides otherwise.
6. **Publishing = `git push` to `main`.** GitHub Pages publishes **the whole repository** in about a minute, so whatever
   is committed is public. Never commit secrets, notes or agent files.
7. **ESP1 decides.** The website only *asks*: it writes a request (a command row, the manual hold, a refresh request)
   and ESP1 checks it and answers. Never add a feature that writes rig state directly.
8. **Two different questions, two functions** (19 Nov 2026): *Is ESP1 connected?* → `esp1Online()` (gates every
   control). *Are these numbers current?* → `deviceIsFresh()` (decides how readings are shown). A report that is not
   current must never show a pump as running or a run as definitely going.
9. **The link ping is not a command.** `RECOVER {action:"ping"}` exists only to get an answer from ESP1 (§7.3). Never
   put anything else in a ping, and never delete a command row ESP1 may still answer (its next status would land on a
   missing row).
10. **On-screen words:** short, plain sentences that say what happens, written for a farmer or a student operator, not
    an engineer. Every state also has words, never colour alone.

---

## 1. What the website is

The remote dashboard of a solar-powered **irrigation and fertigation rig** (three soil columns, A, B and C) at the
Pinamungahan Automated Farm. On the rig:

- **The Nano** reads the sensors (soil probes, tank levels, air, light, pH/EC) and drives the pump selector servo.
- **ESP1**, the master: decides everything, runs the schedule, shows the LCD menu, sends and takes SMS, keeps the SD
  card log, and is **the only board on the internet**. The website talks only to ESP1, and only through Firebase.
- **ESP2** runs the pumps and valves (transfer pump, booster pump, mixer, three column valves, dosing pumps A–D, pH Up
  and pH Down). It is powered only while there is work to do.

**What people do on the website**

- **Watch** the farm: tanks, soil moisture and nutrients per column, air, light, solar, batteries, what the rig is doing,
  what it will do next, its health, its log of events (Dashboard, Zone profiles, Diagnostics).
- **Control** it, through ESP1: water a column now (forced run), stop everything (Emergency stop), allow or forbid pumps
  and valves, switch a column on or off, change a column's settings (what it does, when it runs, its soil lines, its
  targets, its Automatic/Manual days), the rig-wide thresholds, the clock, the AC limits, restart a board, lock the rig.
- **Test** the hardware (Manual/Test): timed tests, hold-to-run tests, pump exercises, the flow meters, the pump selector.
- **Plan**: crop profiles (what each crop needs at each growth stage), and which crop and stage grows in each column;
  optionally an **auto stage** that moves the stage on by itself.
- **Fetch** the rig's SD card logs (Diagnostics), including **today's log in one click** (19 Nov 2026).
- **Manage accounts** (User Management, operators only): approve, restrict, block, grant access, see who is online and
  what they did.

**What it never does:** move hardware by itself. Every request goes to ESP1, which applies the same checks as its own
LCD menu (idle rig, no fault, limits, the lock) and answers.

**Where it lives**

| What | Where |
|---|---|
| Website | **https://citu-smart-irrigation.web.app** (Firebase Hosting, since 26 Nov 2026; the old `jmhatake123.github.io/Website/` address only forwards here) |
| App | https://citu-smart-irrigation.web.app/app: the Android app (APK) and how to install on iPhone or a computer (§15.5) |
| Source | https://github.com/Jmhatake123/Website (branch `main`) = `web v.4 pure ultrasonic\Website`: the source only, no longer what visitors open |
| Firebase project | `smart-irrigation-web2` (Authentication + Realtime Database `smart-irrigation-web2-default-rtdb`) |
| Console | https://console.firebase.google.com/project/smart-irrigation-web2/overview |
| Delete-user API (Vercel) | https://delete-user-api-xi.vercel.app/api/delete-user (`web v.4 pure ultrasonic\delete-user-api`) |
| Firmware (team repository) | https://github.com/JKyle-N/Smart-Irrigation |

---

## 2. Architecture

```
                         GitHub Pages (static files: index.html, style.css, script.js, firebase-config.js)
                                              │  loaded by
                                              ▼
  ┌───────────────────────────── a browser (any number of them) ─────────────────────────────┐
  │  Firebase JS SDK (compat 12.10.0): Auth (email/password) + Realtime Database (live sync)  │
  └───────────────────────────────────────────┬──────────────────────────────────────────────┘
                                              │ websocket (long-polling fallback)
                                              ▼
              ┌──────────── Firebase Realtime Database (smart-irrigation-web2) ────────────┐
              │ irrigation/live         ◄── ESP1 PUTs its report (once a minute, + on request) │
              │ irrigation/commands     ◄── browsers push requests; ESP1 GETs the newest 10    │
              │                             every 3 s and PATCHes each one's status            │
              │ irrigation/manual       ◄── Manual/Test hold {seq, want}: ESP1 GETs every 3 s  │
              │ irrigation/testHold     ◄── hold-to-run {seq, bit, want}: ESP1 GETs every 1–3 s│
              │ irrigation/viewer       ◄── refreshAt: ESP1 GETs every 6 s, then reports       │
              │ irrigation/logRequest   ◄── "Upload from the rig": ESP1 GETs every 30 s         │
              │ logs/index, logs/files  ◄── ESP1 PUTs SD-card log pieces                       │
              │ irrigation/config/…     website only (crops, column names, auto stage, title)  │
              │ users, accessRequests, presence, activity   website only (accounts)            │
              └──────────────────────────────────┬────────────────────────────────────────────┘
                                                 │ HTTPS REST, one kept-alive TLS connection
                                                 ▼
                       ESP1 (Wi-Fi, often weak: −82 to −89 dBm at the rig; tight memory)
                                                 │ UART
                                       ┌─────────┴──────────┐
                                     Nano                  ESP2 ── pumps, valves, dosing
```

**Why it is built like this**

- **ESP1 can't hold a live (websocket) connection**, so it *polls* small nodes over HTTPS REST on one kept-alive TLS
  session, and *pushes* its report as one JSON document (~5 KB). Everything the website asks of it is a small node it
  polls; everything it says is either its report or a short status on a command row.
- **Memory is ESP1's tightest resource.** A new TLS session needs about 34 KB in two 16.7 KB pieces (§7.10). Nodes ESP1
  reads must stay small; the rules refuse unknown fields on them (`$other: false`).
- **The website is the only place with accounts.** ESP1 signs in with one device account; people sign in on the website.
  Access is decided by the rules from `users/{uid}`, never by the page alone.
- **Firebase holds no secrets of the page.** `firebase-config.js` is public by design (a web config is not a secret). The
  real secrets are the Vercel API's service account (Vercel environment variables) and ESP1's device credentials (its
  `secrets.h` / NVS).

**Timings in one table** (ESP1 18h; the website takes the report pace from `meta.refreshMs`, so a firmware change of
pace needs no website change)

| What | How often | Who sets it |
|---|---|---|
| ESP1's report (`irrigation/live`) | once a minute, idle or busy (`meta.refreshMs` = 60000) | ESP1 `FB_PACE_*` |
| Report on request (Refresh, page opened) | at once, at most every 10 s idle / 30 s while busy | ESP1 `FB_REFRESH_GAP_*` |
| ESP1 reads the command queue | every 3 s, the newest 10 rows, one queued row per read | ESP1 `FIREBASE_COMMAND_POLL_MS` |
| ESP1 reads the Manual/Test hold | every 3 s | ESP1 |
| ESP1 reads a hold-to-run press | every 1–3 s (faster while a press is held) | ESP1 `TEST_HOLD_POLL_MS` |
| ESP1 reads refresh requests | every 6 s | ESP1 `FB_VIEWER_POLL_MS` |
| ESP1 reads log requests | every 30 s | ESP1 `FB_LOGREQ_POLL_MS` |
| "Current" report | younger than 2 × pace + 15 s, at least 90 s (135 s at the 1-minute pace) | website `esp1LinkWindowMs()` |
| "Connected" | a current report **or** an answer from ESP1 within the same window | website `esp1Online()` |
| Link ping, automatically | at most once a minute for all open pages, only while the report is overdue | website `LINK_PING_EVERY_MS` |
| Manual/Test keep-alive | every 20 s against ESP1's 60 s lease | website / ESP1 |
| Command cooldown | 10 s between normal commands from one page (stops exempt) | website `COMMAND_COOLDOWN_MS` |
| Page timers | every 1 s (ages, countdowns, freshness, pings) and every 15 s (re-check every button, tab access) | script.js end |
| Today's SD log on the website (Plan B) | every hour, and 3 min after a run's receipt or a fault (≥ 15 min apart) | ESP1 Plan B `log_sync.h` |

**ESP1 Plan B** (`ESP1`, *web v.4 (2026-12-02 Plan B + link fix 2 + live, fixes 3, AC on)*, to be flashed) changes
ESP1's side of this table. While a page is on screen (it beats `irrigation/viewer/at`): a report every 10 s (15 s while
busy), and the reads as above. While no page watches: one report a minute; Manual/Test every 15 s, hold-to-run every
30 s and log requests every 60 s (`QUIET POLLS`, only an open page writes them), read at once when a page's first beat
arrives; the command queue stays every 3 s (only whether anything waits) and refresh requests every 6 s. Measured on a
PC with the real firmware (26 Nov 2026): 37-38 small requests a minute with nobody on the website (56.5 before the quiet
polls), about 56-60 with a page open.

---

## 3. Files: where everything is

```
Sugian Firm\                                     (OneDrive, shared by the team)
├─ WEBSITE_REFERENCE_for_ChatGPT.md              older reference (18 Nov), kept for its drawings and firmware history
├─ Firmware_Backup_before_*\, Backup_before_*\   dated snapshots taken before each change (firmware and website)
├─ _Archive_Website_2026-11-18\                  old and duplicate web files, history only (has its README)
└─ web v.4 pure ultrasonic\                      ★ the current generation
   ├─ Website\                ★ THE LIVE WEBSITE (firebase deploy --only hosting → citu-smart-irrigation.web.app;
   │                            git → github.com/Jmhatake123/Website keeps the source)
   │  ├─ index.html           every screen, tab, panel, label, info text and Help entry
   │  ├─ style.css            every colour, font, layout, breakpoint and animation
   │  ├─ script.js            all behaviour: Firebase, access, rendering, commands, the link to ESP1
   │  ├─ firebase-config.js   the public Firebase web config + DELETE_USER_API_URL (public by design)
   │  ├─ firebase-config.example.js
   │  ├─ firebase-rules.json  ★ the Realtime Database security rules (deployed separately, §15)
   │  ├─ firebase.json, .firebaserc   Firebase CLI settings (project smart-irrigation-web2; hosting = site
   │  │                       citu-smart-irrigation: what is published, /app, headers)
   │  ├─ manifest.webmanifest, icons\, favicon.ico   the app's name and icons (26 Nov 2026)
   │  ├─ sw.js, offline.html  the offline page when a page can't load at all (nothing else is cached)
   │  ├─ app.html             the download page, /app (its APK link forwards to ..\Android_App\download-site on Vercel)
   │  ├─ .well-known\assetlinks.json   tells Android the app and the site belong together (the app's key)
   │  ├─ README.md            the public README on GitHub, with a dated list of features (not published)
   │  ├─ github-pages-redirect\   the old GitHub Pages address: forwards every link to the new one
   │  └─ .github\workflows\static.yml   GitHub Pages: publishes only github-pages-redirect\ on every push to main
   ├─ Android_App\            the Android app (Trusted Web Activity), its build script and SIGNING KEY (§15.5)
   ├─ Website_Reference_FINAL.md   ★ this file
   ├─ Smart_Irrigation_System_Reference_FINAL.md   the whole-system specification (firmware, hardware, website)
   ├─ Website_Dev\            the simulator: Firebase emulators, a fake ESP1, browser and rules tests (§14)
   ├─ delete-user-api\        the Vercel function that deletes a person's login (§15.4)
   ├─ ESP1\  ESP2\  Nano\  shared\   firmware (PlatformIO). ESP1 here = build 18h, the one on the rig.
   ├─ ESP1\             ESP1's next build: 18h + link rescue + today's log kept on the website (NOT flashed)
   └─ docs\                   drawings used by the guides
```

**Inside the website repository**

| File | What it holds | Notes |
|---|---|---|
| `index.html` | All markup: the sign-in screens, the sidebar, the top bar, the banners, every tab (`<section class="view" id="…">`), every panel (`<article class="panel">`), the Help tab, the icon sprite (`<symbol id="si-…">`), the info popover, the contributors dialog. A small inline script in `<head>` applies the saved theme and display mode before the first paint. | Static text and ids live here; JavaScript finds elements by id. |
| `style.css` | Two colour themes (`:root[data-theme="light"\|"dark"]`), the farm design shared by both display modes, Simple-only and Complete-only rules (`:root[data-mode=…]`), the system picture, animations, breakpoints. | The newest rules are at the end (19 Nov 2026 block). |
| `script.js` | Everything that moves. One file, no modules; functions are global. Sections are marked with `/* ---- Title ---- */` headers (Appendix A lists them). | Starts with the "dashboard contract": every command and its payload. |
| `firebase-rules.json` | Who may read and write each database path, and the shape of what is written. | The security boundary (§11). |
| `firebase-config.js` | `firebase.initializeApp` settings and `window.DELETE_USER_API_URL`. | Public. |

**Load order** (bottom of `index.html`): `firebase-config.js` → Firebase app / auth / database (compat 12.10.0, from
gstatic.com, each with an SRI `integrity` hash) → `script.js`. The IBM Plex Sans / Mono fonts come from Google Fonts.

---

## 4. Definitions

Words used on the site, in the code and in this file, A to Z. The function or field that implements each is in
`code style`.

- **1-hour access** (`users/{uid}/tempAccessUntil`): an operator's grant that gives an approved account everything a
  Sub-operator has, for one hour. Ends by itself; re-checked every 15 s (`hasTempAccess()`).
- **Access levels**: what an account may do: approval, Control, zone editing, 1-hour access, Sub-operator, operator
  (§5).
- **Access request** (`accessRequests/{uid}/{kind}`): an account asking for approval, to be unrestricted, for zone
  editing or for Control. Operators answer them in User Management.
- **Actuations / pumps and valves allowed** (`diagnostics.actuationsDisabled`): ESP1's master switch. Off = nothing
  runs, not even the schedule, until someone switches it back on (even after a restart). Readings, logging and the
  website carry on. Commands `DISABLE_ACTUATIONS` / `ENABLE_ACTUATIONS`; at the rig, Settings > Enable Actuations.
- **Answer** (19 Nov 2026): ESP1's status on a command row: any status other than `queued` and `withdrawn`, written only
  by ESP1's device account, with Firebase's own time in `updatedAt`. A recent answer is proof that ESP1 is connected.
- **Approved**: an account an operator has let in (`users/{uid}/status = "approved"`). On its own it can only look.
- **Auto stage** (19 Nov 2026, Complete mode): an optional counter on a column that moves its growth stage on by itself
  by each stage's **Days** in the crop profile (`irrigation/config/zones/{id}/autoStage`, §8.3).
- **Backup operator** (also "the backdoor"): the second of the two fixed operator accounts (`BACKUP_OPERATOR_UID`). The
  page never shows or names it in User Management.
- **Blocked** (`status: "disabled"`): an account an operator has shut out. It sees only "Access blocked".
- **Booster pump**: the AC pump that pushes water from the mixing tank through a column's valve into its soil.
- **Busy (link mode)** (`meta.linkMode = "busy"`): ESP1 is running, warming up, exercising a pump, has a forced run
  armed, a dosed tank waiting, or a watering window open or opening within 10 minutes. It then answers a Refresh at most
  every 30 s and holds the SD log upload.
- **Column** (A, B, C): one soil bed with its own probe and valve. Also called a zone. Column C is switched off on this
  rig.
- **Command / command row** (`irrigation/commands/{id}`): a request from the website to ESP1: `{type, payload,
  status, source:"dashboard", requestedAt, byName?}`. Life cycle §7.5, catalogue §10.
- **Complete mode**: the display mode with every reading, panel and tab (Manual/Test, System, Diagnostics). The other
  is Simple mode. A per-browser choice (`localStorage.uiMode`).
- **Connected / online** (`esp1Online()`, 19 Nov 2026): ESP1's report is current, **or** ESP1 answered a command row
  within the same window. The owner's rule: *offline only if not connected; connected with an old report counts as
  online*. Opposite: **not connected** (nothing from ESP1 for about 2 minutes).
- **Control access** (`users/{uid}/controlAccess`): lets an approved account use the Controls tab, Diagnostics and
  Emergency stop.
- **Cooldown**: 10 s between two normal commands from the same page (`COMMAND_COOLDOWN_MS`). Stops skip it.
- **Crop profile**: a crop's growth stages and, for each, its N, P, K, pH, EC, moisture, **Days** and notes. Seven
  built in (Pechay, Kangkong, Sitaw, Talong, Siling Labuyo, Kamatis, Basil); privileged accounts can change them and add
  their own (`irrigation/config/crops`). Website only: ESP1 never reads them.
- **Current report** (`deviceIsFresh()`): ESP1's last report is younger than `max(2 × meta.refreshMs + 15 s, 90 s)`.
  Opposite: **stale** (an old report): its numbers are shown as "last known", pumps never as running.
- **Day plan**: single days set to Manual or Automatic for a column, up to about two months ahead, overriding its
  Operation (ESP1 firmware of 18 Nov 2026, `zones.{id}.plan`).
- **Days** (crop profile stage): how long a stage lasts. The auto stage needs it on every stage of the crop; 0 skips a
  stage.
- **Default** (Soil moisture lines, 19 Nov 2026 wording): a column's Soil start / Too wet follows the System tab's
  value instead of its own. Was "Same as the System tab".
- **Device account**: ESP1's own Firebase login (`ESP1_DEVICE_UID`). The only writer of the report, of command answers
  and of the logs.
- **Emergency stop** (`EMERGENCY_STOP`): every pump and valve off at once, ESP2's power cut. Stays stopped until
  someone returns it to normal (`ESTOP_RECOVER`, here or at the LCD). Never held back by the lock or the cooldown; not
  sent while ESP1 isn't connected.
- **ESP1, ESP2, Nano**: the rig's three boards (§1).
- **Fault (held)** (`diagnostics.fault.held`): a problem that stopped the rig and waits for a decision. The red banner
  offers ESP1's recovery choices (`RECOVER {action: hold | release | irrigate | normal}`) and a snooze (`ACK_FAULT`).
- **Fertigation / irrigation**: watering with nutrients / plain water.
- **Fertigation gap**: how far a nutrient reading may fall below its target before ESP1 adds nutrients (System tab).
- **Forced run** (`FORCE_RUN`): "Water a column now": a run outside the schedule with a chosen amount of water and
  optional nutrients, after a countdown (0–300 s) during which it can be cancelled (`CANCEL_FORCE`).
- **Hold-to-run test** (Manual/Test, `irrigation/testHold`): a pump or valve runs only while the button is held, at
  most 15 s, with ESP2's own dead-man timer behind it.
- **Link mode / pace** (`meta.linkMode`, `meta.refreshMs`): how often ESP1 reports, as ESP1 publishes it.
- **Link ping** (19 Nov 2026): `RECOVER {action:"ping"}`, a command row whose only purpose is to be answered (§7.3).
- **Lock** (rig lock, `diagnostics.system.lcdLocked`): locks the website's controls and the rig's buttons together.
  Stops still work; automatic watering carries on. Commands `LCD_LOCK {action: lock | unlock}`; at the rig, Settings >
  Lock Screen, and UP + DOWN to unlock.
- **Manual (Operation)**: a column takes readings only; no scheduled watering. Opposite **Automatic**: it waters at its
  watering times when its soil is drier than its Soil start.
- **Manual hold** (`irrigation/manual`, `diagnostics.webManual`): the Manual/Test tab's claim on the rig. While held, ESP1
  starts no automatic run. ESP1 grants it from an idle rig and keeps it for 60 s per keep-alive (§7.6).
- **Manual/Test**: the Complete-mode tab that drives the hardware directly, behind a warning gate.
- **Mixing tank**: where water and nutrients are mixed before the booster pump sends them to a column.
- **Operator**: one of the two fixed accounts (`OPERATOR_UIDS`) that can do everything, including User Management.
- **Pending**: a new account waiting for approval. Sees only the waiting page.
- **Plan B** (19 Nov 2026): ESP1's next firmware (`ESP1`), not on the rig yet: link rescue + today's log kept on the
  website by itself (§16.3).
- **Pong**: Plan B's answer to a link ping: `pong|<state>|<manual hold>|<largest memory block>|<uptime s>`.
- **Presence** (`presence/{uid}`): which accounts have the site open (User Management shows online / idle).
- **Privileged**: an operator, a Sub-operator, or an account with 1-hour access. Can use Manual/Test, System, crop
  editing, the rig lock and the SD logs.
- **Proof** (19 Nov 2026, `payload.proof`): the id of a command row ESP1 answered in the last 3 minutes, sent with a
  stop while ESP1's report is old, so the rules accept the stop.
- **Pump exercise** (`RUN_PUMP_TEST`, `SET_EXERCISE`): ESP1 runs each AC pump briefly every 2 days (1–10 s) so it
  doesn't seize; it can also be run by hand.
- **Pump selector**: a servo that turns a valve between the transfer side and the booster side.
- **Refresh**: the top-bar button that asks ESP1 for a report now and checks the link (§7.4).
- **Rejected / Restricted**: an account an operator turned down, or took back to look-only. Both see the waiting page.
- **Report / snapshot** (`irrigation/live`): ESP1's full state, as one JSON document it PUTs (§9.2).
- **Reservoir**: the main water tank. **Reservoir pause**: below this level (18–50 %, default 18 %) ESP1 starts no run.
- **Rig default (watering window)**: the time built into the firmware for a column: 06:00–08:00 for every column since
  ESP1 of 30 Nov 2026 (before it, B 08:00–10:00). The page names the window a column on its default reports
  (`defaultWindow()`), so it shows the rig's own either way.
- **Saved setups**: named copies of a column's settings form, kept on the website (`savedSettings`), to load later.
- **SD card log**: ESP1's CSV file of everything it does, one file a day (`yyyymmdd.CSV`): timestamp, source, event
  type, detail.
- **Simple mode**: the default display mode: the essentials in big plain words, a drawn picture of the system, the
  technical tabs left out (§8.0). Presentation only: same data, same controls.
- **Soil start** ("Water when drier than"): a column is watered at its watering times only when its soil moisture is
  below this. **Too wet**: above this the card warns (it stops nothing). Both have a System-tab default and may have a
  per-column value.
- **Sub-operator** (`users/{uid}/subOperator`): an approved account with the privileged tier for good (until taken back).
- **Targets** (N, P, K in ppm, pH): the levels ESP1 aims for when it adds nutrients to a column.
- **Tank check** (`diagnostics.tankCheck`): ESP1 asks a person to confirm the mixing tank is fine before scheduled
  watering goes on (`TANK_CHECK_OK`, or SMS TANKCHECK,OK).
- **Timed test** (`TEST_PULSE`): one pump or valve on for 1–15 s (Manual/Test).
- **Transfer pump**: the AC pump from the reservoir to the mixing tank.
- **Website title** (19 Nov 2026, `irrigation/config/site`): the farm's name and the line under it at the top left.
  Only the two operator accounts can change it.
- **Withdraw**: take back a command row that ESP1 hasn't read yet (status → `withdrawn`). Stops can't be withdrawn.
- **Zone editing access** (`users/{uid}/zoneEditAccess`): lets an approved account change column cards (switch,
  rename, settings, crop and stage, auto stage).


---

## 5. Accounts and access: who sees and does what

**An account** is a Firebase Authentication login (email + password, open sign-up, password reset by email) plus a
record `users/{uid}` = `{name, email, status, createdAt, controlAccess?, zoneEditAccess?, subOperator?,
tempAccessUntil?, kickToken?}`. Approval and grants live in the database, never in Auth claims, and **the rules read
them on every request**: the page's own checks are only for clear messages.

**The functions that decide** (script.js, section *Accounts and access levels*): `currentUserIsSignedIn()`,
`isOperator()` (one of `OPERATOR_UIDS`), `isApprovedUser()`, `hasTempAccess()`, `canAccessPrivilegedTabs()`,
`hasControlAccess()`, `hasZoneEditAccess()`, `canSetAcVoltage()`, `canEditCrops()`.

| Tier | How someone gets it | Sees / can do |
|---|---|---|
| Not signed in | — | Sign in / Create account / Reset password only |
| **Pending**, **Rejected**, **Restricted** | sign-up (always pending); an operator rejects or restricts | the full-screen waiting page (`#waitingScreen`) with "Ask for approval" (or "Ask to be unrestricted"); no rig data (the rules refuse it) |
| **Blocked** (`status: "disabled"`) | an operator blocks | "Access blocked" (`#blockedScreen`) and Sign out |
| **Approved** (look only) | an operator approves | Dashboard, Zone profiles (cards read-only), Controls (only the request for Control), Help; Refresh and the link ping |
| + **Control** (`controlAccess`) | asked on Controls, an operator gives it | + the Controls tab, Diagnostics, Emergency stop, the fault banner's choices |
| + **Zone editing** (`zoneEditAccess`) | asked on Zone profiles, an operator gives it | + column cards: switch, Rename, Edit settings, crop and stage, auto stage |
| **1-hour access** (`tempAccessUntil`) | an operator, "Give 1-hour access" | Control + zone editing + **Manual/Test**, **System** (with AC limits), the rig lock, crop editing, the SD logs. Ends by itself. |
| **Sub-operator** (`subOperator: true`) | an operator, "Make Sub-operator" | the same as 1-hour access, without an end |
| **Operator** (2 fixed UIDs) | hard-coded | everything + **User Management** + the **Website title** (System). The second UID is the hidden backup. |
| ESP1 device account | hard-coded UID | writes the report, command answers, the logs; reads what it must. Never listed in User Management. |

**Tabs and panels by tier** (shown or hidden by `refreshOperatorUI()` every 15 s and on every account change; the tab
click handler refuses a view again as a second check; Simple mode leaves out the three Complete-only tabs on top)

| | Approved | + Control | + Zone editing | Privileged (Sub-op / 1-hour) | Operator |
|---|---|---|---|---|---|
| Dashboard | ✓ | ✓ | ✓ | ✓ | ✓ |
| Zone profiles | read-only | read-only | editable | editable + crop editing | editable + crop editing |
| Controls | request panel | ✓ | request panel | ✓ | ✓ |
| Diagnostics (Complete) | — | ✓ | — | ✓ (+ SD logs) | ✓ (+ SD logs) |
| Manual/Test (Complete) | — | — | — | ✓ | ✓ |
| System (Complete) | — | — | — | ✓ | ✓ + **Website title** |
| User Management | — | — | — | — | ✓ |
| Help | entries for its level (`data-for`) | | | | |

**Requests and decisions.** An account asks with `accessRequests/{uid}/{approval | unrestrict | zones | control}` =
`{state: "waiting" | "declined", at}` (`sendAccessRequest()`, `withdrawAccessRequest()`). Operators see the requests at
the top of User Management (and a toast, `announceNewRequests()`), and answer them (`answerAccessRequest()`). A
status change takes away every grant and answers every request (rules agree).

**Sign them out** (`kickToken`): an operator stamps a number on the account; its open pages sign out when they see a
newer one, and the account clears it (the rules let the owner clear, never set, its own `kickToken`).

**Delete**: removes the login (through the Vercel API, §15.4) and `users/`, `presence/`, `activity/` of that account.

---

## 6. Life of the page

**Before the first paint.** An inline script in `<head>` reads `localStorage.theme` (light / dark, default light) and
`localStorage.uiMode` (simple / complete, default simple) and sets `<html data-theme data-mode>`, so the page never
flashes the wrong look.

**Start-up** (the last lines of script.js): `initModeSwitch()`, `initSimpleDiagram()`, `syncDoseToggle()`,
`syncDashPlanToggle()`, `renderZonesUI()`, `renderCropLibrary()`, `updateDashboard()`, `renderCommandHistory()`,
`syncControlAvailability()`, `initInfoIcons()`, then **`initializeFirebase()`**:

1. `firebase.initializeApp(config)`; `auth.onAuthStateChanged(user => …)`.
2. Signed in → `attachUserStatusListener()` watches the account's own `users/{uid}` (status, grants, kick) and decides
   the screen: blocked, waiting, or the app. `renderAccountStatus()`, `syncTakeover()`, `syncAccountBadge()`.
3. Approved → **`attachDatabaseListeners()`**:
   - `.info/serverTimeOffset` → `serverTimeOffsetMs`, so `serverNow()` is Firebase's clock, not this PC's (a PC clock
     hours off has happened on this project, and on 19 Nov this PC ran ~11 h slow).
   - `.info/connected` → `firebaseConnected` (this browser's own link).
   - `irrigation/live` → `liveData` → `updateDashboard()` (which calls every renderer) + the connection line, the
     controls, and `syncRefreshProgress()`.
   - `irrigation/commands` (the newest 25) → `commandRows` (everything) and `commandData` (without link pings) →
     `syncLinkPings()`, `syncRefreshProgress()`, `syncFreshness()`, `renderManualHold()`, `renderCommandHistory()`,
     `announceCommandReplies()`, the panels' own result lines, the forced-run countdown, Up next, the controls.
   - `irrigation/config/zones` → `activeZones` (name, crop, stage, saved setups, auto stage) → `renderZonesUI()`.
   - `irrigation/config/crops` → `cropOverrides` → the zone cards and the crop library.
   - `irrigation/config/site` → `siteConfig` → `applySiteTitle()` (19 Nov 2026).
   - For operators also: `users` (User Management), `accessRequests`, `presence`, `activity`.
   - For the privileged tier: `logs/index` (the SD logs list, `syncLogsListener()`).
4. Signing out detaches every listener (`detachDatabaseListeners()`), releases a manual hold first
   (`releaseHoldsThenSignOut()`), and clears per-account drafts.

**Timers** (end of script.js)

- **Every 1 s:** `syncFreshness()` (redraws when ESP1's report becomes old or ESP1 stops answering), the report's age,
  `syncAutoRefresh()` (Refresh button, the automatic link ping, tidying pings), `nudgeFirebaseReconnect()`,
  `syncLogsListener()`, `renderLogRequest()` (with *Download today's log*), the forced-run countdown,
  `syncAutoStages()` (every 5 s at most), Up next, the fault banner, the tank check, the Simple dashboard.
- **Every 15 s:** the age again, `syncControlAvailability()` (re-checks every button), `refreshOperatorUI()` (so a
  1-hour grant ends on time), and the warning on command rows queued for too long.
- **Visibility:** coming back to the front asks ESP1 for a report and restarts a slow Firebase reconnect; while the
  tab is hidden, animations pause (`.page-hidden` on `<html>`).

**State kept in memory** (not exhaustive): `liveData` (the last report), `commandRows` / `commandData`,
`activeZones`, `cropOverrides`, `siteConfig`, `logsIndex`, `myAccountStatus` and the grants, `zoneDrafts` (open
editors survive the cards being rebuilt), `sentCommands` (rows this page sent, to announce their answers),
`myLinkPings`, the refresh progress, the manual hold state.

---

## 7. The link to ESP1, in full

### 7.1 ESP1's report: `irrigation/live`

ESP1 PUTs one JSON document (about 5 KB) once a minute, and at once when asked (Refresh, a page opening) or when
something urgent happens (a fault, a refusal, the manual hold changing). The fields the website reads are in §9.2. The
website never writes this node; the rules let only the device account write it.

`meta.updatedAt` is Firebase's own time of the last report. `meta.refreshMs` is the pace ESP1 promises (60000 on
18g/18h), `meta.linkMode` is `idle` or `busy`.

**Live while watched (23 Nov 2026; ESP1 `web v.4 (2026-11-23 Plan B + link fix + live)`, not flashed yet).** While a
page is open and on screen it writes `irrigation/viewer/at` every 30 s (`beatViewer()`, `VIEWER_BEAT_MS`). ESP1 reads
`irrigation/viewer` every 6 s anyway; a new `at` makes it report every **10 s** (15 s while busy) for 75 s after the last
beat it saw, and soon after its state or a pump changes; it says so with `meta.watched: true` and the pace in
`meta.refreshMs`, so every threshold below follows by itself. With nobody watching: once a minute, as before. Older ESP1
builds ignore `at`.

### 7.2 Current report vs connected (19 Nov 2026)

Two separate questions:

| Question | Function | True when | Used for |
|---|---|---|---|
| Are the numbers current? | `deviceIsFresh()` | `serverNow() − meta.updatedAt < esp1LinkWindowMs()` = max(2 × refreshMs + 15 s, 90 s) (135 s at the 1-minute pace) | how readings are shown: current, or "last known"; pumps never shown running and the picture grey when not current |
| Is ESP1 connected? | `esp1Online()` | `deviceIsFresh()`, **or** the newest ESP1 answer on any command row (`esp1AnswerAt()`) is younger than the same window | **every gate**: controls, stops, Manual/Test, the tank check, the SD log request, Save to rig |

Why: on 18–19 Nov ESP1's ~5 KB report was the request that failed (weak Wi-Fi, little memory) while ESP1 could still
read the queue and answer each row with ~100 bytes. The owner's rule: *decide ESP1 is offline only if it isn't
connected; connected with an old report counts as online.*

**What the page says** (`syncConnection()`, `simpleSituation()`, `liveAgeText()`)

| State | Top bar | Simple status card | Age line |
|---|---|---|---|
| report current, on time | green "Live system connected" | the rig's own state | "Snapshot received 20 s ago · every 1 min" |
| report current but late (`deviceDelayMs()`) | amber "Connected, but ESP1's reports are late" | the rig's own state | |
| **connected, report old** | amber "ESP1 connected · its full report is late" | "Connected, report delayed" | "Snapshot received 9 minutes ago · ESP1 answered 12 s ago" |
| not connected | red "ESP1 isn't connected" | "Controller not connected" | "Snapshot received 43 minutes ago" |
| this browser offline | red "This browser has lost its connection" | "Connection lost" | |

`esp1HeardText()` gives "last heard from N minutes ago" for messages. Diagnostics shows the same in its summary.

### 7.3 The link ping (19 Nov 2026)

**What:** a command row `{type: "RECOVER", payload: {action: "ping"}, status: "queued", source: "dashboard",
requestedAt}`. On every ESP1 build so far, `firebasePollCommands()` marks it `received` (core 0, on the 3 s poll) and
`firebaseCommandTick()` refuses it with no effect: "no held fault to recover from" (or, during a held fault, "action
must be hold/release/irrigate/normal"). No LCD, no SD row, no event, no extra report: two PATCHes of ~100 bytes on the
connection ESP1 already has. **ESP1 Plan B** answers it `completed` with
`pong|<state>|<manual hold>|<largest memory block>|<uptime s>` (e.g. `pong|IDLE_STATE|held|16372|10041`), which the page
uses for the Manual/Test hold (`parsePong()`, `newerPong()`).

**When the page sends one** (`sendLinkPing()`, never through `queueCommand()`: no cooldown, toast or activity entry)

- with every **Refresh** press (§7.4);
- **automatically** (`syncAutoRefresh()`, every 1 s it checks): only while the page is visible, ESP1's report is
  overdue (older than one interval + 30 s), nothing answered in the last minute, and no ping is pending (from any
  page). So at most one ping a minute **for all open pages together**, and none at all while reports arrive on time.

**Housekeeping** (`syncLinkPings()`, from the commands listener and the 1 s tick, at most every 5 s)

- a ping ESP1 hasn't read is **withdrawn** (status `withdrawn`): the page's own after 20 s (`LINK_PING_WAIT_MS`),
  anyone's after 60 s, so ESP1 skips it later and they never pile up while ESP1 is away;
- a ping ESP1 has finished with (`rejected` / `completed`), or a withdrawn one, is **deleted** 2 minutes later
  (`LINK_PING_KEEP_MS`) by any page;
- never one ESP1 is still answering (`received`): its last status would land on a missing row (a type-less row; any page
  may delete those, they are only ever ESP1's late answer to a deleted row).

**Hidden from people:** `isLinkPingRow()`; `commandData` excludes pings and type-less rows, so Command status, toasts,
panel results and Up next never see them.

**Rules** (§11): any approved account may create a queued ping (even while the rig is locked), withdraw it, and delete
it once ESP1 has finished with it. Nothing else can be dressed as a ping.

### 7.4 Refresh: a request with an answer, like Manual/Test (19 Nov 2026)

The owner: *"make the refresh button request to the rig more like manual/test way, but don't show on LCD; in
refreshing it must request data from the rig; less heavy work for ESP1."*

`requestRefresh()`:

1. writes `irrigation/viewer/refreshAt` = Firebase time (ESP1 polls it every 6 s and sends a report at once: at most
   every 10 s idle, 30 s busy) **and** sends a link ping (answered within ~3 s);
2. re-reads `irrigation/live` at once, so the page is current before ESP1 answers;
3. `syncRefreshProgress()` (on both listeners) shows **"ESP1 answered in 2.1 s: it's connected. Its report follows…"**
   as soon as any ESP1 answer newer than the press arrives, then **"Fresh report from ESP1 in 8.4 s"** when the report
   lands;
4. after 20 s (45 s busy), `finishRefresh()` says either *"ESP1 is connected (it answered in 2.1 s), but its full report
   didn't get through: often weak Wi-Fi or low memory at the rig. The controls work; the numbers are from its last
   report."* or *"No answer from ESP1 in 20 s: it isn't connected to Firebase (last heard from 43 minutes ago). If this
   lasts, restart ESP1 at the rig: the power, or its LCD menu."*

**Automatically:** ESP1's own report every minute is the automatic refresh (every 10 s while a page watches, §7.1). The
page asks for one extra report when it opens or comes back to the front; it **no longer** asks for more when one is
overdue (that added load exactly when ESP1 was struggling): it pings instead (§7.3). The rule takes `refreshAt` only
within the last minute and at most every 2 s. A report counts as **late** (`deviceDelayMs()`) only past one interval plus
max(interval, 30 s): 120 s at the 1-minute pace, 40 s at the live pace (30 s since 23 Nov; it was 5 s).

### 7.5 Commands: from a click to ESP1's answer

```
page: queueCommand(type, payload, options)          rules: may this account create this row?
  └─ push {type, payload, status:"queued", source:"dashboard", requestedAt:<server time>, byName?}
ESP1 (every 3 s): GET the newest 10 rows → the oldest still "queued" → PATCH status "received", detail "master validating"
ESP1 core 1: checks it like the LCD would → PATCH "accepted" (started, more to come) / "completed" / "rejected" / "failed"
page: the commands listener → announceCommandReplies() (a toast for rows this page sent) + the panel's own line + history
```

**`queueCommand()` checks, in order** (each with its own message): signed in · approved · Edit zones (`SET_COLUMN`) or
Control (everything else) · privileged (`operatorOnly` types) · not locked (except the stops, `ACK_FAULT`, `LCD_LOCK`)
· a stop needs ESP1 connected (`stopOfflineReason()`) · this browser online · a few types ask first when ESP1 isn't
connected (`OFFLINE_CONFIRM_TYPES`: ENABLE_ACTUATIONS, RECOVER, ESTOP_RECOVER, REBOOT) · a normal command needs ESP1
connected · the 10 s cooldown (stops exempt). A stop sent while ESP1's report is old carries `payload.proof` (§7.2).

**Statuses:** `queued` (written by the page) → `received` (ESP1 picked it up) → `accepted` (started; a forced run is
armed) → `completed` | `rejected` (refused, with the reason) | `failed` (started but went wrong). `withdrawn` is written
only by the page, only on a row still `queued`, never on a stop. `detail` holds at most 47 characters
(`explainCommandDetail()` expands the cut-off ones).

**Where answers show:** a toast for the rows this page sent; the panel's own result line (`sendFromPanel()` +
`resultLine()`); the column card (`renderColumnCommandResults()`: since 19 Nov, a save that worked shows nothing in
Complete mode and "Saved on the rig." in Simple mode); the Recent commands list (Complete dashboard, newest 8, plus any
still queued, with Withdraw); the forced-run countdown.

**Old queued rows:** ESP1 runs a queued row whenever it next reads it, however old. Rows queued for over 30 s say so and
offer Withdraw (`QUEUED_WARNING_MS`).

**Rows ESP1 never finished (23 Nov 2026):** ESP1 answers a `received` row within seconds; one still `received` after
3 minutes (`RECEIVED_ANSWER_MAX_MS`) lost its answer (ESP1 restarted in between). `commandStillPending()` is what every
control waits on: `queued` always, `received` only for those 3 minutes. Command status shows such a row, and one
`accepted` over an hour ago (`UNFINISHED_ACCEPTED_MS`), as **"no final answer"**. Before, such a row kept "I checked the
tank" off until 25 newer commands pushed it out of view, and the pumps-and-valves and column switches on "Sending…" until
a reload.

### 7.6 Manual/Test: the manual hold, hold-to-run, and "granted when connected"

- Entering the tab (and every 20 s while there) writes `irrigation/manual = {seq: <whole seconds>, want: true}`
  (`requestManualHold()`, `writeManualHold()`); leaving, signing out or closing writes `want: false`
  (`releaseManualHold()`; only the page that asked releases). ESP1 polls it every 3 s; a new `seq` is a keep-alive for
  its **60 s lease**.
- ESP1 grants the hold only from an idle rig, no fault held, no forced run armed, no test running, nobody in its LCD
  menu; it publishes `diagnostics.webManual = {state: idle | held | refused | revoked, reason?, secondsLeft?}`. While held,
  ESP1 starts no automatic run. A person at the LCD can take control back (`revoked`).
- **The gate** `#mtGate` ("This tab runs the hardware directly") stays until **Proceed**; the note `#mtHoldNote` says what
  ESP1 decided (`renderManualHold()`, `manualHoldState()`).
- **19 Nov 2026, the owner: "make it granted, even if it has no latest snapshot".** While ESP1 is connected but its
  report is old, the page treats the hold as granted: the note says *"Manual mode granted: ESP1 is connected (it
  answered 4 s ago). Its full report hasn't come through yet … ESP1 still checks every test itself and refuses one it
  can't run."*, and the tests are usable. With Plan B, the ping's `pong` carries the real hold state, which then wins.
  Only when ESP1 isn't connected does it say *"ESP1 is offline: last heard from … Your request stays in place, and ESP1
  grants it as soon as it is connected again (if the rig is idle)."*
- **Hold-to-run** (`irrigation/testHold = {seq: <ms>, bit, want}`): refreshed every ~1.2 s while the button is held;
  ESP1 drops the relay 4 s after the last refresh and caps a press at 15 s; ESP2's own 400 ms dead-man stands behind it.
  Buttons ESP1 would refuse are off, with the reason (`holdBlockReason()`).
- Timed tests, pump exercises, the flow meters and the pump selector are ordinary commands (§10).

### 7.7 The rig lock

`LCD_LOCK {action: lock | unlock}` (privileged; the row carries `byName`, the sender's own name, checked by the rules).
ESP1 publishes `diagnostics.system.lcdLocked`. While locked the rules refuse every new row except the stops,
`ACK_FAULT`, `LCD_LOCK` and link pings, and refuse starting a manual hold or a hold-to-run press; the page switches
those controls off and says why (`LOCKED_TITLE`). Automatic watering carries on. At the rig: Settings > Lock Screen, and
UP + DOWN together to unlock. The lock switch needs a current report (it must know the present state).

### 7.8 The SD card logs

- ESP1 writes a CSV a day on its SD card. It sends a day to Firebase as `logs/files/<yyyymmdd>/<nnnn>` (text pieces of
  6 KB) with `logs/index/<yyyymmdd> = {state: uploading | done | failed | missing, size, chunks, partial, at, sync?}`.
  Firebase keeps 14 days. Only the privileged tier can read them (they hold SMS texts and phone numbers).
- **Upload from the rig** (Diagnostics): `irrigation/logRequest = {day, at}` (`sendLogRequest()`). ESP1 polls it every
  30 s. Only while ESP1 is connected and idle with nothing running (`logRequestBlockReason()`): the upload shares ESP1's
  memory and connection with its report. A megabyte takes about 2–3 minutes. An upload stuck at "uploading" for 16 min
  says it stopped (`logUploadStalled()`).
- **Download** joins a day's pieces in number order (only the first `chunks` of them when the index says how many) and
  saves `<yyyymmdd>.CSV` (`downloadLog()`).
- **Download today's log** (19 Nov 2026, `#logTodayBtn`, `renderLogToday()`): downloads what the website already holds
  for the rig's today, **without asking the rig**, and says how far it reaches and who keeps it up to date. With build
  18h on the rig, today's log is only there after someone pressed Upload from the rig (and 18h re-sends the whole day
  each time). **With Plan B**, ESP1 keeps it there by itself: only the new lines, every hour and 3 minutes after a run's
  receipt or a fault (never closer than 15 minutes), and yesterday's last lines just after midnight; the index then says
  `sync: "auto"` (§16.3).

### 7.9 What ESP1 never reads

`irrigation/config/*` (crops, column names, crop and stage choices, saved setups, auto stages, the website title),
`users`, `accessRequests`, `presence`, `activity`. A column's targets reach the rig only through `SET_COLUMN`, when
someone presses **Save to rig**.

### 7.10 The memory problem found on 18–19 Nov 2026

- The rig (build 18h) went silent from **00:19 to 02:12** on 19 Nov **without restarting** (uptime kept counting), then
  again from 02:12. Its reports showed `diagnostics.firebase.tlsSkips` 7,900 → 15,800, 32.5 KB free, a largest free block
  of 16,372 bytes, Wi-Fi −82 to −84 dBm, on battery; only 36 reports in 2.8 hours.
- A new TLS session needs **two ~16.7 KB buffers** (Arduino core 2.0.17: `MBEDTLS_SSL_MAX_CONTENT_LEN` 16384 for both
  directions) plus handshake memory. 18h opens one only with a 17,000-byte block and 24,000 bytes free. Whenever the open
  connection ends, ESP1 may be unable to open another for a long time, and nothing restarted it: `netHealthTick()` acts
  only when netTask stalls, and a task that skips every request never stalls.
- While locked out like that, ESP1 can't read anything either, so the website (correctly) says it isn't connected, and
  only a restart helps: its power, or its LCD menu. **Plan B** makes ESP1 restart itself after 15 minutes without
  Firebase while idle (§16.3).
- The website's part (§7.2–7.4) covers the other case: ESP1 connected, but its large report failing.


---

## 8. The screens, tab by tab

Appendix E lists every element id in page order, with its words. This chapter says what each part is for, where its
data comes from and what it sends.

### 8.0 Two display modes: Simple (the default) and Complete

- **Simple** shows the essentials in bigger, plainer words, with a drawn picture of the system; the technical tabs
  (Manual/Test, System, Diagnostics) are left out. **Complete** shows every reading, panel and tab. Both share one
  farm-green design (since the owner's second round, 18 Nov 2026).
- **Presentation only:** both modes read the same data and use the same elements, handlers and checks. Simple never has
  its own command buttons and the mode is never written to Firebase.
- **How:** `<html data-mode="simple|complete">`. CSS hides `.complete-only` and `.tab.complete-tab` in Simple mode and
  `.simple-only` in Complete mode. The switch `#modeSwitch` (two `role=radio` buttons, `#modeSimple` / `#modeComplete`,
  arrow keys, Home/End) calls `applyUiMode()`, which saves `localStorage.uiMode`. Switching to Simple while a
  Complete-only tab is open clicks the Dashboard tab, so Manual/Test is left properly (its hold given back). Other open
  windows of the site follow through the `storage` event.
- **Theme:** `#theme-toggle` (sun / moon), `localStorage.theme`, light by default; independent of the mode.

### 8.1 Before you're in

`#loginScreen` with three cards: **Sign in** (`#loginForm`), **Create account** (`#signupForm`: name, email, password;
the account starts *pending*), **Reset your password** (`#resetForm`, sends Firebase's email). Then, depending on the
account: `#waitingScreen` (pending / rejected / restricted: "Waiting for approval", **Ask for approval** or **Ask to be
unrestricted**, Sign out) or `#blockedScreen` ("Access blocked", Sign out).

### 8.2 The frame around every tab

- **Sidebar** (`<aside class="sidebar">`): the brand mark and the **website title** `#siteName` / `#siteSub` (default
  "Pinamungahan Automated Farm" / "Smart Irrigation System"; operators change it on System, §8.7); the tabs (icons from
  the sprite); a note for accounts that have the Complete-only tabs; **Contributors & project** (`#contributorsDialog`).
  At ≤ 900 px the sidebar becomes one row of tabs at the top.
- **Top bar** (`.topbar`): the page title "Smart Irrigation Dashboard" and a line under it; **Refresh** (`#refreshBtn`,
  approved accounts) with its status `#refreshStatus` (§7.4); the mode switch; the theme button; the account badge
  `#accountBadge` (first letter, the full name and address on hover); **Sign out**; the connection line
  `#connectionStatus` with its dot, and the report's age `#liveAge` (§7.2).
- **Emergency-stop bar** `#estopBar` (Control accounts, every tab): the rig lock switch `#lockSwitch` (privileged) and
  **Emergency stop** `#emergencyStopTop`; while ESP1 isn't connected the button is off and `#estopBarNote` says how else to
  stop the rig (the physical cutoff, MODE + BACK on the unit, SMS STOP,ALL).
- **Banners** (top of every tab): the rig lock; the **tank check** (ESP1 waits for someone to confirm the mixing tank:
  **I've checked the tank** → `TANK_CHECK_OK`); the **fault** banner (a held fault in words, ESP1's recovery choices →
  `RECOVER`, "Do nothing for now" → `ACK_FAULT`, Return to normal → `ESTOP_RECOVER`, Switch pumps and valves back on →
  `ENABLE_ACTUATIONS`); account notices.
- **Toasts** `#toastStack`: short messages (`showToast()`, `setCommandStatus()`); 10 s each, shorter when several stack;
  click to dismiss. **Info icons** `.info-icon` open one shared popover `#infoPopover` with `data-info-title` /
  `data-info-text`, and "Read more in Help" when `data-help` names a Help entry.

### 8.3 Dashboard (`#dashboard`)

**The shared cards** (both modes; `renderSimpleDashboard()` on every report and every second, so ages and "unknown" stay
current)

| Card | Shows | Logic |
|---|---|---|
| Status `#sStatus` | one title + one sentence, worst first: no access · connecting · waiting for the first report · this browser offline · **Controller not connected** · **Connected, report delayed** (19 Nov) · attention needed (held fault, emergency stop, tank check, ESP2 lost, Nano silent, clock, battery critical, a run error) · running · testing · attention needed (pumps and valves off, reservoir low, battery low) · getting ready · watering finished · idle | `simpleSituation()` |
| Chips `#sChipLink` `#sChipSolar` `#sChipBattery` | Controller (connected / delayed / not connected), solar power, battery % | stale values say "last known" |
| Reservoir `#sRes`, Mixing tank `#sMix` | level %, about how many litres, a bar; the reservoir pause marked | `renderSimpleTank()`; a missing level says why (`TANK_STATUS_WORDS`) |
| Soil moisture `#sSoil` | each column's crop, %, and a plain state: Switched off · No reading · Being watered · Water being prepared · Needs water (below its Soil start) · Below target (below the crop's moisture) · On target · Moist enough · Too wet | `simpleSoilState()` |
| Irrigation system (picture) `#sDiagram` + `#sDiagramNote` | reservoir → transfer pump → mixing tank (bottles A–C, pH Up / Down, mixer) → booster pump → columns; water moves only on a current report that says that pump runs; the water's surface moves with a spring model; grey and still when the report is old | `buildSimpleDiagram()`, `updateSimpleDiagram()`, `SIMPLE_LAYOUTS` |
| Current activity `#sActivity` | what is running and how far (litres delivered), or idle / unknown | `renderSimpleActivity()` |
| Next watering `#sNext` | the next watering time and why nothing may run | `renderSimpleNext()` (reuses `upNextItems()`) |
| Watering plan `#sPlanCard` | a month calendar: each day, each column Automatic (green) or Manual (amber); Hide/Show remembered (`localStorage.planHidden`) | `renderDashPlan()` |
| More information `#sMore` | temperature, humidity, light, mixing-tank pH and EC, main battery, solar today, second battery | `renderSimpleMore()` |

**Complete mode adds** (`.complete-only`): **Water** (reservoir, mixing tank, refill flow, mixing-tank pH / EC),
**Air and light**, **Main battery** (voltage, charge, current, power, source), **Solar and second battery**, and
**Recent commands** (`#commandStatus` + `#commandHistory`: the newest 8 rows and any still queued, with ESP1's reply,
time, sender and Withdraw; link pings never listed).

Pump lamps never show ON from an old report (`setPumpLamp()`); values say "Unavailable" when missing (`numberText()`).

### 8.4 Zone profiles (`#zones`)

The static HTML has only the heading, `#zoneRequestPanel` (ask for zone editing), the empty `#dynamic-zones-container`
and the crop library. **Each column's card is built in JavaScript** by `renderZonesUI()` (rebuilt often; an open editor
lives in `zoneDrafts`, so it survives).

**A card** (`.zone-block[data-zone="A|B|C"]`)

- **Head:** the column's website name (large; **Rename** changes only the website's name in
  `irrigation/config/zones/{id}/name`, not ESP1's own), "Column A" and the crop line; the **On/Off switch**
  (`#zonePower{id}` → `SET_COLUMN {col, enabled}`, `toggleZonePower()`), and its state.
- **Simple hero** `#sZoneHero{id}`: the big soil moisture %, the plain state, one sentence, the crop and stage, and a bar
  with the Soil start (amber), Too wet and crop (green) marks.
- **Readings** `#zoneReadings{id}` (Hide / Show): soil moisture (Complete: a gauge with the Soil start and crop ticks), N,
  P, K, soil pH, soil EC, the NPK probe's own moisture (Complete), soil temperature. Under each, the crop profile's number;
  a value below it turns red (`.lacking-nutrient`). `updateZoneReadings()`, `zoneMetric()`, `updateSoilEc()`.
- **Compared with** (`#cropSelect{id}`, `#growthStage{id}`; read-only text without zone editing): which crop and growth
  stage grows here (`writeZoneProfile()` → `irrigation/config/zones/{id}/{crop, stage}`). Website only; it sets the
  reference numbers and what **Fill from crop profile** copies.
- **Auto stage** `#autoStage{id}` (**19 Nov 2026, Complete mode only**, `.complete-only`):
  - **Start auto stage (Day 1)** makes today day 1 of the stage picked under Compared with (the owner's choice). It is
    switched off, with the reason, until **every stage of that crop has its Days** in Crop profiles (0 = skip that
    stage), and while every stage from the picked one on has 0 days. A confirm shows the whole path, e.g. "Seedling 3
    days → Flowering 5 days → Fruiting 10 days (then stays)".
  - Then one line: *"Auto stage · day 5 · Flowering, day 2 of 5. Fruiting from Sun 22 Nov."*, with **Pause** / **Resume**
    and **End**. Paused: *"Auto stage paused since Wed 18 Nov, on day 5: Flowering, day 2 of 5."* (the count stops; the
    stage stays). Past the last stage's days: *"Fruiting, the last stage: it stays here until you end auto stage or
    change crop."*
  - While it runs the stage list is locked; picking another crop asks first and ends it; **End** keeps the stage reached.
  - Stored as `irrigation/config/zones/{id}/autoStage = {crop, from, start, pausedOn, pausedDays, by, at}` (days by the
    rig's own date, `rigTodayYmd()`). The stage is worked out from these wherever it is needed (`autoStageState()`,
    used by `zoneCrop()`), so every page agrees; a page with zone editing also writes it to the column's saved `stage`
    when it moves on, once (`syncAutoStages()`, logged as "growth stage Flowering (auto stage, day 5)"). Accounts
    without zone editing see the line only. If the crop or its Days change so the count can't be followed, the line
    says "Auto stage stopped: …" with End.
- **This week** `#zoneWeek{id}`: seven days, A (Automatic) or M (Manual), today ringed, by ESP1's date; **Today**: the
  watering times, what is done, what it does, the targets (`renderZoneSummary()`, `zoneTodayText()`).
- **Operation** `#zoneOps{id}`: Automatic / Manual / Unavailable (needs ESP1 of 18 Nov 2026), and the day plan view
  `#planView{id}` (Complete).
- **Edit settings** `#zoneEdit{id}` opens the editor `#zoneForm{id}` (zone editing):
  - *Operation* (`cfgOps{id}`: Automatic / Manual) and the *Day plan* calendar `#cfgPlan{id}` (click a day: Manual, then
    Automatic, then back to the default; up to 62 days; **Clear the day plan**).
  - *What it does* (`cfgMode{id}`): Water + nutrients when the soil needs them / Water only.
  - *When it runs* (`cfgSched{id}`): Rig default (06:00–08:00 for every column, once a day; B 08:00–10:00 on firmware
    before 30 Nov 2026) / My own time, with
    1–4 waterings a day and From / To for each.
  - *Soil moisture lines*: **Water when drier than** (Soil start) and **Too wet above**, each a slider and a box, each
    with a **Default** tick (**19 Nov 2026 wording**, was "Same as the System tab": Default follows the System tab's
    value). Too wet stays at least 5 above Soil start. A preview bar shows the lines and today's moisture. Needs ESP1 of
    18 Nov 2026 (b); before it they are off with a note.
  - *Targets*: N, P, K (ppm, 0–2000), pH (3–9); a blank box leaves ESP1's value; **Fill from crop profile (crop, stage)**.
  - *Saved setups* (`<details>`): load or save named copies of the form (`irrigation/config/zones/{id}/savedSettings`).
  - `#zoneChanges{id}` lists exactly what will change; **Save to rig** sends one `SET_COLUMN` with only the changed
    fields; **Cancel**.
- **Result line** `#cfgResult{id}`: website notes (renamed, filled, saved a setup), ESP1's refusal, "Sent. Waiting for
  ESP1…". **19 Nov 2026:** a save that worked shows **nothing in Complete mode** (the owner asked to remove "Saved on
  ESP1 (its reply: COL_B: enabled=1)") and **"Saved on the rig." in Simple mode** (`.zone-saved`).

**Crop profiles** (`#cropLibrary`, `renderCropLibrary()`; folded in Simple mode behind a toggle): one card per crop with
a table of its stages (Stage, N, P, K, pH, EC, Moisture, **Days**, Notes) and which columns use it. Privileged accounts
can **Add a crop**, Edit (name, variety, notes, up to 10 stages in order, each with its numbers and **Days (auto stage;
0 skips)**), Remove (a built-in one can be restored). Stored in `irrigation/config/crops/{key}`; built-ins in
`cropDatabase` / `readableCropNames`.

### 8.5 Controls (`#manual`)

Without Control access only `#controlRequestPanel` shows (**Request control**). Otherwise:

1. **Emergency stop** (`#emergencyStop`; Simple heading "Stop everything now"): `EMERGENCY_STOP`, no confirmation, no
   cooldown, never held back by the lock; off while ESP1 isn't connected (`#emergencyOfflineNote`).
2. **Pumps and valves** (`#actSwitch`, `renderActuationSwitch()`; Simple heading "Allow pumps and valves to run"): on =
   allowed. Switching off asks to confirm and sends `DISABLE_ACTUATIONS` (a stop: works while locked, not sent while ESP1
   isn't connected); on sends `ENABLE_ACTUATIONS`. **19 Nov 2026:** the line under it reads *"The schedule, forced runs
   and tests can run."* (was "On: the schedule…"), or *"Nothing runs until someone switches it back on."* In **Simple
   mode** the panel also has a drawn, animated picture `#sActCard` (`data-state` on / off / sending / unknown): water runs
   from the pump through the open valve to a sprinkler while it is on and a plant sways; switched off, the valve wheel
   turns shut into an "×", a pause mark shows and the plant greys; a chip says **On** (green, check icon), **Off**
   (amber, pause icon), **Sending…** (turning arrows) or **Waiting**. The switch itself is bigger, with a spring and a
   soft glow while on. Nothing moves with reduced motion or while the tab is hidden; the words say it all too.
3. **Water a column now** (`#forceRunForm`, `submitForceRun()` → `FORCE_RUN`): column (A, B, C, or A + B; columns off on
   ESP1 are greyed, with "Switch column X on"), litres (0.1–20), countdown (0–300 s, default 30), nutrients A/B/C mL
   (0–500; folded in Simple mode behind a toggle that says what it holds). Any nutrient needs at least 6.3 L. While armed,
   **Forced run counting down** `#forceArmedPanel` shows the countdown and **Cancel forced run** (`CANCEL_FORCE`).
4. **Restart a board** (`#restartPanel`; folded in Simple mode under "Advanced controls"): the Nano / ESP2 / ESP1
   (`REBOOT {target}`; ESP1 asks to confirm).

### 8.6 Manual/Test (`#manualtest`, Complete mode, privileged)

A warning gate `#mtGate` ("This tab runs the hardware directly": **Back to Dashboard** / **Proceed**), then
`#mtControls`. The manual hold, its notes and the 19 Nov "granted while connected" rule are in §7.6.

- **Pump selector switch** `#mtServoPanel`: Transfer / Booster (`TEST_PULSE {target: servoL | servoR}`), with the side
  the Nano last confirmed (`system.servoSide`).
- **Timed test**: target (transfer pump, column valves A–C, mixer, the selector, nutrients A–D, pH Up / Down) and 1–15 s
  → `TEST_PULSE`; pH asks to confirm; the result in `#pulseResult`.
- **Hold-to-run test**: `.hold-btn[data-hold-target]` buttons (pH ones red), `irrigation/testHold`, at most 15 s, a 4 s
  gap between presses.
- **Pump exercise**: on / off and 1–10 s (`SET_EXERCISE`), and exercise one pump now (`RUN_PUMP_TEST`).
- **Flow meter check**: 10–120 s → `DIAG_SWEEP`; ESP2's raw readings in `#mtFlowGrid`.

### 8.7 Diagnostics (`#diagnostics`, Complete mode, Control)

- `#esp1OfflineHelp` (only while ESP1 isn't connected): what to look for on the LCD's GSM + WiFi page, and (19 Nov) that
  a restart clears the memory lock-out.
- **Summary** `#healthSummary` (`healthItems()`): sentences coloured good / warning / bad, starting with the link
  ("ESP1 is connected, but its full report is late …" or "ESP1 isn't connected …").
- **Details from ESP1** `#diagnosticsGrid` (`renderDiagnostics()`, `diagnosticGroup()`): the report (current or not,
  received, ESP1 state, **firmware**, report size, last start, starts today), the link health (`linkHealthRows()`: Wi-Fi,
  reports sent / failed, handshakes, **skipped for memory** (`tlsSkips`), free memory and largest block, recoveries),
  ESP2, Nano, GSM, power, calibration…
- **Sensor readings before conversion**: the Nano's raw values and **Read ESP2's sensors** (`DIAG_SWEEP`).
- **SD card logs (CSV)** `#logsPanel` (privileged): the **TODAY** chip `#logTodayState`; **Download today's log**
  `#logTodayBtn` with `#logTodayNote` (19 Nov, §7.8); a day picker `#logDay` (starts on the rig's today) and **Upload
  from the rig** `#logRequestBtn` (idle only; the reason in `#logRequestBlocked`); the list `#logsList` with Download for
  each day ("… KB (the day so far), kept up to date by ESP1, 10 minutes ago").
- **Recent events on the rig** `#diagnosticEvents`: ESP1's last 12 notable events, colour-coded, each explained in words
  (`FAULT_INFO`, `explainFaultCode()`).

### 8.8 System (`#system`, Complete mode, privileged)

**Rig lock** (`#sysLockSwitch`, §7.7) · **Clock** (now on ESP1; **Fill in the time now**; **Set ESP1's clock** →
`SET_CLOCK`) · **Watering thresholds** (Soil start %, Fertigation gap, Too wet %, the reservoir pause 18–50 %; "Now on
ESP1" line; → `SET_THRESH`) · **AC voltage limits** (`SET_AC_VOLT`) · **AC current limits** (`SET_AC_AMP`, sent as
tenths) · **Battery switch fault** (`CLEAR_BATT_SWITCH`) · **Restore factory settings…** (double confirm →
`RESTORE_DEFAULTS`) · **Website title** `#sysSitePanel` (**19 Nov 2026, the operator and the backup operator only**: a
live preview of the brand, **Name** `#siteNameInput` and **Line under it** `#siteSubInput` (each up to 60 characters),
**Save title** `#siteSaveBtn` → `irrigation/config/site = {name, sub, updatedAt, updatedBy}`, **Back to the original**
`#siteResetBtn` → removes it. Everyone signed in sees the new title at once; Sub-operators and 1-hour access never see
the panel, and the rules refuse anyone else. `saveSiteTitle()`, `resetSiteTitle()`, `applySiteTitle()`).

### 8.9 User Management (`#users`, operators only)

`#usersContainer` (`renderUserManagement()`): the **requests** first (who asks for what, Accept / Decline), then the
accounts grouped (Waiting for approval, Approved, Restricted, Blocked, Rejected, Operator accounts), each with name,
email, access, online / idle (presence), recent activity (folded), and its actions (`USER_ACTION_LABEL` /
`USER_ACTION_INFO`): Approve, Reject, Restrict, Block / Unblock, Sign them out, Delete, Give / Take back zone editing,
Give / Take back control, Give / End 1-hour access, Make / Remove Sub-operator.

### 8.10 Help (`#help`)

A search box `#helpSearch` (`filterHelp()`) and four groups: *How the rig decides*, *How to*, *Words used on this site*,
*States and replies*. Each entry is `<details class="help-item" id="help-…" data-for="…">`; `data-for` hides entries an
account can't use. 19 Nov 2026 added **Auto stage (Complete mode)** (`#help-auto-stage`) and **Website title**
(`#help-site-title`), and updated **SD card logs** and **Snapshot (live data)**. Appendix G lists them all.


---

## 9. The data (Firebase Realtime Database)

### 9.1 Every path

| Path | Written by | Read by | Contents |
|---|---|---|---|
| `irrigation/live` | ESP1 only | approved + operators | ESP1's report (§9.2) |
| `irrigation/commands/{pushId}` | the page (create `queued`; withdraw), ESP1 (status, detail, updatedAt) | approved + ESP1 | requests to ESP1 (§10), link pings (§7.3) |
| `irrigation/manual` | privileged (ask), any ever-approved account (release) | approved + ESP1 | the Manual/Test hold `{seq, want}` |
| `irrigation/testHold` | privileged | approved + ESP1 | a hold-to-run press `{seq, bit, want}` |
| `irrigation/viewer` | approved | approved + ESP1 | `{refreshAt}` (Refresh); `at` unused since 18 Nov g |
| `irrigation/logRequest` | privileged | privileged + ESP1 | `{day: yyyymmdd, at}`: send this day's SD log |
| `irrigation/config/zones/{A,B,C}` | zone editing / privileged | approved | website only: `name`, `crop`, `stage`, `savedSettings/{key}`, `autoStage` (19 Nov), `updatedAt` |
| `irrigation/config/crops/{key}` | privileged | approved | crop library changes: `{name, variety?, notes?, stages/{key}: {order, name, n, p, k, ph, ec, moisture, days?, notes?}, updatedAt, updatedBy}` or `{removed: true}` |
| `irrigation/config/site` | the two operator accounts | approved + operators | the website title `{name, sub, updatedAt, updatedBy}` (19 Nov) |
| `logs/index/{yyyymmdd}` | ESP1 only | privileged + ESP1 | `{state, size, chunks, partial, at, sync?}` |
| `logs/files/{yyyymmdd}/{nnnn}` | ESP1 only | privileged + ESP1 | the day's CSV, 6 KB text pieces |
| `users/{uid}` | the account (create as pending), operators | the account + operators | the account record and grants (§5) |
| `accessRequests/{uid}/{kind}` | the account (ask, withdraw), operators | the account + operators | `{state: waiting \| declined, at}` |
| `presence/{uid}` | the account | the account + operators | open sessions, last active |
| `activity/{uid}/{pushId}` | the account (ever-approved) | operators | `{what (≤ 80 characters), at}`: what it did on the site |

### 9.2 ESP1's report (`irrigation/live`): the fields the page uses

- `meta`: `updatedAt` (Firebase time), `refreshMs` (the pace), `linkMode` (`idle` | `busy`), `docUsed` /
  `docCapacity` (report size), `deviceOnline`.
- `system`: `state` (BOOT_STATE · STARTUP_SYNC · IDLE_STATE · ACTIVE_STATE · RECOVERY_STATE · SAFE_MODE ·
  EMERGENCY_STOP · TEST_MODE), `deviceTime`, `rtcOk`, `firmware` (e.g. "web v.4 (2026-11-18h)"), `bootReason`,
  `bootsToday`, `uptimeS`, `powerSource`, `boardSupply` (present = web v.3 or later), `lcdLocked`, `workOrderActive`,
  `masterWorkOrderActive`, `pendingRun`, `servoSide` / `servoSideAgeMs`, `acVoltMin/Max/Last/LastAgeMs`,
  `acAmpMin10/Max10/Last/LastAgeMs`, `battSwitchFault` / `battSwitchStrikes` / `secondaryBattSwitching`,
  `backupEnabled` / `backupState`, `soilStartPct`, `soilWetPct`, `fertGap`, `resPausePct`, `lastFault`.
- `sensors`: `reservoirLevel` / `reservoirLiters`, `mixingLevel` / `mixingLiters`, `flowRate`, `temperature`,
  `humidity`, `lightLevel`, `waterPH`, `waterEC`, `battery*`, `solar*`, `secondaryBattery*`, and `zones.{A,B,C}` =
  `{enabled, mode, moisture, npkMoisture, nitrogen, phosphorus, potassium, ph, ec, soilTemperature,
  targetN/P/K/PH, schedMode, winStart, winEnd, windows, runs, runsToday, today, fedToday, operation, operationToday,
  plan, planFrom, soilStartPct, soilWetPct, soilStartOwn, soilWetOwn, restMin, skippedToday}`.
- `actuators`: `transferRunning`, `boosterRunning`, `mixerRunning`.
- `diagnostics`: `fault` {held, code, at, ackSecondsLeft, …}, `actuationsDisabled`, `forceArmed`, `runProgress`,
  `pumpExercise`, `webManual` {state, held, reason, secondsLeft}, `tankCheck` {needed, why}, `calibration`, `actuator`,
  `power`, `sensorsRaw` {…, tank {reservoirStatus, mixingStatus}}, `system` {lcdLocked, workOrderActive, pendingRun,
  lastFault}, `esp2`, `nano`, `gsm`, `network` {wifiConnected, wifiRssi}, **`firebase`** {attempts, failures,
  handshakes, **tlsSkips**, freeHeap, maxAllocHeap, lastHttp, lastUploadOk, linkResets, wifiRejoins, textFixes, signedIn,
  lastAuthError, tlsValidationEnabled}, `logUpload`, `recentEvents` (the last 12), `peripherals`, `thingspeak`,
  `supabase`.

The page tolerates older firmware: a missing field shows "Unavailable" or the feature switches itself off with a note
(e.g. Operation and the day plan until `zones.*.operation` appears; the Soil moisture lines until `soilStartPct`).

### 9.3 Website-only records added on 19 Nov 2026

```
irrigation/config/zones/A/autoStage = { crop: "talong", from: "seedling", start: 20261119,
                                        pausedOn: 0, pausedDays: 0, by: "Operator", at: <Firebase time> }
irrigation/config/site              = { name: "Pinamungahan Automated Farm", sub: "Smart Irrigation System",
                                        updatedAt: <Firebase time>, updatedBy: "Operator" }
irrigation/commands/{id} (a ping)   = { type: "RECOVER", payload: { action: "ping" }, status: "queued",
                                        source: "dashboard", requestedAt: <Firebase time> }
irrigation/commands/{id} (a stop)   = { type: "EMERGENCY_STOP", payload: { proof: "<id of a row ESP1 answered>" }, … }
```

---

## 10. Every command

Payloads are also documented at the top of script.js. "Who" is what the rules allow (§11); the page checks the same.
**Lock**: still accepted while the rig is locked. **Connected**: the page sends it only while ESP1 is connected (stops
also need a current report or a proof).

| Type | Payload | Who | Lock | Where on the page | ESP1's answer, in short |
|---|---|---|---|---|---|
| `EMERGENCY_STOP` | `{proof?}` | Control | ✓ | Controls, the stop bar | everything off, ESP2 unpowered; stays stopped |
| `DISABLE_ACTUATIONS` | `{proof?}` | Control | ✓ | Pumps and valves switch → off | nothing runs until enabled again |
| `ENABLE_ACTUATIONS` | `{}` | Control | — | the switch → on, the fault banner | always accepted (the escape hatch) |
| `CANCEL_FORCE` | `{proof?}` | Control | ✓ | the countdown panel | only during the countdown, never once started |
| `FORCE_RUN` | `{columns: "A"\|"B"\|"C"\|"AB", liters ≤ 20, doseMl {A,B,C} ≤ 500, delaySeconds 0–300}` | Control | — | Water a column now | armed (`accepted`), then `completed` "delivered 4.15 L" |
| `RECOVER` | `{action: "hold"\|"release"\|"irrigate"\|"normal"}` | Control | — | the fault banner | only while a fault is held |
| `RECOVER` (link ping) | `{action: "ping"}` | **any approved** | ✓ | Refresh, the automatic check | refused, no effect (18h); `pong\|…` (Plan B) |
| `ESTOP_RECOVER` | `{}` | Control | — | the fault banner (Return to normal) | only while stopped and no fault held |
| `ACK_FAULT` | `{}` | Control | ✓ | the fault banner (Do nothing for now) | a snooze; asks again in 2 minutes |
| `TANK_CHECK_OK` | `{}` | Control | — | the tank-check banner | only while idle |
| `REBOOT` | `{target: "nano"\|"esp2"\|"esp1"}` | Control | — | Restart a board | refused mid-pump / mid-run |
| `DIAG_SWEEP` | `{seconds?}` | Control | — | Diagnostics, Manual/Test flow meters | idle only; powers ESP2 to read its sensors |
| `SET_COLUMN` | `{col, enabled?, mode?, schedMode?, windows?, winStart?, winEnd?, targetN/P/K/PH?, operation?, plan?, planFrom?, soilStart?, soilWet?}` | zone editing / privileged | — | the column switch, Save to rig | e.g. "COL_B: enabled=1", "start=45 wet=85" |
| `RUN_PUMP_TEST` | `{pump: "transfer"\|"booster"\|"mixer"}` | privileged | — | Manual/Test, Pump exercise | the exercise length set by SET_EXERCISE |
| `SET_EXERCISE` | `{exerciseEnabled?, exerciseSeconds? (1–10)}` | privileged | — | Manual/Test | |
| `TEST_PULSE` | `{target, seconds 1–15}` | privileged | — | Manual/Test timed test, pump selector | "SERVO OK…" for the selector |
| `SET_CLOCK` | `{clkY, clkMo, clkD, clkH, clkMi}` | privileged | — | System, Clock | |
| `SET_THRESH` | `{thStart, thGap, thWet?, thRes?}` | privileged | — | System, Watering thresholds | a refused field leaves all as they were |
| `SET_AC_VOLT` | `{vMin, vMax}` (80–260, gap ≥ 5) | privileged | — | System | |
| `SET_AC_AMP` | `{aMin10, aMax10}` (tenths of an amp, gap ≥ 2) | privileged | — | System | |
| `CLEAR_BATT_SWITCH` | `{}` | privileged | — | System | |
| `RESTORE_DEFAULTS` | `{}` | privileged | — | System | idle only |
| `LCD_LOCK` | `{action: "lock"\|"unlock"}` + `byName` | privileged | ✓ | the lock switches | refused while someone is in the LCD menu |

There is **no** single-valve command and **no** pH dosing command, by design. ESP1 also accepts the legacy names
`START_PUMP` and `TOGGLE_MIXER`, which this page doesn't send (the rules refuse them).

---

## 11. The security rules, in words

`firebase-rules.json` (Appendix D has every rule, with the three fixed accounts named):

- **Default deny.** Two literal operator UIDs, one literal ESP1 device UID. *Privileged* = an operator, or approved with
  a live 1-hour grant or Sub-operator.
- **`irrigation/live`:** read by approved accounts and operators; written only by ESP1.
- **`irrigation/commands/{id}`:** a new row must be `status: "queued"`, `source: "dashboard"`, a known `type`, with its
  payload checked (litres, doses, delay, targets, windows, plan, soil lines, AC limits…). Who may create which type is in
  §10. While the rig is locked only the stops, `ACK_FAULT`, `LCD_LOCK` and link pings get through. **The stops**
  (`EMERGENCY_STOP`, `DISABLE_ACTUATIONS`, `CANCEL_FORCE`) need ESP1's report to be under 3 minutes old **or**
  (19 Nov) `payload.proof` naming a row whose status ESP1 wrote (received / accepted / rejected / completed / failed)
  under 3 minutes ago; the proof is checked against the row itself (`[-_A-Za-z0-9]{10,40}`), so a browser can't make one.
  A queued row may be withdrawn (not a stop); `byName` must be the sender's own name. ESP1 may write any status.
  **Link pings** (19 Nov): any approved account may create a queued `RECOVER {action:"ping"}`, withdraw it while queued,
  and delete it once rejected, completed or withdrawn; any approved account may delete a type-less row (only ever ESP1's
  late answer to a deleted row). Real commands can't be deleted by anyone.
- **`irrigation/manual`, `testHold`, `viewer`, `logRequest`:** small, exact shapes; unknown fields refused (`$other:
  false`), because ESP1 reads them whole into a little memory. Starting a hold needs the privileged tier and an unlocked
  rig; any ever-approved account may release one. `refreshAt` must be Firebase's time within the last minute, at most
  every 2 s.
- **`irrigation/config/zones`:** zone editing or privileged writes; `name` 1–60 characters; **`autoStage`** (19 Nov) only
  in its own shape: `crop`, `from` (strings), `start` (a date 2020–2099), `pausedOn` (0 or a date), `pausedDays`
  (0–3650), `by`, `at`; nothing else.
- **`irrigation/config/crops`:** privileged writes.
- **`irrigation/config/site`** (19 Nov): written only by the two operator accounts; `name` 1–60 characters, `sub` up to
  60, `updatedAt`, `updatedBy`, nothing else; read with the rest of the config.
- **`logs`:** ESP1 writes; the privileged tier and ESP1 read; day keys must be 8 digits; a piece is a string ≤ 40,000.
- **`users`, `accessRequests`, `presence`, `activity`:** an account creates its own record only as pending, naming the
  email it signs in with (any letter case; 23 Nov 2026 — User Management shows that email, and approve / delete go by
  it), and can't give itself anything; operators set status and grants (never on an operator account); the owner may clear (never set)
  its `kickToken`; requests only for what the account's status allows, one at a time, with Firebase's time.

---

## 12. Design system

- **Themes:** colour tokens on `:root[data-theme="light"]` and `:root[data-theme="dark"]` (style.css top, and the farm
  palette after "The farm design, both modes"): `--bg`, `--surface`, `--surface-muted`, `--sidebar`, `--text`, `--muted`,
  `--border`, `--accent` (farm green), `--success`, `--warning`, `--danger`, `--water`, `--water-back`, `--water-soft`,
  `--water-mix`, `--flow` (moving water, cyan), `--mix` (nutrients, purple), `--ph-up`, `--ph-dn`, `--leaf`, `--leaf-2`,
  `--sun`, `--unknown` (grey: no data / old report), `--ground`, `--soil`, `--soil-edge`, `--pipe`, `--s-green`,
  `--s-green-soft`, `--s-border`, `--warn-soft`. Change a colour in **both** theme blocks.
- **Meaning, never colour alone:** blue water, cyan flow, green healthy / on, amber warning / off / Manual, red fault,
  purple nutrients, grey unknown; every state also has words.
- **Type:** IBM Plex Sans (text) and IBM Plex Mono (numbers). Simple mode is larger (17.5 px base, 17 px on phones).
- **Icons:** one inline SVG sprite at the top of `<body>`: `<svg class="si"><use href="#si-NAME"/></svg>` with NAME one
  of home, sprout, controls, help, users, tools, gear, pulse, leaf, grid, sun, moon, check, alert, stop, unlink, wifi,
  clock, drop, solar, battery, tank, flask, calendar, info, chevron, thermo, beaker, bolt, pause, hand, refresh, logout,
  power. They follow `currentColor`.
- **Animations** (style.css): `s-flow` (pipe dashes), `s-spin` (impellers, the mixer, the sending arrows), `s-prop`,
  `s-drip`, `s-fall`, `s-fall-small` (drops), the water's surface (a spring model in script.js), `view-in`, `fold-in`,
  `faultBannerIn`, and (19 Nov) `s-act-sway` (the plant), `s-act-pop-on` / `s-act-pop-off` (the chip, re-triggered
  because each state has its own keyframes), `s-act-breathe` (sending). With *prefers-reduced-motion* nothing moves but
  every state stays visible; while the tab is hidden everything pauses (`.page-hidden`). The picture and the water move
  only on a current report.
- **Breakpoints:** 1260 px (tanks two by two), 1100 px (status card above the chips), 900 px (the sidebar becomes a row
  of tabs at the top), 700 px of card width (the picture's tall layout), 600 px (one column; the pumps picture stacks
  above its chip). Tested with no sideways scrolling from 375 px to 1280 px, both themes, both modes.
- **The `[hidden]` gotcha:** a rule that sets `display: flex/grid` beats the HTML `hidden` attribute. Add
  `.yourclass[hidden] { display: none }` (or use the `!important` groups already there) whenever JavaScript hides
  something that CSS lays out.

---

## 13. Browser storage and timers

- **localStorage** (this browser only, never sent to Firebase; every access is wrapped in try/catch): `theme`
  (light | dark), `uiMode` (simple | complete), `planHidden` (the dashboard's plan card folded). Appendix F lists every
  access.
- **No cookies.** Firebase Auth keeps its own session in the browser.
- **Timers:** §6 (the 1 s and 15 s ticks), plus the Manual/Test keep-alive (20 s), the hold-to-run refresh (~1.2 s), the
  refresh wait (20 s / 45 s), the toasts. Appendix F lists them with their lines.

---

## 14. Testing (`Website_Dev`)

A simulator that runs the real website against **local Firebase emulators** with a **fake ESP1**. Nothing touches the
live rig or database (a `demo-` project the tools refuse to connect anywhere real).

```
cd "web v.4 pure ultrasonic\Website_Dev"
npm install            (about 220 MB: do it in a scratch copy outside OneDrive, with ..\Website next to it)
npm run test:rules-emu       the database rules, 56 tests (19 Nov: pings, the stop proof, the title, auto stage)
npm run test:link            19 Nov link: online with an old report, Refresh, Manual/Test granted, the stop proof, pings
                             withdrawn and hidden, offline, and a Plan B ESP1 (12 checks)
npm run test:features        19 Nov second round: Default tick, pumps-and-valves words and picture, the save line,
                             the website title, auto stage, Download today's log (18 checks, screenshots in features-shots\)
npm run test:simple          Simple / Complete modes and the farm design (48 checks)
npm run test:plan            Operation, day plan, SD logs (31 checks)
npm run test:parity          firmware parity (20 checks)
npm run lint                 ESLint over script.js
node browser-check.js <section>   the older long checklist (written for web v.3; some sections need updating)
```

- The fake ESP1 (`fake-esp1.js <scenario>`): `v3-idle`, `old-firmware`, `stale`, `held`, `estop`, `armed`, `run-fert`,
  `batt-fault`, `stale-refused`, `stale-revoked`, `locked`, `in-menu`, `multi-run`, `multi-run-nov5`, `latest` (18 Nov
  firmware), **`quiet`** (19 Nov: connected, answers the queue, but its reports don't get through); `ESP1_PLANB=1` makes it
  answer pings as Plan B does.
- Results on 19 Nov 2026: rules 56/56, link 12/12, features 18/18, simple 48/48, plan 31/31, parity 20/20, lint clean;
  `browser-check.js stale` passes, `commands` passes but one check (every firmware command type covered) fails for
  types added after web v.3.
- Firmware: `pio test -e native` in `ESP1` (needs a host compiler; WinLibs g++ is installed): 174/174.

---

## 15. Publishing

### 15.1 The website
1. Edit in `web v.4 pure ultrasonic\Website`. `node --check script.js` for a syntax check.
2. Test (§14), at least the tab you changed, in both themes, both modes, and at phone width.
3. Change the release (`?v=` in `index.html`, three places), then `git add` → `git commit` → `git push origin main`
   (GitHub keeps the source; since 26 Nov 2026 a push publishes only the forwarding page to the old address).
4. **`firebase deploy --only hosting`** from `Website\` publishes the site to https://citu-smart-irrigation.web.app
   (`firebase.json`: this folder minus its `ignore` list; each deploy replaces the whole site, so deploy from a complete
   copy). The APK is never part of it (Firebase's free plan refuses executables): see §15.5.
5. Check https://citu-smart-irrigation.web.app (hard refresh) and that the browser console is clean.

### 15.2 The rules
1. Edit `Website\firebase-rules.json`; run `npm run test:rules-emu`.
2. From `Website\`: `firebase deploy --only database --project smart-irrigation-web2`.
3. **Deploy rules before pushing a page that needs them** (a page sending a new field to old rules gets refused).
4. Commit the rules file too. Roll back by deploying the previous version from git.

### 15.3 ESP1 (when the rig can be flashed)
Plan B is in `web v.4 pure ultrasonic\ESP1` (§16.3): `pio run -e esp32dev`, then upload to ESP1 only. Check on
Diagnostics that the firmware reads "web v.4 (2026-11-19 Plan B)", and within about 5 minutes that Download today's log
says ESP1 keeps it up to date. Nothing on the website or in the rules has to change for it.

### 15.4 The delete-user API (Vercel)
A browser can't delete another person's login, so a small Vercel function does it with a service account (in Vercel
environment variables only). `POST https://delete-user-api-xi.vercel.app/api/delete-user`, `Authorization: Bearer <the
operator's Firebase ID token>`, body `{"uid": "<target>"}`; CORS only for the addresses in `ALLOWED_ORIGIN`
(comma-separated since 26 Nov 2026: `https://citu-smart-irrigation.web.app`, its `firebaseapp.com` twin, and the old
`https://jmhatake123.github.io`; `npm run test:cors`). Answers:
401 (no or bad token), 403 (not an operator), 400 (no uid, or the target is an operator or ESP1), 200 `{success:true}`,
500. Deploy: `cd "web v.4 pure ultrasonic\delete-user-api"` → `vercel deploy --prod --yes`. **Stay on firebase-admin
13.x**: 14 crashes on Vercel (its `jwks-rsa` `require()`s the ESM-only `jose` 6). After a `vercel rollback`, new deploys
reach production only after `vercel promote <url>`.

### 15.5 The app (26 Nov 2026)
The owner: *"The website link was my personal account's github. Can you instead make this website link a professional
link. Or I prefer this if possible: can you make an app instead to be downloaded."* Both were done:
- **The address**: Firebase Hosting site `citu-smart-irrigation` in project `smart-irrigation-web2` (free plan), so
  https://citu-smart-irrigation.web.app. The old GitHub Pages address forwards every link (path, query and hash kept):
  the workflow publishes `github-pages-redirect\`, and because Pages is still set to *Deploy from a branch* (GitHub's own
  "pages build and deployment" also publishes the whole repo on each push, last one wins), `index.html` and `app.html`
  forward themselves on any `*.github.io` address, with `FORWARDING_TO_SITE` keeping Firebase and the offline page off in
  that copy. Setting GitHub > Settings > Pages > Source to **GitHub Actions** leaves only the forwarding page. The
  contributors box no longer links the website's GitHub.
- **The APK's home**: Firebase's free (Spark) plan refuses executable files, so the site's link
  `/download/CIT-U-Smart-Irrigation.apk` is a 302 (`firebase.json` `redirects`) to
  https://citu-smart-irrigation.vercel.app/CIT-U-Smart-Irrigation.apk: Vercel project `citu-smart-irrigation` (team
  website-29bb, free), folder `Android_App\download-site` (`vercel.json`: downloads as a file, `no-cache`, CORS `*` for
  app.html's check; `.vercelignore` keeps its README and any token out). Its root forwards to `/app`.
- **Installable everywhere**: `manifest.webmanifest` (name *CIT-U EE Smart Irrigation*, short *Smart Irrigation*,
  farm green `#1f7f45`, opens `./?source=pwa`), icons drawn from the sidebar mark (`icons\icon.svg`,
  `icons\icon-maskable.svg` → PNGs), `sw.js` + `offline.html` (only when a page can't load; never registered under
  automation, so the other suites are unchanged). iPhone: Safari > Share > Add to Home Screen. Computer: Chrome/Edge's
  Install icon.
- **The Android app**: `web v.4 pure ultrasonic\Android_App` (README there): a Trusted Web Activity, package
  `app.web.citu_smart_irrigation.twa`, opening `/?source=twa` full screen in Chrome; no permissions; a website change
  reaches it without a new app. `.\build-apk.ps1 -CopyToDownloadSite` builds and signs it into `download-site\`, then
  `vercel deploy --prod --yes` there publishes it. Android
  trusts it through `Website\.well-known\assetlinks.json` (the SHA-256 of `Android_App\android.keystore`): **keep that key
  and `signing-password.txt` safe and out of GitHub**, or later versions can't update the app.
- Inside the app, `initGetApp()` (script.js) hides the "Get the app" links (`[data-get-app]`) for the visit and drops
  `?source=` from the address.
- Tests: `Website_Dev` `npm run test:app` (31 checks: files, what firebase.json publishes, the page, the github.io
  forward, the offline page, app.html per device and without the APK, the download site, the APK's package, key, label,
  SDK levels, permissions and start address) and `npm run test:cors` (9).
- The APK: version 1.0.0, Android 7.0+ (min SDK 24: androidbrowserhelper 2.7 needs it), 1.7 MB, signed v2 + v3.

### 15.6 The owner's list of 26 Nov 2026, second round ("adjust both web and app")
The app shows the website, so a website release changes both; no new APK was needed.
- **Zones by name on the dashboard** (*"change the Column A, B, and C to Zone A, B and C, or in what's been renamed on
  the zone profile cards. Also for next watering"*): `zoneShownName(id)` = the Zone profiles name once renamed, else
  "Zone A"; `zoneNamesText()` for a run's columns. Used by the picture (`diagramNameLines()`: two lines of 13
  characters, "…", whole name in `<title>`), the soil card, Next watering / Up next (`upNextItems()` items carry `id`),
  the status and activity cards and the watering plan. Zone profiles, Controls and Help keep "column".
- **Simple mode**: the dashboard's Watering plan shows by default in both modes (`localStorage.dashPlanHidden`; the old
  `planHidden` is removed on load); each zone card's This week shows again; More information is `.simple-only`.
- **Reservoir refill removed** (*"it uses flow sensor, and we already remove it"*): All readings' row, Diagnostics' raw
  "Reservoir refill flow" and the calibration's "Reservoir refill scale". The dosing meters' calibration stays.
- **Lock and stop reasons stay** (*"The system lock and emergency stop hovers. Can you make it stay? especially when the
  ESP isn't connected"*; the owner chose text over tooltips): `#lockBarNote` and `#sysLockNote` (from `renderRigLock()`),
  `#estopBarNote` under the stop button; no hover-only `title` on them. Then (*"dont hover the system lock and emergency
  stop. They must be pin at top"*): `.estop-bar` is `position: static`, first on every tab above the header, no longer
  sticky over the scrolling page (release 2026-11-26.7). Controls keeps its own Emergency stop.
- **System**: clock face `#sysClockFace` (`renderSysClockFace()`, every second, from `rigNow()`; "?" when the clock can't
  be read); thresholds as `.th-card`s with a `.th-tip` shown on hover or focus (the owner chose "explanations on
  hover/tap"); plainer wording ("Send to the system", "Set the clock", "Use this device's time", low/high current limits).
- **Manual/Test**: plainer wording, zone words in the targets, hold buttons in groups Water / Nutrients / pH.
- **Diagnostics**: `diagnosticGroup()` adds an icon (`diagnosticIcon()`), colours values by exact words
  (`diagnosticTone()`: good / warn / bad / muted) and puts a dot for the worst on the card; summary lines get icons.
- Test: `Website_Dev` `npm run test:ui26` (22 checks); simple-check and plan-check updated to the new choices.

---

## 16. The firmware: what the website depends on

### 16.1 Numbers that must match

| Value | Website | ESP1 |
|---|---|---|
| Forced run ≤ 20 L, dose ≤ 500 mL, ≥ 6.3 L with nutrients, countdown 0–300 s | `FORCE_MAX_LITERS`, `FORCE_MAX_DOSE_ML`, `FORCE_MIN_DOSING_LITERS`, rules | `FORCE_MAX_LITERS`, `forceBatchOk()` |
| Reservoir pause 18–50 % (default 18) | `resPausePercent()`, rules `thRes` | `resPausePct` |
| Default watering windows | `DEFAULT_WINDOWS` | `DEF_WIN_START/END` |
| Targets N/P/K 0–2000, pH 3–9 | `TARGET_FIELDS`, rules | `columnTargetInRange()` |
| Up to 4 waterings a day | `MAX_RUNS_PER_DAY` | windows array |
| Day plan: today + 61 days, marks `-` `M` `A` | `PLAN_DAYS`, rules `plan` | `RUN_PLAN_DAYS` (run_plan.h) |
| Too wet ≥ Soil start + 5 | `THRESH_MIN_GAP` | `wetEffPct()` |
| AC volts 80–260 (gap ≥ 5), amps 0.1–10.0 (gap ≥ 0.2) | inputs, rules | `AC_V_*`, `AC_A_*` |
| Hold-to-run ≤ 15 s | `MT_HOLD_MAX_MS` | `TEST_HOLD_MAX_MS` |
| A command reply ≤ 47 characters | `explainCommandDetail()` | `FirebaseCommandStatus.detail[48]` |
| The report's pace | read from `meta.refreshMs` / `meta.linkMode` / `meta.watched` | `FB_PACE_*`, `LW_PACE_*` (live_watch.h) |
| A watching page's beat, and how long it counts | `VIEWER_BEAT_MS` (30 s) | `LW_HOLD_MS` (75 s), `FB_VIEWER_POLL_MS` (6 s) |

### 16.2 Where to look in ESP1 (`ESP1\src\main.cpp`)
`firebaseUploadLiveOnce()` (what goes into the report) · `firebasePollCommands()` / `firebaseCommandTick()` (commands
and answers) · `firebasePollManual()` / `webManualTick()` (the manual hold) · `firebasePollTestHold()` ·
`firebasePollViewer()` (Refresh) · `firebasePollLogRequest()`, `fbLogJobStep()`, `uploadTick()` (SD logs) · `fbBegin()`
(the memory check before a new TLS session) · `netTask()` (the network loop). If the website needs a new field or
command, ESP1 must publish or accept it too, and the site must keep working with older firmware.

### 16.3 ESP1 Plan B (`ESP1`, 19 Nov 2026, NOT flashed)
A separate, ready-to-build copy of 18h (the original `ESP1` folder was not changed), with:
- **Link rescue** (`include\link_rescue.h`, a drop-in with three hooks, documented in `PLAN_B_README.md` so it can be
  added to any version): ESP1 restarts itself cleanly after 15 minutes without a Firebase success while idle (at most 3
  in a row, then every 6 hours), and answers the link ping `completed` with `pong|state|manual|block|uptime`.
- **Today's log kept on the website** (`include\log_sync.h` + small changes in `main.cpp`): every hour and 3 minutes
  after a run's receipt or a fault (never closer than 15 minutes), only while idle and the report goes through; only the
  new bytes (about 45 KB an hour), resuming from the website's copy; yesterday's last lines just after midnight.
- Builds (`pio run`: RAM 24.1 %, Flash 45.8 %); 174/174 host tests. Firmware name "web v.4 (2026-11-19 Plan B)".
- **20 Nov, link fix:** the TLS buffer pool, the status-index command poll and the rest (§19), "web v.4 (2026-11-20 Plan
  B + link fix)".
- **23 Nov, live while watched + LINK FIX 2** (`include\live_watch.h`): the live pace of §7.1, and a 15 s limit on a TLS
  handshake (the core's default of 120 s let netTask stand still for minutes on weak Wi-Fi: NET_STALL on 18 Nov 21:37).
  RAM 24.3 %, Flash 45.9 %, 186/186 host tests. Firmware name **"web v.4 (2026-11-23 Plan B + link fix + live)"**.
- **23 Nov, bug hunt:** the link watchdog counts Firebase as wanted only with Wi-Fi switched on, a network name and the
  setup portal closed, and starts its 15 minutes again when it is wanted again (it restarted ESP1 with Wi-Fi off on
  purpose); `link_rescue.h` host-tested (`test_link_rescue`, 8). 194/194 host tests.
- **23 Nov (evening), bug hunt 2** — firmware name **"web v.4 (2026-11-23 Plan B + link fix + live, fixes 2)"**:
  - after a restart the first read of `irrigation/manual` and `irrigation/testHold` only records `seq`. Before, a
    `want:true` a dead browser left behind gave the website Manual/Test for a minute after every restart, or started that
    hold-to-run relay for up to 4 s, with nobody at the page;
  - a hold-to-run arms only while ESP1 holds Manual/Test for the website (`webManualHeld()`);
  - one report as a live watch ends, so a page opened later doesn't read "late" against the old 10 s pace;
  - a command row whose key isn't push-shaped (20 characters of `-_0-9A-Za-z`) is never run or written to: a longer
    key was cut short, and the row was handed over again on every poll;
  - small races: `restMin` / `ackSecondsLeft` / `secondsLeft` could publish ~4.29 billion ms for one report.
  197/197 host tests; RAM 24.3 %, Flash 46.0 %.

---

## 17. Gotchas and invariants (learned the hard way)

1. The `[hidden]` gotcha (§12).
2. **SRI hashes:** changing the Firebase SDK version needs all three `integrity` hashes recomputed, or the site won't load.
3. **GitHub Pages publishes the whole repository.** `.gitignore` keeps out `.agents/`, `.claude/`, `node_modules/`.
4. **Stops are never queued while ESP1 isn't connected** (it would fire hours later into a different situation); with an
   old report they carry a proof. Don't "fix" this.
5. **An old report never shows a pump running or a run going**, and the picture doesn't move.
6. `irrigation/manual.seq` is whole **seconds** (old ESP1 read it as 32-bit); `testHold.seq` is milliseconds.
7. Releasing a hold must keep working for an account restricted mid-press (any ever-approved account may release).
8. `escapeHtml()` in every template string with stored data.
9. **Firebase's clock:** compare Firebase timestamps with `serverNow()`, never `Date.now()` (a PC clock 11–18 hours off
   has happened on this project, and on 19 Nov this PC ran ~11 h slow).
10. Zone cards are rebuilt often (`renderZonesUI()`): keep editor state in `zoneDrafts`, never only in the DOM.
11. `firebase-config.js` is public on purpose; real secrets live only in Vercel env vars and ESP1's `secrets.h` / NVS.
12. **Simple mode is presentation only**; never give it its own command buttons or store the mode in Firebase.
13. **Leave Manual/Test through the tab click handler** (it releases the hold); `applyUiMode()` clicks the Dashboard tab.
14. **`esp1Online()` for gates, `deviceIsFresh()` for numbers** (19 Nov). Mixing them up either blocks the controls
    while ESP1 is answering or shows old numbers as current.
15. **Link pings:** only `RECOVER {action:"ping"}`; never delete a row in `received` (ESP1's next status would recreate
    it without a type); `commandData` excludes pings, `commandRows` has everything (answers from any row prove ESP1 is
    there).
16. **`zoneCrop()` returns the auto stage** when one is running: anything comparing a column with its crop gets the
    current stage for free; don't read `zone.defaultStage` directly for that.
17. The column card's "Saved on the rig." is hidden in Complete mode by CSS (`.control-result.zone-saved`), so the same
    line still shows refusals in both modes.
18. A PowerShell array of string pairs built with `,` and `+` does not group as it looks (`,` binds first): use Node or
    parentheses for scripted edits.

---

## 18. Cookbook: "I want to change …"

| Change | Where |
|---|---|
| A static label, heading, hint or button word | `index.html` (search the text; keep the `id`) |
| A sentence the page writes (status, explanation, reply) | `script.js` (search the sentence); word tables such as `STATE_BUSY_TEXT`, `ACCOUNT_STATUS_TEXT`, `REQUEST_WORDS`, `FORCE_ABORT_REASONS`, `TANK_STATUS_WORDS`, `USER_ACTION_LABEL/INFO`, `FAULT_INFO` |
| An info-icon explanation | `data-info-text="…"` in index.html, or the `info()` calls in `renderZonesUI()` |
| A Help entry | copy a `<details class="help-item">` in the Help tab with a new id; point an icon at it with `data-help` |
| The website title | **on the site**: System → Website title (operators); the default is `SITE_DEFAULT` in script.js + the brand in index.html |
| A crop's stages, numbers or Days | **on the site**: Zone profiles → Crop profiles → Edit (privileged); built-ins in `cropDatabase` |
| A colour | its token in **both** theme blocks of style.css |
| Something shown in one mode only | add `simple-only` or `complete-only` (a tab: `complete-tab`) |
| The Simple pumps-and-valves picture | the `#sActCard` SVG in index.html; `.s-act*` rules at the end of style.css; its state in `renderActuationSwitch()` |
| The system picture | `SIMPLE_LAYOUTS` (script.js), `.s-dg-*` (style.css) |
| A new reading | its markup with an id, `setText(id, numberText(liveData.sensors.x, 1, "unit"))` in `updateDashboard()`; ESP1 must publish `x` |
| A new button that sends a command | `sendFromPanel(resultLine("…"), "TYPE", payload)`; the type must be one ESP1 implements **and** allowed in the rules (`commands/$commandId/type` and `.write`) |
| A new tab | `<button class="tab" data-view="x">` + `<section class="view" id="x">`; restrict it in `refreshOperatorUI()` and the tab click handler, **and** in the rules |
| How often the page checks the link | `LINK_PING_EVERY_MS`, `LINK_PING_WAIT_MS`, `LINK_PING_KEEP_MS` (script.js) |
| How long a report counts as current | `esp1LinkWindowMs()` (better: change ESP1's pace, which the page reads) |
| How fast ESP1 reports while someone watches | ESP1: `LW_PACE_IDLE_MS` / `LW_PACE_BUSY_MS` in `ESP1\include\live_watch.h` (no website change: the page reads `meta.refreshMs`) |

---

## 19. History

| Date | What changed (website unless said) | Commit |
|---|---|---|
| 5 Nov 2026 | access levels (Control, zone editing), access requests, crop library, renaming, several watering times a day, the rig lock | |
| 6 Nov | stops never queued while ESP1 isn't reporting; Up next | |
| 14–16 Nov | AC voltage and current limits; the pump selector switch | |
| 17 Nov | Refresh and the live pace; SD logs through Firebase (Supabase expired) | |
| 18 Nov | Operation and the day plan; firmware parity (Nutrient D, every alert in words, tank check, restarts, calibration); **Simple / Complete modes**; the second round (one farm design, 12-hour times, per-column soil lines, reservoir pause); link pace, link lite, the memory figures on Diagnostics | `dfb6c43`, `42912c3`, `ec254df`, `099a0b3`, `8595277`, `889bc59`, `290d862` |
| 19 Nov | **connected = online**: the link ping, Refresh with an answer, the stop proof, Manual/Test granted while ESP1 answers | `85dab2b` |
| 19 Nov (second round) | **auto stage**; **website title** (operators); "Default" for the soil lines; the pumps-and-valves words and Simple picture; no "Saved on ESP1 (its reply…)" in Complete mode; **Download today's log**; section headers in script.js; this reference. **ESP1 Plan B**: link rescue + today's log kept on the website (not flashed) | `e5c1d32`, `6b75d44`, `3d9ba40` |
| 20 Nov | **link fix**. Rules: `irrigation/commands` `.indexOn: ["status"]`. Website: opening / returning to the page asks for a report only when the one on screen is ≥ 20 s old (`REPORT_FRESH_ENOUGH_MS`); Diagnostics shows *Reports that waited*, *Connection memory*, *Network task stack* (`tlsPoolText()`). Firmware `web v.4 (2026-11-20 Plan B + link fix)` in `ESP1` (not flashed): TLS buffer pool reserved at boot, an old connection closed before measuring memory, the command poll asks only whether anything waits (2 B instead of 2.3 KB every 3 s) and refuses waiting rows older than its 10-row window, never runs one row twice, hold-to-run polled every 15 s while Manual/Test isn't in use. Vercel: a login already gone still gets cleaned up. Test: `npm run test:linkfix` (8) | `7ea5fb5`; delete-user-api `f6c0acc` |
| 23 Nov | **live while watched** (the owner: "must be realtime but possible that ESP1 can handle"): the page beats `irrigation/viewer/at` every 30 s while on screen (`beatViewer()`); the age line says "every 10 s, live while the website is open" when ESP1 reports `meta.watched`; "late" only past one interval + max(interval, 30 s). No rules change (`viewer/at` was already allowed). Firmware `web v.4 (2026-11-23 Plan B + link fix + live)` in `ESP1` (not flashed): report every 10 s (15 s busy) while watched + a push on state/pump changes; TLS handshake limit 15 s. Test: `npm run test:livewatch` (13) | `0cd488b` |
| 23 Nov (bug hunt) | **rows ESP1 never finished** no longer block "I checked the tank" or leave the switches on "Sending…" (`commandStillPending()`), and Command status says "no final answer" for them. Firmware (not flashed): the link watchdog no longer restarts ESP1 with Wi-Fi switched off on purpose, and gives it 15 fresh minutes once Wi-Fi is back. Tests: `npm run test:stuckrow` (6), firmware `test_link_rescue` (8) | `ba16806` |
| 23 Nov (bug hunt 2) | Rules: an account's own `users/{uid}` record must name its own sign-in email (`email` `.validate`, letter case ignored); sign-up stores `credential.user.email`. Signing out or losing approval also drops `commandRows`. SD logs: "ESP1 checks every 30 seconds" (the page said 10), "asked" for 45 s (`LOG_ASK_PICKUP_MS`). Firmware `web v.4 (2026-11-23 Plan B + link fix + live, fixes 2)` (not flashed): no Manual/Test or hold-to-run from what a dead browser left behind after a restart, hold-to-run only under a granted Manual/Test, one report as a watch ends, odd command keys never run, small races (§16.3). Tests: `npm run test:rules-emu` (57), firmware 197/197 | see git log |
| 26 Nov (final check) | No website change. The ESP1 Plan B firmware itself (not a simulation) was built for a PC and run against the emulators, the real rules and this website in Edge (`Website_Dev\planb-real-check.js`, `npm run test:realfw`, 29 checks): ping, Refresh, live pace, Manual/Test, Upload from the rig, an expired EMERGENCY_STOP refused, the watch ending, the report's fields against the simulator's (only `waterPH`/`waterEC` differ: ESP1 sends them after a fertigation batch). Firmware *fixes 3*: the first read of a missing `irrigation/viewer` now primes (the live pace came 30 s late on a new database), a failed first read of `irrigation/logRequest` no longer primes (an old request re-ran after such a restart), and an Upload from the rig asked while the automatic sync of today's log runs gets its own append right after (it was answered by a sync that started before the ask); **quiet polls** (the owner's choice): Manual/Test, hold-to-run and log requests are read less often while no page watches. Flash with `ESP1\FLASH_ESP1.cmd`, then `AFTER_FLASHING.txt`. |
| 30 Nov (2026-11-30.1) | **Every zone's default watering time 6:00–8:00 AM** (the owner: "Since i notice the zone B is different default time"; B was 8:00–10:00 AM). Firmware `web v.4 (2026-12-02 Plan B + link fix 2 + live, fixes 3, AC on)`: `DEF_WIN_START/END` B = 06:00–08:00 (one zone at a time, a few minutes each, so the three fit; saved own times are kept). Website: `DEFAULT_WINDOWS` B = [360, 480], and `defaultWindow()` names the window a column on its default REPORTS (the last one seen while it is on its own time), so the 18h rig still shows B 8:00–10:00 AM until it is flashed; the zone cards are rebuilt when the reported defaults change. Simulator (`snapshots.js`): a zone on the default reports 6:00–8:00 AM (it said 6:00–10:00, which no firmware had). New `npm run test:defaultwin` (8); `planb-real-check.js` R6. |

The Simple and Complete designs, the firmware builds 18b–18h and their reasons are described at length in the older
`WEBSITE_REFERENCE_for_ChatGPT.md` (§4.0, §4.0a, §10) and in `Smart_Irrigation_System_Reference_FINAL.md` (§19.4.9).

---

## 20. Open items (19 Nov 2026; updated 20 and 23 Nov)

- **Flash ESP1 Plan B** (`ESP1`, *web v.4 (2026-12-02 Plan B + link fix 2 + live, fixes 3, AC on)*: double-click
  `ESP1\FLASH_ESP1.cmd`, then `AFTER_FLASHING.txt`) when the rig can be reached (the
  rules' status index is deployed since 20 Nov). Until then ESP1 (18h) locks itself out of Firebase for long stretches
  (§7.10): on 23 Nov its last report was 20 Nov 06:25 (tlsSkips 140,467, −84 dBm, largest block 16,372 B); restarting it
  at the rig clears that for a while. Root cause and fix: `ESP1\PLAN_B_README.md`.
- The rig's Wi-Fi is weak **at ESP1**: its own readings were −69 to −92 dBm (mean −80 on 17 Nov, −83 on 18 Nov); about
  −67 dBm or better is needed for a reliable link. A CCTV camera streaming well on the same network says little about
  ESP1: a camera usually has a better antenna and position than an ESP32's PCB antenna in a box. Fix at the rig: an
  ESP32 with an external antenna (ESP32-WROOM-32U + 2–5 dBi), a box that isn't metal, or an access point / repeater near it.
- The GSM modem (the SMS backup) reported no network from 19 Nov 19:10 on (`MODEM_RESET|NOREG` every hour, CSQ 99): check
  its antenna and the SIM's load at the rig.
- `browser-check.js` (the older checklist) still needs updating for web v.4 command types.
- `presence/{uid}/sessions` can be filled by any signed-in account (rules can't cap a count): the real fix is Firebase
  App Check. No Content-Security-Policy yet.
- The delete-user-api git repository has no remote; the daily-check job on another PC still targets web v.3.
- An empty folder `web v.4 pure ultrasonic\ESP1_link_rescue` (left from 19 Nov) can be deleted by hand.

---

*The appendices below are generated from the files by `Website_Dev\gen-reference-appendix.js`, so they match the code
exactly on the day this file was written. To refresh them after a change: `cd "web v.4 pure ultrasonic\Website_Dev"` →
`node gen-reference-appendix.js ..\Website appendix.md`, then replace everything from the Appendix A heading down with that
file.*

## Appendix A. Every function in script.js, by section

Generated from `Website/script.js` (9,084 lines, 396 named functions). Line numbers are from the day this file was written and drift with every edit: **search for the name**. The note is the first sentences of the comment above the function, where there is one.

### Crop profiles: the crop library (2026-11-05) (from line 116)

- `stageLabel(key)` · 129
- `builtInCrop(key)` · 133
- `cropFromStore(key, stored, builtIn)` · 144
- `cropLibrary()` · 160 · Every crop in use, by name: the built-ins (as changed, unless removed) and the ones added on this website.
- `findCrop(key)` · 173
- `removedBuiltIns()` · 176
- `cropLabel(crop)` · 179
- `zoneCrop(zone)` · 186 · The crop and stage a column is compared with: its saved choice, or, when that is gone from the list (removed on another device, or not loaded yet), the first there is. Only for showing: nothing is written.

### Auto stage (19 Nov 2026, the owner) (from line 195)

- `stageDaysMissing(crop)` · 208
- `autoStagePath(crop, fromKey)` · 213 · The stages an auto stage started at `fromKey` goes through, with their days; 0-day stages are skipped.
- `autoStageBlock(zone)` · 220 · Why Start isn't available for this column right now ("" = it is).
- `autoStageState(zone, cropArg)` · 232 · The running auto stage, or null when the column has none. valid:false (with why) when it can't be followed any more.
- `autoStageText(zone)` · 260 · One line, in words, for the card.
- `writeAutoStage(zone, autoStage, extra = {}, activity = "")` · 270
- `startAutoStage(zone)` · 278
- `pauseAutoStage(zone, pause)` · 289
- `endAutoStage(zone)` · 300
- `renderAutoStage(zone)` · 308 · Fills a card's auto stage box: the line, and the buttons for an account that may edit zones.
- `syncAutoStages(force = false)` · 337

### Helpers: text, numbers, ages, Firebase's clock, how current ESP1's report is (from line 411)

- `escapeHtml(value)` · 413
- `setText(id, text)` · 417
- `rollNumber(element, text)` · 430
- `hasValue(value)` · 455
- `numberText(value, digits = 1, unit = "")` · 459
- `ampsFromTenthsText(tenths)` · 465 · ESP1 keeps the AC current limits in whole tenths of an amp (5 = 0.5 A); shown with one decimal, as on the LCD.
- `rawText(value, fallback = "Unavailable")` · 469
- `booleanText(value, yes = "OK", no = "Not OK")` · 473
- `numberFromInput(id)` · 480 · Number("") is 0, so a blank field would otherwise pass validation as a real value. These fields are read by plain buttons, not form submits, so the HTML min/max/step attributes never fire on them.
- `signedCurrentText(amps, signed)` · 487 · ESP1 publishes signed current as + = discharging. Below half a rounding step there is no direction worth claiming.
- `deviceTimeText(value)` · 495 · web v.3 publishes all zeros when the RTC's time cannot be trusted. Older firmware could publish whatever a wedged I2C bus returned, with rtcOk still true (seen live: "2165-85-165 165:165").
- `agoText(milliseconds)` · 505 · "3 minutes ago", or "Unavailable" when there is no age to give.
- `formatAge(milliseconds)` · 510
- `serverNow()` · 525
- `snapshotAgeText()` · 529
- `liveAgeText()` · 538 · The age at the top of the dashboard, with the pace ESP1 is reporting at. Both come from ESP1 (meta.refreshMs, and meta.linkMode on web v.4 of 18 Nov 2026 e), so a firmware pace change needs no change here.
- `linkPaceText()` · 549 · "every 30 s", plus why it is slower while the rig works (18 Nov 2026 e, the owner: "during the operation or an upcoming schedule, the system should focus on the operation than the firebase"), and whether it is the live pace a watching page gets (meta.watched, ESP1 from 23 Nov 2026: see beatViewer()…
- `esp1LinkWindowMs()` · 557 · How long one sign of life from ESP1 counts: two report intervals and 15 s, at least 90 s.
- `deviceIsFresh()` · 563 · Whether ESP1's latest full REPORT is current. The numbers on the page are only as new as this.

### Is ESP1 connected? (19 Nov 2026) (from line 568)

- `esp1AnswerRow()` · 578
- `esp1AnswerAt()` · 587
- `esp1Online()` · 589
- `esp1HeardAt()` · 596 · When ESP1 was last heard from at all: its report or its latest answer.
- `esp1HeardText()` · 599
- `commandStillPending(row)` · 616
- `esp1AnswerProof()` · 620
- `isLinkPingRow(row)` · 634
- `parsePong(row)` · 640 · ESP1 Plan B's answer to a ping, parsed; null on every build before it (and on any row that isn't one).
- `newerPong()` · 646 · The newest Plan B answer that is newer than the report, so it says more about now than the report does.

### Late reports, the stops' gate, firmware generations (from line 656)

- `deviceDelayMs()` · 662 · How late ESP1's report is (18 Nov 2026): 0 while it is on time, else its age. ESP1 reports every meta.refreshMs (web v.4 of 18 Nov g: once a minute), so a report older than one more interval, and at least 30 s more, is late.
- `stopOfflineReason()` · 677
- `isV3Firmware()` · 685 · The firmware publishes no version number, so its generation is inferred from a field that only web v.3 sends, and sends unconditionally (system.boardSupply in firebaseUploadLive).
- `v3Only(text)` · 691 · For a value only web v.3 publishes. Older firmware cannot report it at all, which is a different situation from v.3 leaving it out because that sensor isn't answering right now ("Unavailable").

### Accounts and access levels (the rules enforce the same) (from line 695)

- `currentUserIsSignedIn()` · 697

### User approval (from line 701)

- `isOperator()` · 722
- `isApprovedUser()` · 725
- `hasTempAccess()` · 740 · tempAccessUntil is Firebase's time (grantTempAccess() sets it from the server clock), so compare it with Firebase's time too. A PC clock 18 hours slow kept an hour's grant open on this page all day.
- `canAccessPrivilegedTabs()` · 749
- `canSetAcVoltage()` · 762 · The AC voltage and current limits (SET_AC_VOLT, SET_AC_AMP). From 14 Nov 2026 they were for operators and Sub-operators only; on 16 Nov 2026 the owner opened them to 1-hour access too, so they now follow the rest of the System tab. firebase-rules.json allows the same accounts.
- `hasControlAccess()` · 776
- `hasZoneEditAccess()` · 779
- `syncZoneEditCapability()` · 793

### Status chips, the connection line, toasts and status lines (from line 800)

- `setDeviceStatus(id, text, tone = "off")` · 802
- `setConnection(connected, label)` · 810 · connected: true, false, or "delayed" (18 Nov 2026: connected, but ESP1's reports are late; see deviceDelayMs()).
- `toastDurationForCount(count)` · 829
- `rescheduleToasts()` · 833
- `dismissToast(id)` · 841
- `showToast(message, tone = "", onClick = null)` · 860 · onClick (optional): what a click on the toast does as well as dismissing it, e.g. open the tab it is about.
- `setCommandStatus(text, tone = "")` · 881

### Why a control is off right now: busy rig, forced run, hold-to-run (from line 901)

- `rigBusyReason()` · 903
- `forceRunBlockReason()` · 921 · FORCE_RUN's own gate in firebaseCommandTick(): idle, nothing armed, no pump test. Its Manual/Test check is left to ESP1, which refuses with a clear reason: the snapshot ESP1 forces when a hold is released can still carry "held" (see the note for the master), and the next one is a minute away, so ch…
- `holdBlockReason(target)` · 935 · A hold has no command row, so ESP1 can't refuse one out loud: pulseTick() just never starts the relay, and the page went on to report the press as if it had run. TEST_MODE and ACTIVE_STATE alone don't count here, because this page's own pulse, hold or pump test causes them, and ESP1's report that i…
- `actuationsAreOff()` · 947 · ESP1 sends no report when actuations are switched on or off, so its next one can be a minute away. Its reply to the command says the same sooner, so the newer of the two counts, as for a column's settings (zoneSettings()).

### Rig lock (2026-11-05) (from line 956)

- `rigLocked()` · 972
- `lockKnown()` · 975
- `myDisplayName()` · 979 · The name the rules accept with a lock: the account's own, or "Operator" for an operator account.
- `lockWaitingText()` · 984 · "Locking…" or "Unlocking…" while a request from this page hasn't shown up in ESP1's report yet.
- `lockTimeText(at)` · 994
- `lockSourceText()` · 1002 · Who locked it. ESP1 doesn't say, so this goes by the newest lock sent from this website: it counts unless a report since has shown the rig unlocked, in which case the lock now on was set at the rig.
- `renderRigLock()` · 1013
- `toggleRigLock()` · 1053

### Pumps and valves switch (Controls) (from line 1070)

- `renderActuationSwitch()` · 1076
- `toggleActuations()` · 1110
- `waitForActuationReply(key)` · 1122
- `syncControlAvailability()` · 1129
- `initializeFirebase()` · 1303
- `attachDatabaseListeners()` · 1393

### Website title (19 Nov 2026, the owner) (from line 1502)

- `siteTitle()` · 1512
- `applySiteTitle()` · 1518
- `previewSiteTitle()` · 1532
- `saveSiteTitle()` · 1539
- `resetSiteTitle()` · 1551

### The connection line, and redrawing when ESP1 goes quiet (from line 1564)

- `syncConnection()` · 1568 · The top bar and sidebar. Called from a snapshot, from the 1 s tick when ESP1 goes quiet, and when this browser's own connection changes.
- `syncFreshness()` · 1582 · A rig that stops reporting sends nothing to react to, so nothing else would redraw the page: the top bar would go on saying it's connected, and a pump last reported running would stay lit, for as long as the page stayed open.
- `detachDatabaseListeners()` · 1595

### Sign-in screens and this account's own record (from line 1619)

- `showAuthForm(which)` · 1621
- `syncLiveDataAccess()` · 1638 · Readings are for approved accounts and operators only: pending, restricted, rejected and blocked accounts must not see them. The rules enforce that when a listener starts, but a listener that is already running isn't reliably cut off when an operator restricts the account later, and what the page a…
- `attachUserStatusListener(uid)` · 1661
- `detachUserStatusListener()` · 1728
- `renderAccountStatus(record)` · 1756
- `renderBlockedScreen()` · 1788 · Full-screen takeover for a blocked ("disabled") account -- deliberately bypasses the fault banner, the account-status banner, and the normal dashboard entirely. Re-checked on every account-status snapshot (see attachUserStatusListener()), so an Unblock takes this away live without a reload, same as…
- `syncTakeover()` · 1795 · While the blocked or waiting page is up, the site itself isn't laid out at all (body.takeover in style.css).

### Waiting page and access requests (2026-11-05) (from line 1803)

- `renderWaitingScreen()` · 1826
- `attachMyRequestsListener(uid)` · 1842
- `detachMyRequestsListener()` · 1851
- `renderRequestControls(slot, kind)` · 1859 · One request button with its state, in a slot of the page: "waiting" (the waiting page), "zones" (Zone profiles) or "control" (the Controls tab). Each slot has #<slot>RequestBtn, #<slot>RequestState and #<slot>RequestWithdraw.
- `renderAccessRequests()` · 1883 · Every request slot on the page, from the account's own status and grants.
- `sendAccessRequest(kind)` · 1897
- `withdrawAccessRequest(kind)` · 1907
- `releaseHoldsThenSignOut()` · 1927 · Releases whatever this session holds, THEN signs out. Signing out first drops those writes, since writeManualHold()/writeTestHold() need a signed-in user, and leaves want:true in the database.

### Which tabs and panels this account sees (from line 1939)

- `refreshOperatorUI()` · 1941
- `syncHelpAudience()` · 1995

### User Management: listeners and presence (from line 2002)

- `attachUserManagementListener()` · 2004
- `detachUserManagementListener()` · 2017
- `presenceStatus(uid)` · 2046 · What User Management says about an account, from its pages' entries. Records written before 5 Nov 2026 have only {online, lastChanged}; their "online" can be stale for weeks, so only lastChanged is used, as a last-seen time.
- `attachPresenceWatch()` · 2061
- `detachPresenceWatch()` · 2069

### Access requests, the operators' side (2026-11-05) (from line 2075)

- `attachRequestsWatch()` · 2084
- `detachRequestsWatch()` · 2094
- `waitingRequests()` · 2103 · Waiting requests, oldest first. Never one from an operator account (the rules don't let one exist anyway).
- `requesterName(uid)` · 2113
- `openUserManagement()` · 2117
- `announceNewRequests()` · 2121 · The pop-up. On the first read, several waiting requests are summed up in one; after that each new one gets its own.
- `renderRequestsBadge()` · 2133
- `requestsSectionHtml()` · 2152
- `answerAccessRequest(uid, kind, accept)` · 2175 · Accepting gives the access (or the status) and clears the request in one write; declining keeps it, marked, so the account sees the answer and can ask again.
- `attachActivityWatch()` · 2200
- `detachActivityWatch()` · 2208
- `recentActivityFor(uid)` · 2215 · Newest-first, capped at 15 -- a recent-history glance, not a full audit trail (irrigation/commands + ESP1's own SD log already are the real record of everything that happened).
- `attachPresence(uid)` · 2233
- `detachPresence()` · 2253
- `notePresenceUse()` · 2270 · A tap, a key or scrolling while this page is on screen: the account is in use.

### User Management: the account list and its actions (from line 2314)

- `renderUserManagement()` · 2316
- `async deleteUserAccount(uid)` · 2432 · The one privileged operation this static site cannot do itself: deleting another user's Firebase Auth identity. Calls the operator-only endpoint in delete-user-api/ (a separate Vercel project -- see its own file for why: no client SDK call can delete a different uid's account, only the Admin SDK ca…
- `async grantTempAccess(uid)` · 2468 · Bug report (2026-09-10): granting temp access failed with PERMISSION_DENIED for BOTH operator accounts. Traced to this machine's system clock running ~18.5 hours behind real time (confirmed against an external HTTPS Date header) -- Date.now() + TEMP_ACCESS_DURATION_MS landed the computed tempAccess…

### Column profiles (website only) and the activity log (from line 2601)

- `writeZoneProfile(zone, extra = {})` · 2603
- `logActivity(what)` · 2631 · Best-effort per-account activity trail (2026-09-10), operator-viewing-only -- see renderUserManagement(). A failure here must never affect the action it records, so it has its own silent catch. auth.currentUser can legitimately be null by the time this runs, if the user signed out just after the ac…

### Sending commands, and announcing ESP1's replies (from line 2661)

- `forcedRunHasStarted()` · 2663
- `announceCommandReplies()` · 2670
- `queueCommand(type, payload = {}, options = {})` · 2700
- `sendFromPanel(show, type, payload = {}, options = {})` · 2804 · For a panel with its own result line. queueCommand() can refuse to send (cooldown, stale snapshot), and without this the line would go on saying "Sending to ESP1…" although nothing was ever sent.
- `resultLine(id)` · 2813 · The "show" function sendFromPanel() needs, for a panel with a plain result line.
- `activitySummary(type, payload)` · 2826 · Short, human-readable "what did they do" label for the activity trail above -- deliberately NOT the full command detail (that lives in irrigation/commands itself, and needs ESP1's own reply to mean anything); just enough context to recognise the action at a glance in User Management. In plain words…
- `queuedStatusText(type, payload, emergency)` · 2866 · The status line shown the instant a command is queued -- before ESP1 has even seen it, let alone acted on it. Every branch must say "queued", never claim an outcome.

### Zone profiles: one card per column (from line 2875)

- `clearZoneDrafts()` · 2911
- `zoneNote(id)` · 2919 · The card's result line, for a note that should outlive the card being rebuilt.
- `saveZoneName(zone)` · 2929 · Saves a column's website name with its crop choice (config/zones/{id}). The rules allow any approved account, the same as the crop choice, and check the length.
- `numberOrNull(value)` · 2944
- `multiRunSupported()` · 2952
- `windowPairs(list)` · 2955

### Operation and day plan (2026-11-18, user request) (from line 2961)

- `ymdOfDate(date)` · 2974
- `validYmd(value)` · 2977
- `ymdToDayNumber(ymd)` · 2985 · Whole days, counted in UTC so a daylight-saving change in the viewer's own time zone can't skip or repeat a date.
- `dayNumberToYmd(day)` · 2989
- `ymdAddDays(ymd, days)` · 2993
- `monthOfYmd(ymd)` · 2994
- `ymdLabel(ymd)` · 2995
- `rigTodayYmd()` · 3001 · ESP1's date: a plan's days are its days. The browser's own date only while ESP1's clock can't be read.
- `planSupported()` · 3002
- `planMarksFrom(text, fromYmd)` · 3006 · {yyyymmdd: "M" | "A"} for the marked days of a plan text that starts at fromYmd; null without a usable text.
- `planTextFrom(marks, todayYmd)` · 3013 · The text ESP1 takes, from today: one character a day, trailing defaults cut off, so "" means no plan at all.
- `operationOn(s, ymd)` · 3019 · What applies on a day: that day's mark, else the column's default.
- `plannedDays(marks, todayYmd)` · 3024 · The marked days from today on, in order.
- `planCalendarHtml(id, { month, marks, defaultOp, today, editable, locked = false })` · 3039 · locked: shown but not clickable, while ESP1 can't take a plan yet (firmware before 18 Nov 2026).

### A column's settings as ESP1 has them, in words (from line 3075)

- `zoneSettings(id)` · 3078 · What ESP1 has for a column right now.
- `windowListText(windows)` · 3143 · "6:00 AM – 7:00 AM", "6:00 AM – 7:00 AM and 12:00 PM – 1:00 PM", ... (the 12-hour clock since 18 Nov 2026)
- `scheduleText(id, sched, windows)` · 3147
- `targetsText(targets)` · 3156
- `rigControlBlock()` · 3168 · The same gate as every other control that reaches the rig (normalAllowed in syncControlAvailability()), as words: why a column's switch or Save to rig is off, or "" when they can be used.
- `dayTallyText(t)` · 3178 · "Today: watered twice (10.0 L), nutrients once (12 mL)." from a column's zones.today, or "" when ESP1 doesn't send it.
- `zoneTodayText(id, s, runs)` · 3192 · How far through today the column is, in a few words: "Not watered yet", "Done for today · Watered once (5.0 L)", "Manual day: no scheduled watering". Only ESP1 from 5 Nov 2026 reports runsToday, from 6 Nov the tally (zones.today).
- `renderZoneSummary(zone)` · 3215 · The card's own words for what ESP1 does with the column (18 Nov 2026, the owner's second round: short, under this week's plan, with the long explanations in the (i) icons). Runs on every snapshot and command update.

### Day plan views (18 Nov 2026) (from line 3243)

- `weekdayShort(ymd)` · 3248
- `renderZoneWeek(id, s = zoneSettings(id)` · 3253
- `renderPlanView(id, s = zoneSettings(id)` · 3294
- `renderPlanEditor(id)` · 3337 · Inside Edit settings: the draft's plan, where a click changes a day.
- `cyclePlanDay(id, ymd)` · 3352
- `shiftMonth(month, step)` · 3362
- `planChangeWords(before, after, today)` · 3390 · The plan's changes in words, for the editor's "You changed ..." line.

### ON/OFF switch (from line 3402)

- `renderZonePower(id, s = zoneSettings(id)` · 3403
- `toggleZonePower(id)` · 3421
- `confirmEnableColumn(id)` · 3442 · ESP1's column list is editable from here, but ESP2's is compiled into its firmware. Turning on a column that ESP2 has off makes ESP2 refuse every run for it: ESP1 raises COL_MISMATCH (a Major alert and SMS) and skips the column for the day.

### Edit settings (from line 3446)

- `winInputId(prefix, id, w)` · 3448 · The editor's watering-time boxes: window 1 keeps the ids it has always had, the rest are numbered (cfgWinStartA2).
- `suggestWindow(w, prevEnd)` · 3456 · Where a newly added watering time starts: ESP1's default for it when that comes after the time above, otherwise an hour long, an hour after the time above. Either way it is checked like a typed one.
- `sameWindows(a, b)` · 3462
- `openZoneEditor(id)` · 3466
- `closeZoneEditor(id)` · 3491
- `fillZoneForm(id)` · 3498 · Copies the draft into the form. Called whenever the card is built.

### A column's Soil moisture lines in Edit settings (18 Nov 2026 b) (from line 3517)

- `syncLinePair(el)` · 3519 · The slider and the box of one line hold the same number.
- `syncLineInputs(id)` · 3525 · Each line shows its own value, or, while "Same as the System tab" is ticked, the default, greyed out.
- `renderLinePreview(id)` · 3544 · The bar under the two lines: dry (waters) up to Soil start, good up to Too wet, too wet above, and where the soil is now.
- `fillWindowRow(id, w)` · 3561
- `syncZoneTimeInputs(id)` · 3571 · The times only mean something for "My own time", so they are greyed out otherwise. Only as many rows as "Waterings a day" asks for are shown.
- `readZoneForm(id)` · 3588
- `zoneEditPlan(id)` · 3637 · What the editor would change, as ESP1's own fields plus words for the person. Also checks each value against the firmware's limits, so a bad one is refused here rather than by ESP1.
- `renderZoneChanges(id)` · 3717
- `syncZoneSaveButton(id)` · 3730
- `saveZoneEditor(id)` · 3738
- `fillTargetsFromCrop(zone)` · 3754 · The crop profile is the page's own planning note; the rig only learns a target through SET_COLUMN. This copies the profile's numbers into the editor without sending, so they go through the same review.
- `saveColumnSettings(id)` · 3767 · Saved setups: the editor's values under a name, kept with the page's own zone config (ESP1 never reads it). Older saves, from the form this replaced, use the same fields; their "enabled" is ignored, because turning a column on or off is the switch's job.
- `loadSavedSetup(zone, key)` · 3796

### Zone cards: building them, their readings and gauges (from line 3818)

- `renderColumnCommandResults()` · 3822 · Each column's latest SET_COLUMN outcome, under its own card, in words. ESP1's own reply follows in brackets, and the dashboard's Command status keeps the full record.
- `renderZonesUI()` · 3851
- `populateStageOptions(zone, stageSelect)` · 4164 · The crop's own stages, in their order. The column's saved stage isn't changed here even when it is missing (see zoneCrop()): the crop list can arrive after the columns, and a stage added on another device may not be here yet.
- `updateZoneTargets(zone)` · 4172 · The crop profile's reference numbers, under each reading. Planning only: ESP1's own targets are the card's Targets line.
- `zoneMetric(zone, metric, id, digits, unit, targetKey)` · 4183
- `updateSoilEc(zone)` · 4199 · The 7-in-1 probe's EC register reaches the page as a whole number in µS/cm: the Nano sends it with no decimals and ESP1 doesn't scale it (calNpkScale in the firmware). The crop table holds mS/cm, as agronomy tables do.
- `updateZoneReadings()` · 4213
- `moistureGaugeSvg(id)` · 4236
- `placeGaugeTick(line, pct)` · 4246
- `updateMoistureGauge(zone)` · 4258

### Crop profiles: the library panel under the columns (2026-11-05) (from line 4279)

- `canEditCrops()` · 4289
- `columnList(ids)` · 4294 · "A", "A and B", "A, B and C"
- `columnsUsing(cropKey, stageKey)` · 4297
- `columnWord(ids)` · 4300
- `newStageKey()` · 4304
- `newDraftStage(name = "")` · 4307
- `cropNumber(value)` · 4311
- `stageTableHtml(crop)` · 4315
- `cropCardHtml(crop, showActions)` · 4333
- `cropEditorHtml(draft)` · 4362
- `fillCropForm()` · 4408
- `readCropForm()` · 4421
- `cropDraftProblems()` · 4434 · What stops the draft being saved, in words. The same limits as the rules on irrigation/config/crops.
- `renderCropProblems()` · 4473
- `renderCropLibrary()` · 4482
- `openCropEditor(key)` · 4521
- `closeCropEditor()` · 4539
- `saveCropDraft()` · 4546
- `removeCrop(key)` · 4586
- `restoreCrop(key)` · 4610 · Back to the website's own version of a built-in crop, whether it was changed or removed.

### Thresholds as ESP1 reports them (from line 4679)

- `soilStartPercent()` · 4683 · ESP1 doesn't report its Soil start %, so this is the last value sent from this website (in the commands still listed), or the firmware's default.
- `soilWetDefault()` · 4700
- `wetEffPercent(wet, start)` · 4704 · The Too wet line that applies with a given Soil start (ESP1's wetEffPct()).
- `thresholdsSupported()` · 4705
- `zoneThresholdsSupported()` · 4706
- `resPausePercent()` · 4708 · Below this no run starts (ESP1 reports 18 to 50 %; older firmware is fixed at 18 %).
- `zoneStartPercent(id)` · 4712
- `tankReadingText(pct, litres, status)` · 4716

### The live dashboard: tanks, lamps, run progress, forced-run form (from line 4725)

- `updateDashboard()` · 4727
- `setPumpLamp(id, on, fresh = true)` · 4806 · On an old report the lamps say UNKNOWN, never OFF (18 Nov 2026): a stale snapshot must not read as "definitely idle".
- `boardSupplyText()` · 4811
- `forceColumnsDisabled(columns)` · 4819 · ESP1 only waters the enabled columns in a request: "AB" with B disabled sends the full volume to A without saying so. So a column ESP1 reports as disabled, and any combination that includes it, can't be chosen here.
- `syncForceColumnOptions()` · 4823
- `syncForceOffColumns()` · 4842
- `syncPulseTargetOptions()` · 4874 · The Timed pulses list says the same about its push-to-column targets. The choice itself is left alone, because this list has no empty entry to fall back to; the Run pulse button refuses it instead.
- `updateRunProgress(run)` · 4886

### Diagnostics: groups, health summary, link health (from line 4926)

- `diagnosticGroup(title, rows)` · 4928
- `gsmSignalText(rssi)` · 4948 · The modem's AT+CSQ scale. ESP1 sends -1 until it has a reading and 99 for no signal, and the LCD shows both as "--".
- `bootText()` · 4968
- `calibrationGroups(c)` · 4979 · The calibration ESP1 reports (diagnostics.calibration, firmware of 18 Nov 2026), as Diagnostics card groups.
- `healthItems()` · 5000
- `renderHealthSummary()` · 5049
- `wifiQualityText(rssi)` · 5068 · What a Wi-Fi signal means for ESP1's reports (18 Nov 2026; dBm, nearer 0 is stronger). The secure uploads start to fail below about -70; on 17 Nov the rig sat at -75 to -90 and about one upload in three failed some mornings.
- `linkHealthRows(fb)` · 5080 · ESP1's link health (firmware of 18 Nov 2026 c): reports sent and failed, new TLS sessions (each one a pause of a second or two) and its free memory, all since its last start. "Not reported" on older firmware.
- `tlsPoolText(pool)` · 5108 · ESP1's TLS buffer pool (firmware "link fix", 20 Nov 2026): slots reserved at start, buffers served (two per connection), and buffers it could not serve (a second connection at the same time; the free memory served those).
- `renderDiagnostics()` · 5117

### Command status: history, ESP1's replies explained, withdraw (from line 5181)

- `commandStatusTone(status)` · 5183
- `formatTimestamp(timestamp)` · 5191
- `explainNotSafelyIdle()` · 5204 · C-H1 workaround (audit): the CURRENTLY-FLASHED ESP1 firmware rejects FORCE_RUN with the single generic string "system is not safely idle" for any of 7 different internal conditions, with no way to tell which one fired. A reflash would fix this at the source (the dev-tree firmware already gives a sp…
- `explainCommandDetail(detail)` · 5261
- `commandDetailText(command, fallback)` · 5273 · One place for turning ESP1's reply into words, for every panel that shows a command's outcome.
- `latestCommandOfType(type)` · 5324 · The newest command of one type, for a panel that shows that command's outcome inline.
- `renderCommandHistory()` · 5338
- `canWithdrawType(type)` · 5393 · Who may take a queued row back (2026-11-05, as the rules): Control for any row, Edit zones for a column's settings.
- `withdrawCommand(id)` · 5399 · Only for a row still "queued": once ESP1 has picked it up the rules refuse the write, and if ESP1's reply lands just after this one it overwrites it. So the row itself is the only honest result.

### Fault / recovery banner (from line 5421)

- `explainFaultCode(code)` · 5456 · Diagnostic-detail decoder for fault codes that carry extra machine-readable detail after the location (ESP1's holdFault() "|pulses=" for FLOW_FAIL, and the equivalent enrichment on SOIL_MISSING). Returns "" for anything it doesn't recognise so callers can just append when non-empty, rather than gue…
- `faultCodeIn(text)` · 5660 · The first known code in a fault text: "MAJ|SENSOR_FAIL|INA226", "ESP2_DEGRADED PUMP_WEAK|..." and the like.

### Tank check (18 Nov 2026) (from line 5663)

- `tankCheckBlockReason()` · 5670
- `renderTankCheck()` · 5678
- `faultInfoText(text)` · 5713 · "Mixing tank overfilling. Pumps stopped.
- `updateFaultBanner()` · 5720

### Armed forced-run countdown (from line 5805)

- `countdownEndedAfter(stamp)` · 5825 · Has a reply written after this moment ended the countdown? ESP1 doesn't publish a snapshot when one ends, so its last snapshot can go on saying "armed" for up to a minute.
- `armedRowFromCommands()` · 5834
- `updateForceArmed()` · 5848

### Up next (2026-11-06) (from line 5893)

- `rigNow()` · 5907 · ESP1's own time now: its clock at its last report plus the report's age. Null when its clock can't be trusted.
- `dayStart(date)` · 5916
- `clockText(date)` · 5920
- `upNextItems(now)` · 5924
- `upNextBlockText()` · 5990 · Why nothing on the list may happen, in words: the standing reasons ESP1 publishes.
- `renderUpNext()` · 6005

### Raw sensor diagnostics (from line 6048)

- `ageFlag(ms)` · 6049
- `renderRawSensors()` · 6057

### Per-column firmware configuration (from line 6118)

- `hhmmToMinutes(value)` · 6119
- `minutesToHhmm(mins)` · 6125
- `clock12(mins)` · 6134 · Times as words (18 Nov 2026, the owner: "6:00 – 8:00, with am or pm each", for every time shown): the 12-hour clock, "6:00 AM", "12:30 PM". minutesToHhmm() above stays for <input type="time"> values, which take 24-hour text; those boxes themselves follow the device's own clock setting.
- `clockSpan(a, b)` · 6140
- `timeOfDayText(date, seconds = false)` · 6142 · A Date's time of day, the same way ("6:05 PM"), with seconds when asked ("6:05:09 PM").
- `dateTimeText(value)` · 6147 · A moment as "18 Nov 2026, 6:05 PM" (a Date or milliseconds).
- `rigTimeText(text)` · 6153 · ESP1's own "2026-11-18 14:05:09" text, its times turned to the 12-hour clock ("2026-11-18 2:05:09 PM").
- `renderPanelCommandResults()` · 6180
- `submitForceRun(event)` · 6193 · Forced run. Payload keys and bounds are the firmware's, verified against firebaseCommandTick(): columns / liters / doseMl{A,B,C}.
- `bindAll(ids, handler)` · 6404 · One handler for every copy of a control, so the copies cannot drift.

### System tab: Set Clock, Thresholds, Restore Defaults, Lock Screen status (from line 6428)

- `updateSystemTab()` · 6575 · ESP1's own time and clock health, for Set Clock. The rig lock panel is drawn by renderRigLock().
- `updateAcVoltPanel(system)` · 6609 · AC voltage limits. ESP1 publishes the window (acVoltMin/acVoltMax) and, once a pump has run since it started, the last AC voltage measured with its age at that snapshot (acVoltLast/acVoltLastAgeMs).
- `updateAcAmpPanel(system)` · 6630 · AC current limits (2026-11-16). ESP1 publishes them in tenths of an amp (acAmpMin10/acAmpMax10) and, once a pump has run since it started, the last pump current measured, in amps, with its age at that snapshot (acAmpLast/AgeMs).

### Manual/Test tab (from line 6649)

- `writeManualHold(want)` · 6669
- `writeTestHold(want, bit)` · 6709 · Hold-to-run (2026-09-10): mirrors writeManualHold()'s own gate/seq pattern, but writes irrigation/testHold = {seq, bit, want} -- ESP1's firebasePollTestHold() arms/holds/releases the SAME ESP2 TEST,HOLD/TEST,RELEASE dead-man protocol the LCD Testing screen and the Timed-pulses feature above already…
- `mtHoldStop(clearedByRelease, stoppedAtCap = false)` · 6740
- `mtHoldStart(btn)` · 6759
- `reportHoldResult(target, ms, stoppedAtCap)` · 6839 · The pulse verdict comes back as the command's own status detail (see renderPulseResult() above); hold-to-run has no command entry to read back (testHold isn't a queued command, just a live node). So this can only report how long the button was held, not that a relay ran: ESP1 may have refused the h…
- `requestManualHold()` · 6848
- `releaseManualHold()` · 6860
- `manualHoldState()` · 6881
- `renderManualHold()` · 6896 · Reflect what ESP1 decided. The controls stay hidden until it actually says "held" -- the gate's Proceed button reveals them, but only once the rig has agreed to hand over control.
- `setManualTestArmed(on)` · 7005
- `updatePulseNote()` · 7027
- `renderPulseResult()` · 7052 · The pulse verdict comes back as the command's own status detail, which ESP1 fills in with the meter count. Read the newest TEST_PULSE out of the command feed rather than inventing a second telemetry path for it.

### Pump selector switch (Manual/Test, 2026-11-16) (from line 7064)

- `latestServoMove()` · 7078
- `servoMoveInFlight()` · 7084
- `servoMoveConfirmed(row)` · 7092 · ESP1's answer: "SERVO OK: selector on the TRANSFER side" once the Nano confirmed it. ESP1 of 15 Nov also answers "completed" when it wasn't confirmed, so only those words count as a confirmed move.
- `renderServoSwitch(normalAllowed, normalTitle)` · 7096
- `sendServoMove(target)` · 7142
- `renderFlowMeters()` · 7163
- `renderExercise()` · 7187
- `sweepSecondsOrReject(inputId)` · 7247 · The Diagnostics tab has its own sweep button; both queue the same DIAG_SWEEP and fill both tables. Both are plain buttons (not form submits), so the HTML min/max on the paired input never fires -- same reason every other actuating numeric field on this page validates in JS before sending.
- `refreshThemeButton()` · 7295

### Refresh (2026-11-17; "link lite" since 18 Nov 2026 g) (from line 7315)

- `refreshWaitMs()` · 7342 · How long Refresh waits for ESP1's report: ESP1 reads the request within ~6 s and answers at most every 10 s (30 s busy).

### Link pings (from line 7348)

- `canLinkPing()` · 7355
- `pendingLinkPing()` · 7360 · A ping still waiting for ESP1, from any page. One at a time is enough for everyone.
- `sendLinkPing()` · 7368 · Resolves with the ping row's id ("" when none could be sent). Not through queueCommand(): no cooldown, toast or activity entry, and any approved account may send it (the rules allow exactly this row, and nothing more).
- `syncLinkPings()` · 7393 · Keeps the queue tidy, from the commands listener and the 1 s tick (at most every 5 s): - a ping ESP1 hasn't read is withdrawn (this page's own after LINK_PING_WAIT_MS, anyone's after 3x that), so ESP1 skips it later; - a ping ESP1 has finished with (rejected / completed), or one withdrawn, is delet…

### Asking ESP1 for a report, and the automatic link check (from line 7415)

- `askForReport()` · 7418 · Ask ESP1 for one report now. The rule takes refreshAt within the last minute and at most every 2 s.

### Live while watched (23 Nov 2026) (from line 7426)

- `beatViewer(atOnce)` · 7437
- `syncAutoRefresh()` · 7450 · From the 1 s tick and on visibility changes: show Refresh to the accounts that may use it, tell ESP1 this page watches (beatViewer()), ask for a report when the page comes (back) into view, and check the link with a ping when ESP1's regular report is overdue.
- `nudgeFirebaseReconnect(onReturn)` · 7481
- `refreshStatusText(text, clearAfterMs)` · 7495
- `requestRefresh()` · 7503
- `syncRefreshProgress()` · 7534 · From both listeners while a Refresh is out: ESP1's answer first (a status on the ping, ~3 s), then its report.
- `finishRefresh(gotReport, message)` · 7549

### SD card logs (2026-11-17: the Supabase upload expired; the daily CSV now comes through Firebase) (from line 7567)

- `logDayLabel(day)` · 7574
- `syncLogsListener()` · 7579
- `logStateText(entry)` · 7607
- `renderLogs()` · 7624
- `async downloadLog(day, button)` · 7640
- `sendLogRequest(day, noteId)` · 7671 · Ask ESP1 to send one day's log (irrigation/logRequest). noteId = where to say what happened.
- `logUploadStalled(entry)` · 7696
- `todayLogDay()` · 7701 · The rig's date: its log files are named by its own clock. The browser's date only while ESP1's can't be read.
- `selectedLogDay()` · 7705
- `logRequestBlockReason()` · 7710
- `logDayBeingSent(day)` · 7725
- `renderLogRequest()` · 7731
- `renderLogToday()` · 7757 · "Download today's log" (19 Nov 2026): what the website already holds for the rig's today, never a request. ESP1 Plan B keeps it current by itself, adding only the new lines (index `sync: "auto"`); 18h only sends it when asked.
- `requestLogUpload()` · 7778

### Info icons and the Help tab (from line 7839)

- `closeInfoPopover()` · 7841
- `openInfoPopoverFor(icon)` · 7851
- `initInfoIcons()` · 7887

### Help tab (from line 7910)

- `helpAudienceAllowed(audience)` · 7916 · Help tab ------------------------------------------------------------------------------------------- Static text in index.html: how the rig decides, how to do each task, and what every word means. Each entry is a <details> with an id, so an info icon's "Read more in Help" can open the right one.
- `helpEntryAllowed(entryId)` · 7926
- `filterHelp(query)` · 7930
- `openHelpEntry(entryId)` · 7948

### Simple mode (18 Nov 2026) (from line 7960)

- `storedUiMode()` · 7969
- `uiMode()` · 7972
- `applyUiMode(mode, { save = false, focus = false } = {})` · 7976
- `initModeSwitch()` · 7994
- `syncAccountBadge(user = auth?.currentUser)` · 8025 · Who is signed in (18 Nov 2026, the owner: "show the user account name"): the name on the account's own record (given at sign-up, users/<uid>/name), else the part of the address before the @. Its first letter is the avatar, and the whole address is in the tooltip.
- `sSet(id, text)` · 8040 · Small setters that only touch the page when something changed, as this runs every second.
- `sAttr(el, name, value)` · 8046
- `sTone(id, tone)` · 8049
- `sIcon(useId, symbol)` · 8053
- `sBar(id, pct, stale)` · 8057 · A level bar: fills to pct (0 to 100 shown; a tank can read over 100 %), or empties and says so when there is no reading.
- `simpleStageText(run)` · 8080
- `lowerFirst(text)` · 8084 · The same words mid-sentence ("Watering column A: getting ready.").
- `simpleTesting()` · 8090 · Whether someone is testing by hand (Manual/Test on this site, the LCD's tests, or a pump exercise). ESP1's pump flags only follow a run's stages, so during a test a pump can be running while they say off: the page must not claim idle.
- `simpleSituation()` · 8097 · The one-line situation for the big status card, worst first: unknown, connection lost, a problem that stops the rig, running, something worth knowing, idle.
- `renderSimpleTank(prefix, pct, litres, status, stale)` · 8145 · The reservoir or mixing tank card.
- `simpleSoilState(id)` · 8161 · A column's state in plain words, from its moisture against ESP1's Soil start % and the crop profile's moisture. Nothing invented: ESP1 waters below Soil start %, and the crop profile's number is this site's own reference.
- `renderSimpleSoil(stale)` · 8189
- `renderSimpleActivity(fresh)` · 8210
- `simpleNextBlockText()` · 8259 · Why the next watering may not happen: upNextBlockText()'s reasons, in Simple mode's plain words.
- `renderSimpleNext(fresh)` · 8273
- `renderSimpleMore(fresh)` · 8302
- `renderSimpleDashboard()` · 8318 · Everything on the Simple dashboard. Runs with every snapshot and every second (ages, countdowns, freshness).

### The watering-plan calendar on the dashboard (from line 8382)

- `syncDashPlanToggle()` · 8384
- `renderDashPlan()` · 8398
- `sInstant(el, apply)` · 8533

### The water's surface (18 Nov 2026, the owner: "make the water blue, and it must wave with physics") (from line 8540)

- `surfSim(key, t, max)` · 8550
- `surfPushes(s, dt)` · 8556 · One frame's pushes, in px/s² per point (continuous sources) or px/s (single kicks).
- `surfStep(s, dt)` · 8587
- `surfSlosh(s, change)` · 8605 · A level change sloshes it: one side up, the other down, more for a bigger change.
- `surfacePath(inner, ys, offset = 0, mirror = false, scale = 1)` · 8610 · The surface as a smooth curve through the points, filled down past the tank's bottom (the tank clips it).
- `surfDraw()` · 8620
- `surfShouldRun()` · 8631
- `surfLoop(time)` · 8634
- `surfWake()` · 8643 · Starts or stops the water to match whether it should move and anyone can see it. Stopped, it lies flat.
- `simpleTankSvg(key, t, name)` · 8654
- `simplePumpSvg(key, p, name, label)` · 8689 · Four blades, so the impeller's box is centred on its hub and it turns in place (transform-box: fill-box).
- `simpleBottlesSvg(L)` · 8701 · The bottles in a row over the mixing tank, each with its name over it; their lines join one dosing line that runs into the tank's top.
- `buildSimpleDiagram(name)` · 8723
- `updateSimpleDiagram(fresh, stale)` · 8779
- `initSimpleDiagram()` · 8891
- `zoneHeroHtml(id)` · 8919
- `zoneArtSvg(id)` · 8945 · A strip of field along the bottom of each card (the owner: "trees and grass ... more colour"): rolling ground, grass, young plants and trees, drawn here, a little different for each column. Decorative only.
- `renderSimpleZone(zone)` · 8970
- `syncZoneReadingsFold(id)` · 9010
- `syncCropFold()` · 9030
- `syncDoseToggle()` · 9049

## Appendix B. Top-level constants (UPPER_CASE) in script.js

Name · value (shortened) · line · the comment on that line, if any.

- `MAX_STAGES` = `10` · 127
- `COMMAND_COOLDOWN_MS` = `10000` · 388
- `TEMP_ACCESS_DURATION_MS` = `60 * 60 * 1000` · 393
- `FORCE_MAX_LITERS` = `20` · 398
- `FORCE_MAX_DOSE_ML` = `500` · 399
- `FORCE_MIN_DOSING_LITERS` = `6.3` · 403
- `RTC_YEAR_MIN` = `2025` · 405
- `RTC_YEAR_MAX` = `2099` · 406
- `SERVO_TARGETS` = `{ servoL: "TRANSFER", servoR: "BOOSTER" }` · 409
- `NUMBER_ROLL_MS` = `450` · 428
- `ESP1_ANSWER_STATUSES` = `new Set(["received", "accepted", "rejected", "completed", "failed"])` · 606 · as the rules list them
- `RECEIVED_ANSWER_MAX_MS` = `3 * 60 * 1000` · 615
- `LINK_PING_ACTION` = `"ping"` · 633
- `STOP_ELSEWHERE` = `"Use the physical cutoff, MODE + BACK on the unit, or SMS STOP,ALL."` · 676
- `OPERATOR_UIDS` = `["KaiqrwlOHeVdebbokPxZfcFLZiu2", "C8V39t4EDgUgjOt9GA6OeMukMsw2"]` · 709
- `BACKUP_OPERATOR_UID` = `"C8V39t4EDgUgjOt9GA6OeMukMsw2"` · 710
- `ESP1_DEVICE_UID` = `"6hNg56ldAaSmpnodG1Xla0vn61O2"` · 713
- `NO_CONTROL_TITLE` = `"Needs control access. Ask an operator for it on the Controls tab."` · 782
- `NO_ZONE_EDIT_TITLE` = `"Needs access to edit zone profiles. Ask an operator for it at the top of Zone profiles."` · 783
- `TOAST_BASE_MS` = `10000` · 824
- `TOAST_MIN_MS` = `2500` · 825
- `LOCK_EXEMPT` = `new Set(["EMERGENCY_STOP", "DISABLE_ACTUATIONS", "CANCEL_FORCE", "ACK_FAULT", "LCD_LOCK"])` · 962
- `LOCKED_TITLE` = `"The rig is locked. Unlock it first: operators, and accounts with 1-hour access or Sub-operator, can."` · 963
- `LOCK_SETTLE_MS` = `3000` · 965
- `LOCK_WAIT_MAX_MS` = `90000` · 967
- `SITE_DEFAULT` = `{ name: "Pinamungahan Automated Farm", sub: "Smart Irrigation System" }` · 1507
- `SITE_TEXT_MAX` = `60` · 1508
- `WAITING_STATUSES` = `["pending", "rejected", "restricted"]` · 1810
- `ACTIVE_NOW_MS` = `3 * 60 * 1000` · 2043
- `ACCEPT_WORDS` = `{ approval: "Approve", unrestrict: "Unrestrict", zones: "Give zone editing", control: "Give control" }` · 2082
- `PRESENCE_USE_WRITE_MS` = `60000` · 2232
- `STATUS_DISPLAY_LABEL` = `{ disabled: "BLOCKED", restricted: "RESTRICTED" }` · 2294
- `OFFLINE_CONFIRM_TYPES` = `new Set(["ENABLE_ACTUATIONS", "RECOVER", "ESTOP_RECOVER", "REBOOT"])` · 2645
- `COMMAND_END_STATUSES` = `new Set(["completed", "failed", "rejected", "withdrawn"])` · 2653
- `SHOWN_IN_NEXT_REPORT` = `new Set(["EMERGENCY_STOP", "ESTOP_RECOVER", "ENABLE_ACTUATIONS", "DISABLE_ACTUATIONS", "SET_COLUMN", "SET_EXE…` · 2655
- `FORCED_RUN_LONGEST_MS` = `15 * 60 * 1000` · 2660
- `DEFAULT_WINDOWS` = `{ A: [360, 480], B: [480, 600], C: [360, 480] }` · 2886
- `MODE_TEXT` = `{ AUTO: "Water + nutrients when the soil needs them", IRRIGATION_ONLY: "Water only" }` · 2887
- `ZONE_CONFIRM_SETTLE_MS` = `3000` · 2897
- `ZONE_NAME_MAX` = `40` · 2905
- `MAX_RUNS_PER_DAY` = `4` · 2950
- `PLAN_DAYS` = `62` · 2969 · RUN_PLAN_DAYS in the firmware: today and the next 61 days
- `OPERATION_SHORT` = `{ AUTOMATIC: "Automatic", MANUAL: "Manual" }` · 2970
- `PLAN_WEEK_START` = `Date.UTC(2026, 10, 1)` · 3037 · 1 Nov 2026 was a Sunday
- `MODE_SHORT` = `{ AUTO: "Water + nutrients", IRRIGATION_ONLY: "Water only" }` · 3164
- `PLAN_CYCLE` = `{ "": "M", M: "A", A: "" }` · 3351
- `ORDINALS` = `["1st", "2nd", "3rd", "4th"]` · 3451
- `EXTRA_WINDOW_DEFAULTS` = `[[720, 780], [960, 1020], [1080, 1140]]` · 3453
- `GAUGE_CENTER` = `[60, 62]` · 4234
- `GAUGE_RADIUS` = `50` · 4235
- `STAGE_FIELD_WORD` = `{ n: "N", p: "P", k: "K", ph: "pH", ec: "EC", moisture: "Moisture", days: "Days" }` · 4287
- `RIG_RES_LOW_PCT` = `18` · 4677
- `SOIL_WET_DEFAULT` = `90` · 4696 · SOIL_WET_DEFAULT_PCT in ESP1's pure_math.h
- `THRESH_MIN_GAP` = `5` · 4697 · THRESH_MIN_GAP_PCT: Too wet sits at least this far above Soil start
- `NPK_MIN_MOIST` = `15` · 4698 · NPK_MIN_MOIST_PCT: at or under this the NPK probe's N/P/K can't be trusted
- `RES_PAUSE_MAX` = `50` · 4699 · RES_PAUSE_MAX_PCT: the highest reservoir pause
- `TANK_STATUS_WORDS` = `{ E: "no echo", S: "echo line stuck", R: "out of range", F: "too few good pings", X: "not pinging" }` · 4715
- `QUEUED_WARNING_MS` = `30000` · 5331
- `UNFINISHED_ACCEPTED_MS` = `60 * 60 * 1000` · 5333
- `NOT_WITHDRAWABLE` = `new Set(["EMERGENCY_STOP", "DISABLE_ACTUATIONS", "CANCEL_FORCE"])` · 5336
- `HELD_FAULT_CODE` = `/^(ESP2_ERROR|FLOW_FAIL|PWR_FAIL|SAFE_STOP|DOSE_TIMEOUT|LEVEL_BLIND|SERVO_FAIL|BATT_SWITCH_FAIL|INVERTER_FAIL…` · 5432
- `ARMED_SNAPSHOT_SETTLE_MS` = `8000` · 5820
- `EXERCISE_PUMPS` = `["Transfer pump", "Booster pump", "Tank mixer"]` · 5900 · the order ESP1 publishes them in (EX_NAME)
- `EXERCISE_IDS` = `["TRANSFER", "BOOSTER", "MIXER"]` · 5901 · ESP1's EX_NAME, as in actuator.pumpUnderTest
- `NBSP` = `String.fromCharCode(160)` · 5903
- `AC_VOLT_LIMIT_LOW` = `80, AC_VOLT_LIMIT_HIGH = 260, AC_VOLT_MIN_GAP = 5` · 6499
- `AC_VOLT_USUAL_LOW` = `200, AC_VOLT_USUAL_HIGH = 250` · 6501
- `AC_AMP_LIMIT_LOW10` = `1, AC_AMP_LIMIT_HIGH10 = 100, AC_AMP_MIN_GAP10 = 2` · 6529
- `MT_HIDE_GRACE_MS` = `15000` · 6667 · < the 20 s keep-alive, so a genuinely abandoned tab still gives up the hold promptly
- `MT_HOLD_MAX_MS` = `15000` · 6733
- `MT_HOLD_RESTART_GAP_MS` = `4000` · 6738
- `MT_HOLD_ANSWER_GRACE_MS` = `6000` · 6879
- `MT_DOSING` = `{ nutA: 1, nutB: 1, nutC: 1, nutD: 1, phUp: 1, phDn: 1 }` · 7026
- `SERVO_MOVE_SECONDS` = `15` · 7071
- `SERVO_MOVE_WAIT_MAX_MS` = `90000` · 7074
- `SERVO_PUMP_TEXT` = `{ TRANSFER: "Transfer pump", BOOSTER: "Booster pump" }` · 7075
- `REPORT_FRESH_ENOUGH_MS` = `20000` · 7344
- `LINK_PING_EVERY_MS` = `60000` · 7349 · the automatic check, for all open pages together
- `LINK_PING_WAIT_MS` = `20000` · 7350 · an unanswered ping is withdrawn after this: ESP1 isn't reading the queue
- `LINK_PING_KEEP_MS` = `120000` · 7351 · answered / withdrawn pings are deleted after this, by whichever page sees them
- `VIEWER_BEAT_MS` = `30000` · 7435
- `RECONNECT_NUDGE_MS` = `20000` · 7480
- `LOG_UPLOAD_GIVE_UP_MS` = `16 * 60000` · 7694
- `LOG_ASK_PICKUP_MS` = `45000` · 7724
- `UI_MODE_KEY` = `"uiMode"` · 7968
- `PLAN_HIDDEN_KEY` = `"planHidden"` · 8378
- `SIMPLE_DIAGRAM_NARROW_PX` = `700` · 8474
- `NUTRIENT_WORDS` = `{ A: "Calcium nitrate (A)", B: "Ammonium phosphate (B)", C: "Potassium nitrate (C)" }` · 8485
- `SURF_N` = `28` · 8547
- `SURF` = `{ k: 24, damp: 2.6, spread: 520, step: 1 / 120 }` · 8548

Spread over several lines (tables and lists; open the file): `CROP_LIMITS` (124), `DEFAULT_ZONES` (359), `STATE_BUSY_TEXT` (892), `ACCOUNT_STATUS_TEXT` (1738), `REQUEST_WORDS` (1812), `WAITING_TEXT` (1818), `USER_GROUPS` (2287), `USER_ACTION_LABEL` (2296), `USER_ACTION_INFO` (2304), `TARGET_FIELDS` (2889), `GSM_REGISTRATION_TEXT` (4954), `BOOT_REASON_TEXT` (4963), `FORCE_ABORT_REASONS` (5216), `COMMAND_DETAIL_FULL_TEXT` (5249), `HELD_CLEAR_TEXT` (5443), `FAULT_INFO` (5605), `TANK_CHECK_WHY` (5666), `PANEL_COMMAND_RESULTS` (6163), `FIREBASE_AUTH_ERROR_TEXT` (6318), `MT_FLOW_LABEL` (7158), `SIMPLE_STAGE_WORDS` (8071), `DIAGRAM_BOTTLES` (8478), `SIMPLE_LAYOUTS` (8486).

## Appendix C. Firebase paths the page reads or writes, and where

Every `db.ref("…")` in script.js; `{…}` is a part filled in at run time (a uid, a zone, a day, an id).

| Path | Functions |
|---|---|
| `.info/connected` | `attachDatabaseListeners`, `attachPresence` |
| `.info/serverTimeOffset` | `attachDatabaseListeners` |
| `accessRequests` | `attachRequestsWatch` |
| `accessRequests/{…}` | `attachMyRequestsListener`, `grantTempAccess` |
| `accessRequests/{…}/{…}` | `sendAccessRequest`, `withdrawAccessRequest` |
| `activity` | `attachActivityWatch` |
| `activity/{…}` | `logActivity` |
| `irrigation/commands` | `attachDatabaseListeners`, `queueCommand`, `sendLinkPing` |
| `irrigation/commands/{…}` | `syncLinkPings`, `withdrawCommand` |
| `irrigation/config/crops` | `attachDatabaseListeners`, `saveCropDraft` |
| `irrigation/config/crops/{…}` | `removeCrop`, `restoreCrop`, `saveCropDraft` |
| `irrigation/config/site` | `attachDatabaseListeners`, `resetSiteTitle`, `saveSiteTitle` |
| `irrigation/config/zones` | `attachDatabaseListeners` |
| `irrigation/config/zones/{…}` | `syncAutoStages`, `writeAutoStage`, `writeZoneProfile` |
| `irrigation/config/zones/{…}/savedSettings` | `saveColumnSettings` |
| `irrigation/live` | `attachDatabaseListeners` |
| `irrigation/logRequest` | `sendLogRequest` |
| `irrigation/manual` | `writeManualHold` |
| `irrigation/testHold` | `mtHoldStart`, `writeTestHold` |
| `irrigation/viewer` | `askForReport`, `beatViewer` |
| `logs/files/{…}` | `downloadLog` |
| `logs/index` | `syncLogsListener` |
| `presence` | `attachPresenceWatch` |
| `presence/{…}` | `attachPresence` |
| `users` | `attachUserManagementListener` |
| `users/{…}` | `attachUserStatusListener`, `deleteUserAccount`, `grantTempAccess`, `submitForceRun` |
| `users/{…}/tempAccessUntil` | `grantTempAccess` |

## Appendix D. The database rules, node by node

From `Website/firebase-rules.json` (the deployed security boundary), with the three fixed accounts named: OPERATOR, BACKUP_OPERATOR and ESP1_DEVICE stand for their UIDs. `.read` / `.write` cascade down (a grant above can't be taken back below); `.validate` checks the data written; `$name` matches any key. Long rules are shortened (…): the file is the full text.

**`/irrigation/live`**
- `.read`: `auth != null && (root.child('users').child(auth.uid).child('status').val() === 'approved' || auth.uid === 'OPERATOR' || auth.uid === 'BACKUP_OPERATOR')`
- `.write`: `auth != null && auth.uid === 'ESP1_DEVICE'`

**`/irrigation/viewer`**
- `.read`: `auth != null && (auth.uid === 'ESP1_DEVICE' || root.child('users').child(auth.uid).child('status').val() === 'approved' || auth.uid === 'OPERATOR' || auth.uid === 'BACKUP_OPERATOR')`
- `.write`: `auth != null && (root.child('users').child(auth.uid).child('status').val() === 'approved' || auth.uid === 'OPERATOR' || auth.uid === 'BACKUP_OPERATOR')`

**`/irrigation/viewer/at`**
- `.validate`: `newData.isNumber() && newData.val() <= now && newData.val() > now - 60000`

**`/irrigation/viewer/refreshAt`**
- `.validate`: `newData.isNumber() && newData.val() <= now && newData.val() > now - 60000 && (!data.exists() || data.val() === newData.val() || data.val() < now - 2000)`

**`/irrigation/viewer/$other`**
- `.validate`: `false`

**`/irrigation/logRequest`**
- `.read`: `auth != null && (auth.uid === 'ESP1_DEVICE' || (auth.uid === 'OPERATOR' || auth.uid === 'BACKUP_OPERATOR' || (root.child('users').child(auth.uid).child('status').val() === 'approved' && ((root.child('users').child(auth.uid).child('tempAccessUntil').exists() && root.child('users').child(auth.uid).child('tempAccessUntil').val() > now) || root.child('users').child(auth.uid).child('subOperator').val() === true))))`
- `.write`: `auth != null && (auth.uid === 'OPERATOR' || auth.uid === 'BACKUP_OPERATOR' || (root.child('users').child(auth.uid).child('status').val() === 'approved' && ((root.child('users').child(auth.uid).child('tempAccessUntil').exists() && root.child('users').child(auth.uid).child('tempAccessUntil').val() > now) || root.child('users').child(auth.uid).child('subOperator').val() === true)))`
- `.validate`: `newData.hasChildren(['day', 'at'])`

**`/irrigation/logRequest/day`**
- `.validate`: `newData.isNumber() && newData.val() >= 20200101 && newData.val() <= 20991231`

**`/irrigation/logRequest/at`**
- `.validate`: `newData.isNumber() && newData.val() <= now && newData.val() > now - 60000 && (!data.exists() || data.val() < now - 5000)`

**`/irrigation/logRequest/$other`**
- `.validate`: `false`

**`/irrigation/config`**
- `.read`: `auth != null && (root.child('users').child(auth.uid).child('status').val() === 'approved' || auth.uid === 'OPERATOR' || auth.uid === 'BACKUP_OPERATOR')`

**`/irrigation/config/zones`**
- `.write`: `auth != null && (auth.uid === 'OPERATOR' || auth.uid === 'BACKUP_OPERATOR' || (root.child('users').child(auth.uid).child('status').val() === 'approved' && ((root.child('users').child(auth.uid).child('tempAccessUntil').exists() && root.child('users').child(auth.uid).child('tempAccessUntil').val() > now) || root.child('users').child(auth.uid).child('subOperator').val() === true || root.child('users').child(auth.uid).child('zoneEditAccess').val() === true)))`

**`/irrigation/config/zones/$zone/name`**
- `.validate`: `newData.isString() && newData.val().length > 0 && newData.val().length <= 60`

**`/irrigation/config/zones/$zone/autoStage`**
- `.validate`: `newData.hasChildren(['crop', 'from', 'start'])`

**`/irrigation/config/zones/$zone/autoStage/crop`**
- `.validate`: `newData.isString() && newData.val().length > 0 && newData.val().length <= 60`

**`/irrigation/config/zones/$zone/autoStage/from`**
- `.validate`: `newData.isString() && newData.val().length > 0 && newData.val().length <= 60`

**`/irrigation/config/zones/$zone/autoStage/start`**
- `.validate`: `newData.isNumber() && newData.val() >= 20200101 && newData.val() <= 20991231`

**`/irrigation/config/zones/$zone/autoStage/pausedOn`**
- `.validate`: `newData.isNumber() && (newData.val() === 0 || (newData.val() >= 20200101 && newData.val() <= 20991231))`

**`/irrigation/config/zones/$zone/autoStage/pausedDays`**
- `.validate`: `newData.isNumber() && newData.val() >= 0 && newData.val() <= 3650`

**`/irrigation/config/zones/$zone/autoStage/by`**
- `.validate`: `newData.isString() && newData.val().length <= 60`

**`/irrigation/config/zones/$zone/autoStage/at`**
- `.validate`: `newData.isNumber()`

**`/irrigation/config/zones/$zone/autoStage/$other`**
- `.validate`: `false`

**`/irrigation/config/site`**
- `.write`: `auth != null && (auth.uid === 'OPERATOR' || auth.uid === 'BACKUP_OPERATOR')`
- `.validate`: `newData.hasChildren(['name'])`

**`/irrigation/config/site/name`**
- `.validate`: `newData.isString() && newData.val().length > 0 && newData.val().length <= 60`

**`/irrigation/config/site/sub`**
- `.validate`: `newData.isString() && newData.val().length <= 60`

**`/irrigation/config/site/updatedAt`**
- `.validate`: `newData.isNumber()`

**`/irrigation/config/site/updatedBy`**
- `.validate`: `newData.isString() && newData.val().length <= 60`

**`/irrigation/config/site/$other`**
- `.validate`: `false`

**`/irrigation/config/crops`**
- `.write`: `auth != null && (auth.uid === 'OPERATOR' || auth.uid === 'BACKUP_OPERATOR' || (root.child('users').child(auth.uid).child('status').val() === 'approved' && ((root.child('users').child(auth.uid).child('tempAccessUntil').exists() && root.child('users').child(auth.uid).child('tempAccessUntil').val() > now) || root.child('users').child(auth.uid).child('subOperator').val() === true)))`

**`/irrigation/config/crops/$crop`**
- `.validate`: `newData.child('removed').val() === true ? (!newData.child('stages').exists() && !newData.child('name').exists()) : newData.hasChildren(['name', 'stages'])`

**`/irrigation/config/crops/$crop/name`**
- `.validate`: `newData.isString() && newData.val().length > 0 && newData.val().length <= 40`

**`/irrigation/config/crops/$crop/variety`**
- `.validate`: `newData.isString() && newData.val().length <= 40`

**`/irrigation/config/crops/$crop/notes`**
- `.validate`: `newData.isString() && newData.val().length <= 300`

**`/irrigation/config/crops/$crop/removed`**
- `.validate`: `newData.isBoolean()`

**`/irrigation/config/crops/$crop/updatedAt`**
- `.validate`: `newData.isNumber()`

**`/irrigation/config/crops/$crop/updatedBy`**
- `.validate`: `newData.isString() && newData.val().length <= 80`

**`/irrigation/config/crops/$crop/stages/$stage`**
- `.validate`: `newData.hasChildren(['name', 'order', 'n', 'p', 'k', 'ph', 'ec', 'moisture'])`

**`/irrigation/config/crops/$crop/stages/$stage/name`**
- `.validate`: `newData.isString() && newData.val().length > 0 && newData.val().length <= 30`

**`/irrigation/config/crops/$crop/stages/$stage/order`**
- `.validate`: `newData.isNumber() && newData.val() >= 0 && newData.val() < 20`

**`/irrigation/config/crops/$crop/stages/$stage/n`**
- `.validate`: `newData.isNumber() && newData.val() >= 0 && newData.val() <= 2000`

**`/irrigation/config/crops/$crop/stages/$stage/p`**
- `.validate`: `newData.isNumber() && newData.val() >= 0 && newData.val() <= 2000`

**`/irrigation/config/crops/$crop/stages/$stage/k`**
- `.validate`: `newData.isNumber() && newData.val() >= 0 && newData.val() <= 2000`

**`/irrigation/config/crops/$crop/stages/$stage/ph`**
- `.validate`: `newData.isNumber() && newData.val() >= 3 && newData.val() <= 9`

**`/irrigation/config/crops/$crop/stages/$stage/ec`**
- `.validate`: `newData.isNumber() && newData.val() >= 0 && newData.val() <= 20`

**`/irrigation/config/crops/$crop/stages/$stage/moisture`**
- `.validate`: `newData.isNumber() && newData.val() >= 0 && newData.val() <= 100`

**`/irrigation/config/crops/$crop/stages/$stage/days`**
- `.validate`: `newData.isNumber() && newData.val() >= 0 && newData.val() <= 365`

**`/irrigation/config/crops/$crop/stages/$stage/notes`**
- `.validate`: `newData.isString() && newData.val().length <= 200`

**`/irrigation/config/crops/$crop/stages/$stage/$other`**
- `.validate`: `false`

**`/irrigation/config/crops/$crop/$other`**
- `.validate`: `false`

**`/irrigation/manual`**
- `.read`: `auth != null && (root.child('users').child(auth.uid).child('status').val() === 'approved' || auth.uid === 'OPERATOR' || auth.uid === 'BACKUP_OPERATOR' || auth.uid === 'ESP1_DEVICE')`
- `.write`: `auth != null && ((newData.child('want').val() === false && (auth.uid === 'OPERATOR' || auth.uid === 'BACKUP_OPERATOR' || (root.child('users').child(auth.uid).child('status').exists() && root.child('users').child(auth.uid).child('status').val() !== 'pending'))) || ((root.child('users').child(auth.uid).child('status').val() === 'approved' || auth.uid === 'OPERATOR' || auth.uid === 'BACKUP_OPERATOR') && (auth.uid === 'OPERATOR' || auth.uid === 'BACKUP_OPERATOR' || (root.child('users').child(auth.uid).child('tempAccessUntil').exists() && root.child('users').child(auth.uid).child('tempAccessUntil'…`

**`/irrigation/manual/seq`**
- `.validate`: `newData.isNumber()`

**`/irrigation/manual/want`**
- `.validate`: `newData.isBoolean()`

**`/irrigation/manual/$other`**
- `.validate`: `false`

**`/irrigation/testHold`**
- `.read`: `auth != null && (root.child('users').child(auth.uid).child('status').val() === 'approved' || auth.uid === 'OPERATOR' || auth.uid === 'BACKUP_OPERATOR' || auth.uid === 'ESP1_DEVICE')`
- `.write`: `auth != null && ((newData.child('want').val() === false && (auth.uid === 'OPERATOR' || auth.uid === 'BACKUP_OPERATOR' || (root.child('users').child(auth.uid).child('status').exists() && root.child('users').child(auth.uid).child('status').val() !== 'pending'))) || ((auth.uid === 'OPERATOR' || auth.uid === 'BACKUP_OPERATOR' || (root.child('users').child(auth.uid).child('status').val() === 'approved' && ((root.child('users').child(auth.uid).child('tempAccessUntil').exists() && root.child('users').child(auth.uid).child('tempAccessUntil').val() > now) || root.child('users').child(auth.uid).child('…`

**`/irrigation/testHold/seq`**
- `.validate`: `newData.isNumber()`

**`/irrigation/testHold/bit`**
- `.validate`: `newData.isString() && newData.val().length <= 8`

**`/irrigation/testHold/want`**
- `.validate`: `newData.isBoolean()`

**`/irrigation/testHold/$other`**
- `.validate`: `false`

**`/irrigation/commands`**
- `.read`: `auth != null && (root.child('users').child(auth.uid).child('status').val() === 'approved' || auth.uid === 'OPERATOR' || auth.uid === 'BACKUP_OPERATOR' || auth.uid === 'ESP1_DEVICE')`
- `.indexOn`: `status`

**`/irrigation/commands/$commandId`**
- `.write`: `(auth != null && (root.child('users').child(auth.uid).child('status').val() === 'approved' || auth.uid === 'OPERATOR' || auth.uid === 'BACKUP_OPERATOR') && !data.exists() && newData.child('type').val() === 'RECOVER' && newData.child('payload/action').val() === 'ping' && newData.child('status').val() === 'queued' && newData.child('source').val() === 'dashboard') || (auth != null && (root.child('users').child(auth.uid).child('status').val() === 'approved' || auth.uid === 'OPERATOR' || auth.uid === 'BACKUP_OPERATOR') && data.exists() && data.child('type').val() === 'RECOVER' && data.child('paylo…`

**`/irrigation/commands/$commandId/type`**
- `.validate`: `newData.isString() && (newData.val() === 'FORCE_RUN' || newData.val() === 'EMERGENCY_STOP' || newData.val() === 'RECOVER' || newData.val() === 'ESTOP_RECOVER' || newData.val() === 'ENABLE_ACTUATIONS' || newData.val() === 'DISABLE_ACTUATIONS' || newData.val() === 'CANCEL_FORCE' || newData.val() === 'ACK_FAULT' || newData.val() === 'SET_COLUMN' || newData.val() === 'SET_EXERCISE' || newData.val() === 'RUN_PUMP_TEST' || newData.val() === 'REBOOT' || newData.val() === 'TEST_PULSE' || newData.val() === 'DIAG_SWEEP' || newData.val() === 'SET_CLOCK' || newData.val() === 'SET_THRESH' || newData.val()…`

**`/irrigation/commands/$commandId/byName`**
- `.validate`: `newData.isString() && (newData.val() === root.child('users').child(auth.uid).child('name').val() || ((auth.uid === 'OPERATOR' || auth.uid === 'BACKUP_OPERATOR') && newData.val() === 'Operator'))`

**`/irrigation/commands/$commandId/payload/liters`**
- `.validate`: `!newData.exists() || (newData.isNumber() && newData.val() > 0 && newData.val() <= 20)`

**`/irrigation/commands/$commandId/payload/delaySeconds`**
- `.validate`: `!newData.exists() || (newData.isNumber() && newData.val() >= 0 && newData.val() <= 300)`

**`/irrigation/commands/$commandId/payload/targetN`**
- `.validate`: `!newData.exists() || (newData.isNumber() && newData.val() >= 0 && newData.val() <= 2000)`

**`/irrigation/commands/$commandId/payload/targetP`**
- `.validate`: `!newData.exists() || (newData.isNumber() && newData.val() >= 0 && newData.val() <= 2000)`

**`/irrigation/commands/$commandId/payload/targetK`**
- `.validate`: `!newData.exists() || (newData.isNumber() && newData.val() >= 0 && newData.val() <= 2000)`

**`/irrigation/commands/$commandId/payload/targetPH`**
- `.validate`: `!newData.exists() || (newData.isNumber() && newData.val() >= 3 && newData.val() <= 9)`

**`/irrigation/commands/$commandId/payload/vMin`**
- `.validate`: `!newData.exists() || (newData.isNumber() && newData.val() >= 80 && newData.val() <= 255)`

**`/irrigation/commands/$commandId/payload/vMax`**
- `.validate`: `!newData.exists() || (newData.isNumber() && newData.val() >= 85 && newData.val() <= 260)`

**`/irrigation/commands/$commandId/payload/aMin10`**
- `.validate`: `!newData.exists() || (newData.isNumber() && newData.val() >= 1 && newData.val() <= 98)`

**`/irrigation/commands/$commandId/payload/aMax10`**
- `.validate`: `!newData.exists() || (newData.isNumber() && newData.val() >= 3 && newData.val() <= 100)`

**`/irrigation/commands/$commandId/payload/windows`**
- `.validate`: `newData.hasChildren()`

**`/irrigation/commands/$commandId/payload/windows/$i`**
- `.validate`: `($i === '0' || $i === '1' || $i === '2' || $i === '3') && newData.hasChildren(['0', '1'])`

**`/irrigation/commands/$commandId/payload/windows/$i/$j`**
- `.validate`: `($j === '0' || $j === '1') && newData.isNumber() && newData.val() >= 0 && newData.val() <= 1439`

**`/irrigation/commands/$commandId/payload/operation`**
- `.validate`: `!newData.exists() || newData.val() === 'AUTOMATIC' || newData.val() === 'MANUAL'`

**`/irrigation/commands/$commandId/payload/plan`**
- `.validate`: `!newData.exists() || (newData.isString() && newData.val().length <= 62 && newData.val().matches(/^[-MA]*$/))`

**`/irrigation/commands/$commandId/payload/planFrom`**
- `.validate`: `!newData.exists() || (newData.isNumber() && newData.val() >= 20250101 && newData.val() <= 20991231)`

**`/irrigation/commands/$commandId/payload/soilStart`**
- `.validate`: `!newData.exists() || (newData.isNumber() && newData.val() >= -1 && newData.val() <= 100)`

**`/irrigation/commands/$commandId/payload/soilWet`**
- `.validate`: `!newData.exists() || (newData.isNumber() && newData.val() >= -1 && newData.val() <= 100)`

**`/irrigation/commands/$commandId/payload/thWet`**
- `.validate`: `!newData.exists() || (newData.isNumber() && newData.val() >= 5 && newData.val() <= 100)`

**`/irrigation/commands/$commandId/payload/thRes`**
- `.validate`: `!newData.exists() || (newData.isNumber() && newData.val() >= 18 && newData.val() <= 50)`

**`/irrigation/commands/$commandId/payload/doseMl/A`**
- `.validate`: `!newData.exists() || (newData.isNumber() && newData.val() >= 0 && newData.val() <= 500)`

**`/irrigation/commands/$commandId/payload/doseMl/B`**
- `.validate`: `!newData.exists() || (newData.isNumber() && newData.val() >= 0 && newData.val() <= 500)`

**`/irrigation/commands/$commandId/payload/doseMl/C`**
- `.validate`: `!newData.exists() || (newData.isNumber() && newData.val() >= 0 && newData.val() <= 500)`

**`/logs`**
- `.read`: `auth != null && (auth.uid === 'ESP1_DEVICE' || (auth.uid === 'OPERATOR' || auth.uid === 'BACKUP_OPERATOR' || (root.child('users').child(auth.uid).child('status').val() === 'approved' && ((root.child('users').child(auth.uid).child('tempAccessUntil').exists() && root.child('users').child(auth.uid).child('tempAccessUntil').val() > now) || root.child('users').child(auth.uid).child('subOperator').val() === true))))`

**`/logs/index/$day`**
- `.write`: `auth != null && auth.uid === 'ESP1_DEVICE'`
- `.validate`: `$day.matches(/^[0-9]{8}$/)`

**`/logs/files/$day`**
- `.write`: `auth != null && auth.uid === 'ESP1_DEVICE'`
- `.validate`: `$day.matches(/^[0-9]{8}$/)`

**`/logs/files/$day/$chunk`**
- `.validate`: `newData.isString() && newData.val().length <= 40000`

**`/presence`**
- `.read`: `auth != null && (auth.uid === 'OPERATOR' || auth.uid === 'BACKUP_OPERATOR')`

**`/presence/$uid`**
- `.read`: `auth != null && (auth.uid === $uid || auth.uid === 'OPERATOR' || auth.uid === 'BACKUP_OPERATOR')`
- `.write`: `auth != null && auth.uid === $uid`

**`/presence/$uid/sessions/$session`**
- `.validate`: `newData.hasChildren(['since', 'lastActive', 'visible'])`

**`/presence/$uid/sessions/$session/since`**
- `.validate`: `newData.isNumber()`

**`/presence/$uid/sessions/$session/lastActive`**
- `.validate`: `newData.isNumber()`

**`/presence/$uid/sessions/$session/visible`**
- `.validate`: `newData.isBoolean()`

**`/presence/$uid/sessions/$session/$other`**
- `.validate`: `false`

**`/presence/$uid/lastActive`**
- `.validate`: `newData.isNumber()`

**`/presence/$uid/lastSeen`**
- `.validate`: `newData.isNumber()`

**`/presence/$uid/online`**
- `.validate`: `newData.isBoolean()`

**`/presence/$uid/lastChanged`**
- `.validate`: `newData.isNumber()`

**`/presence/$uid/$other`**
- `.validate`: `false`

**`/activity`**
- `.read`: `auth != null && (auth.uid === 'OPERATOR' || auth.uid === 'BACKUP_OPERATOR')`

**`/activity/$uid/$activityId`**
- `.write`: `auth != null && auth.uid === $uid && !data.exists() && (auth.uid === 'OPERATOR' || auth.uid === 'BACKUP_OPERATOR' || (root.child('users').child(auth.uid).child('status').exists() && root.child('users').child(auth.uid).child('status').val() !== 'pending'))`
- `.validate`: `newData.hasChildren(['what', 'at']) && newData.child('what').isString() && newData.child('what').val().length > 0 && newData.child('what').val().length <= 80 && newData.child('at').isNumber() && newData.child('at').val() === now`

**`/activity/$uid/$activityId/what`**
- `.validate`: `true`

**`/activity/$uid/$activityId/at`**
- `.validate`: `true`

**`/activity/$uid/$activityId/$other`**
- `.validate`: `false`

**`/users`**
- `.read`: `auth != null && (auth.uid === 'OPERATOR' || auth.uid === 'BACKUP_OPERATOR')`

**`/users/$uid`**
- `.read`: `auth != null && (auth.uid === $uid || auth.uid === 'OPERATOR' || auth.uid === 'BACKUP_OPERATOR')`
- `.write`: `auth != null && ((auth.uid === $uid && !data.exists() && newData.child('status').val() === 'pending' && !newData.child('subOperator').exists() && !newData.child('tempAccessUntil').exists() && !newData.child('kickToken').exists() && !newData.child('controlAccess').exists() && !newData.child('zoneEditAccess').exists()) || ((auth.uid === 'OPERATOR' || auth.uid === 'BACKUP_OPERATOR') && $uid !== 'OPERATOR' && $uid !== 'BACKUP_OPERATOR'))`
- `.validate`: `newData.hasChildren(['name', 'email', 'status', 'createdAt'])`

**`/users/$uid/name`**
- `.validate`: `newData.isString() && newData.val().length > 0 && newData.val().length <= 80`

**`/users/$uid/email`**
- `.validate`: `newData.isString() && newData.val().length > 0 && (auth.uid !== $uid || (auth.token.email !== null && newData.val().toLowerCase() === auth.token.email.toLowerCase()))`

**`/users/$uid/status`**
- `.validate`: `newData.val() === 'pending' || newData.val() === 'approved' || newData.val() === 'rejected' || newData.val() === 'disabled' || newData.val() === 'restricted'`

**`/users/$uid/createdAt`**
- `.validate`: `newData.isNumber()`

**`/users/$uid/kickToken`**
- `.write`: `auth != null && ((auth.uid === $uid && !newData.exists()) || ((auth.uid === 'OPERATOR' || auth.uid === 'BACKUP_OPERATOR') && $uid !== 'OPERATOR' && $uid !== 'BACKUP_OPERATOR'))`
- `.validate`: `newData.isNumber()`

**`/users/$uid/tempAccessUntil`**
- `.write`: `auth != null && (((auth.uid === 'OPERATOR' || auth.uid === 'BACKUP_OPERATOR') && $uid !== 'OPERATOR' && $uid !== 'BACKUP_OPERATOR') || (auth.uid === $uid && !newData.exists()))`
- `.validate`: `!newData.exists() || (newData.isNumber() && newData.val() > now - 60000 && newData.val() <= now + 3900000)`

**`/users/$uid/subOperator`**
- `.write`: `auth != null && (auth.uid === 'OPERATOR' || auth.uid === 'BACKUP_OPERATOR') && $uid !== 'OPERATOR' && $uid !== 'BACKUP_OPERATOR'`
- `.validate`: `!newData.exists() || newData.isBoolean()`

**`/users/$uid/controlAccess`**
- `.write`: `auth != null && (auth.uid === 'OPERATOR' || auth.uid === 'BACKUP_OPERATOR') && $uid !== 'OPERATOR' && $uid !== 'BACKUP_OPERATOR'`
- `.validate`: `!newData.exists() || newData.isBoolean()`

**`/users/$uid/zoneEditAccess`**
- `.write`: `auth != null && (auth.uid === 'OPERATOR' || auth.uid === 'BACKUP_OPERATOR') && $uid !== 'OPERATOR' && $uid !== 'BACKUP_OPERATOR'`
- `.validate`: `!newData.exists() || newData.isBoolean()`

**`/accessRequests`**
- `.read`: `auth != null && (auth.uid === 'OPERATOR' || auth.uid === 'BACKUP_OPERATOR')`

**`/accessRequests/$uid`**
- `.read`: `auth != null && (auth.uid === $uid || auth.uid === 'OPERATOR' || auth.uid === 'BACKUP_OPERATOR')`

**`/accessRequests/$uid/$kind`**
- `.write`: `auth != null && (((auth.uid === 'OPERATOR' || auth.uid === 'BACKUP_OPERATOR') && $uid !== 'OPERATOR' && $uid !== 'BACKUP_OPERATOR') || (auth.uid === $uid && ((newData.exists() && newData.child('state').val() === 'waiting' && (!data.exists() || data.child('state').val() === 'declined') && (($kind === 'approval' && (root.child('users').child($uid).child('status').val() === 'pending' || root.child('users').child($uid).child('status').val() === 'rejected')) || ($kind === 'unrestrict' && root.child('users').child($uid).child('status').val() === 'restricted') || ($kind === 'zones' && root.child('us…`
- `.validate`: `($kind === 'approval' || $kind === 'unrestrict' || $kind === 'zones' || $kind === 'control') && newData.hasChildren(['state', 'at'])`

**`/accessRequests/$uid/$kind/state`**
- `.validate`: `newData.val() === 'waiting' || newData.val() === 'declined'`

**`/accessRequests/$uid/$kind/at`**
- `.validate`: `newData.isNumber() && (newData.val() === now || newData.val() === data.val())`

**`/accessRequests/$uid/$kind/decidedAt`**
- `.validate`: `newData.isNumber()`

**`/accessRequests/$uid/$kind/$other`**
- `.validate`: `false`

## Appendix E. Every element with an id in index.html, by tab and panel

In page order. For a control, its visible words (or its aria-label); `[S]` = Simple mode only, `[C]` = Complete mode only, `(hidden)` = starts hidden (shown by script.js when it applies). Search script.js for the id to find what fills it or what it does.

### Before the tabs (sign-in screens, sidebar, top bar, banners)

  - `#loginScreen` div
  - `#loginForm` form
  - `#loginEmail` input[email]
  - `#loginPassword` input[password]
  - `#showResetBtn` button: Forgot password?
  - `#loginError` p
  - `#showSignupBtn` button: Create account
  - `#signupForm` form (hidden)
  - `#signupName` input[text]
  - `#signupEmail` input[email]
  - `#signupPassword` input[password]
  - `#signupConfirm` input[password]
  - `#signupError` p
  - `#showLoginBtn` button: Back to Sign In
  - `#resetForm` form (hidden)
  - `#resetEmail` input[email]
  - `#resetError` p
  - `#resetSuccess` p (hidden): Reset email sent — check your inbox.
  - `#showLoginFromResetBtn` button: Back to Sign In
  - `#blockedScreen` div (hidden)
  - `#blockedSignOutBtn` button: Sign out
  - `#waitingScreen` div (hidden)
  - `#waitingTitle` h1: Waiting for approval
  - `#waitingDetail` p: --
  - `#waitingAccount` p
  - `#waitingRequestBtn` button: Ask for approval
  - `#waitingRequestState` p (hidden)
  - `#waitingRequestWithdraw` button (hidden): Take my request back
  - `#waitingSignOutBtn` button: Sign out
  - `#siteName` p: Pinamungahan Automated Farm
  - `#siteSub` p: Smart Irrigation System
  - `#manualtestTab` button [C] (hidden): Manual/Test
  - `#systemTab` button [C] (hidden): System
  - `#usersTab` button (hidden): User Management
  - `#diagnosticsTab` button [C] (hidden): Diagnostics
  - `#systemState` span: WAITING FOR DATA
  - `#sideConnection` span: NOT CONNECTED
  - `#sideRunState` span: NO ACTIVE RUN
  - `#sideLock` span: UNKNOWN
  - `#contributorsBtn` button: Contributors & project
  - `#estopBar` div (hidden)
  - `#lockSwitch` button
  - `#lockLabel` span: Rig lock
  - `#lockState` span: Unknown
  - `#estopBarNote` span (hidden)
  - `#emergencyStopTop` button: Emergency stop
  - `#lockBanner` section (hidden)
  - `#lockDetail` p: --
  - `#unlockBtn` button (hidden): Unlock the rig
  - `#tankCheckBanner` section (hidden)
  - `#tankCheckDetail` p: --
  - `#tankCheckResult` p
  - `#tankCheckBtn` button (hidden): I've checked the tank
  - `#faultBanner` section (hidden)
  - `#faultKind` p: System fault
  - `#faultTitle` h2: --
  - `#faultDetail` p: --
  - `#faultState` span: --
  - `#faultSteer` p (hidden)
  - `#faultRecovery` div (hidden)
  - `#estopRecoverBtn` button (hidden): Return to normal
  - `#enableActBtn` button (hidden): Switch pumps and valves back on
  - `#ackFaultBtn` button: Ask me again in 2 minutes
  - `#faultLockNote` p (hidden): The rig is locked, so these choices are off. Unlock it first (operators and accounts with…
  - `#faultViewerNote` p (hidden): Someone with control access has to choose how to continue. You can ask for control access…
  - `#faultAck` p (hidden)
  - `#accountStatusBanner` section (hidden)
  - `#accountStatusTitle` h2: --
  - `#accountStatusDetail` p: --
  - `#sSkyGrad` linearGradient
  - `#sArtFade` linearGradient
  - `#sArtMask` mask
  - `#connectionDot` i
  - `#connectionStatus` span: Firebase not configured
  - `#currentUserEmail` span (hidden)
  - `#refreshStatus` span
  - `#refreshBtn` button (hidden): Refresh
  - `#modeSwitch` div: Display mode
  - `#modeSimple` button: Simple
  - `#modeComplete` button: Complete
  - `#theme-toggle` button: Dark theme
  - `#accountChip` span (hidden)
  - `#accountBadge` span
  - `#accountName` strong
  - `#logoutBtn` button (hidden): Sign out

### Tab `#dashboard`: Connecting…

  - `#dashboard` section
  - `#simpleDashboard` div
- **Connecting…** (`#sStatus`)
  - `#sStatus` article
  - `#sStatusIconUse` use
  - `#sStatusTitle` h2: Connecting…
  - `#sStatusText` p: Waiting for the first report from the farm's controller.
  - `#sChipLink` div
  - `#sLinkIconUse` use
  - `#sLinkText` strong: Connecting…
  - `#sLinkAge` span
  - `#sChipSolar` div
  - `#sSolar` strong: No reading
  - `#sChipBattery` div
  - `#sBattery` strong: No reading
- **Reservoir (main water tank)** (`#sRes`)
  - `#sRes` article
  - `#sResPct` span: --
  - `#sResLitres` p: No reading yet
  - `#sResBar` div: Reservoir water level
  - `#sResMark` i
  - `#sResHint` p: Watering pauses below 18 %, so the pumps never run dry.
- **Mixing tank (water with nutrients)** (`#sMix`)
  - `#sMix` article
  - `#sMixPct` span: --
  - `#sMixLitres` p: No reading yet
  - `#sMixBar` div: Mixing tank water level
  - `#sMixHint` p: Water and nutrients are mixed here, then sent to a column.
- **Soil moisture (planting columns)** (`#sSoil`)
  - `#sSoil` article
  - `#sColA` div
  - `#sColNameA` span: Column A
  - `#sColCropA` span
  - `#sColPctA` span: --
  - `#sColStateA` span: No reading
  - `#sColStaleA` span (hidden): last known
  - `#sColB` div
  - `#sColNameB` span: Column B
  - `#sColCropB` span
  - `#sColPctB` span: --
  - `#sColStateB` span: No reading
  - `#sColStaleB` span (hidden): last known
  - `#sColC` div
  - `#sColNameC` span: Column C
  - `#sColCropC` span
  - `#sColPctC` span: --
  - `#sColStateC` span: No reading
  - `#sColStaleC` span (hidden): last known
  - `#sSoilHint` p: A column is watered when its soil is drier than its Soil start.
- **Irrigation system (how it works)**
  - `#sDiagramTitle` h3: Irrigation system (how it works)
  - `#sDiagramNote` p: Waiting for the controller's report.
  - `#sDiagram` div
- **Current activity** (`#sActivity`)
  - `#sActivity` article
  - `#runStateBadge` span: IDLE
  - `#sActTitle` p: Waiting for the system
  - `#sActText` p: The controller hasn't reported yet.
  - `#sActBar` div (hidden): Water delivered in this run
  - `#sActProgress` p (hidden)
  - `#runSummary` p: Nothing is running.
  - `#runStage` strong: Unavailable
  - `#runStageProgress` strong: Unavailable
  - `#runWaterProgress` strong: Unavailable
  - `#runDoseProgress` strong: Unavailable
  - `#transferPumpStatus` span: OFF
  - `#boosterPumpStatus` span: OFF
  - `#mixerPumpStatus` span: OFF
- **Next watering** (`#sNext`)
  - `#sNext` article
  - `#sPlanToggle` button: Hide plan
  - `#sPlanToggleText` span: Hide plan
  - `#sNextWhat` p: --
  - `#sNextWhen` p: Waiting for the controller's report.
  - `#sNextWhenText` span: Waiting for the controller's report.
  - `#sNextNote` p
  - `#upNextTitle` h4: Up next
  - `#upNextStatus` p (hidden)
  - `#upNextList` div
- **Watering plan (Automatic or Manual days)** (`#sPlanCard`)
  - `#sPlanCard` article
  - `#sPlanTitle` h3: Watering plan (Automatic or Manual days)
  - `#sPlanNote` p
  - `#sPlanCal` div
  - `#sMore` details [S]
  - `#sTemp` strong: --
  - `#sHum` strong: --
  - `#sLux` strong: --
  - `#sPh` strong: --
  - `#sEc` strong: --
  - `#sBattV` strong: --
  - `#sSolarToday` strong: --
  - `#sBatt2` strong: --
  - `#sMoreFoot` p: More detail is in Complete mode.
  - `#liveAge` div
- **Water**
  - `#reservoirLevel` dd: Unavailable
  - `#reservoirNote` dd: Runs wait below 18 %
  - `#mixingLevel` dd: Unavailable
  - `#flowRate` dd: Unavailable
  - `#waterPH` dd: Unavailable
  - `#waterEC` dd: Unavailable
- **Air and light**
  - `#temperature` dd: Unavailable
  - `#humidity` dd: Unavailable
  - `#lightLevel` dd: Unavailable
- **Main battery**
  - `#batteryVoltage` dd: Unavailable
  - `#batteryPercent` dd: Unavailable
  - `#batteryCurrent` dd: Unavailable
  - `#batteryPower` dd: Unavailable
  - `#powerSource` dd: Unavailable
- **Solar and second battery**
  - `#powerGridNote` p (hidden): Not reported by this firmware. These readings need the web v.3 firmware.
  - `#powerGrid` dl
  - `#solarVoltage` dd: Unavailable
  - `#solarCurrent` dd: Unavailable
  - `#solarPower` dd: Unavailable
  - `#solarEnergyToday` dd: Unavailable
  - `#boardSupply` dd: Unavailable
  - `#secondaryBatteryVoltage` dd: Unavailable
  - `#secondaryBatteryPercent` dd: Unavailable
  - `#secondaryBatteryCurrent` dd: Unavailable
  - `#secondaryBatteryPower` dd: Unavailable
  - `#secondaryBatteryStatus` dd: Unavailable
- **Recent commands**
  - `#commandStatus` p: No dashboard command has been sent in this session.
  - `#commandHistory` div

### Tab `#zones`: Zone profiles

  - `#zones` section
- **Want to change the columns?** (`#zoneRequestPanel`)
  - `#zoneRequestPanel` article (hidden)
  - `#zonesRequestState` p (hidden)
  - `#zonesRequestBtn` button: Request to edit zone profiles
  - `#zonesRequestWithdraw` button (hidden): Take my request back
  - `#dynamic-zones-container` div
  - `#cropLibrary` section
  - `#cropLibraryTitle` h2: Crop profiles
  - `#cropAddBtn` button (hidden): Add a crop
  - `#sCropToggle` button [S]: Show the crop profiles
  - `#cropLibraryNote` p (hidden): Only operators and Sub-operators can add, change or remove crops.
  - `#cropLibraryResult` p
  - `#cropEditorNew` div
  - `#cropList` div
  - `#cropRemoved` p (hidden)

### Tab `#manual`: Controls

  - `#manual` section
- **Controls need control access** (`#controlRequestPanel`)
  - `#controlRequestPanel` article (hidden)
  - `#controlRequestState` p (hidden)
  - `#controlRequestBtn` button: Request control
  - `#controlRequestWithdraw` button (hidden): Take my request back
  - `#controlsBody` div (hidden)
- **Emergency stop Stop everything now**
  - `#emergencyOfflineNote` p (hidden): ESP1 isn't connected, so a stop can't be sent from here. Use the physical cutoff, MODE +…
  - `#emergencyStop` button: Emergency stop now
- **Pumps and valves Allow pumps and valves to run**
  - `#actStateText` p: Waiting for ESP1's report.
  - `#actState` span: --
  - `#actSwitch` button: Pumps and valves allowed to run
  - `#sActCard` div [S]
  - `#sActBadge` span: Waiting
  - `#actResult` p
- **Water a column now**
  - `#forceRunForm` form
  - `#forceColumns` select
  - `#forceLiters` input[number]
  - `#forceDelay` input[number]
  - `#forceOffCols` div (hidden)
  - `#sDoseToggle` button [S]: Add nutrients (optional): now plain water
  - `#sDoseToggleText` span: Add nutrients (optional): now plain water
  - `#forceDoseFieldset` fieldset
  - `#forceDoseA` input[number]
  - `#forceDoseB` input[number]
  - `#forceDoseC` input[number]
  - `#forceRunBlocked` p (hidden)
  - `#forceRunResult` p
- **Forced run counting down** (`#forceArmedPanel`)
  - `#forceArmedPanel` article (hidden)
  - `#forceArmedDetail` p: --
  - `#forceArmedCountdown` span: --
  - `#cancelForceBtn` button: Cancel forced run
  - `#cancelForceOffline` p (hidden)
- **Restart a board** (`#restartPanel`)
  - `#restartPanel` article
  - `#rebootNanoBtn2` button: Restart the Nano
  - `#rebootEsp2Btn2` button: Restart ESP2
  - `#rebootEsp1Btn2` button: Restart ESP1
  - `#rebootResult` p

### Tab `#manualtest`: This tab runs the hardware directly

  - `#manualtest` section
  - `#mtGate` div
  - `#mtHoldNote` p
  - `#mtBack` button: Back to Dashboard
  - `#mtProceed` button: Proceed
  - `#mtControls` div (hidden)
  - `#mtControlsNote` p
- **Pump selector switch** (`#mtServoPanel`)
  - `#mtServoPanel` article
  - `#mtServoState` span: UNKNOWN
  - `#mtServoNow` dd: Unavailable
  - `#mtServoTransferBtn` button: Transfer
  - `#mtServoBoosterBtn` button: Booster
  - `#mtServoResult` p
- **Timed test**
  - `#pulseTarget` select
  - `#pulseSeconds` input[number]
  - `#pulseBtn` button: Run timed test
  - `#pulseVolumeNote` p
  - `#pulseResult` p: No timed test has been run in this session.
- **Hold-to-run test**
  - `#mtHoldGrid` div
  - `#mtHoldBlocked` p (hidden)
  - `#mtHoldResult` p: No hold-to-run test has been used in this session.
- **Pump exercise**
  - `#exState` span: --
  - `#exEnabled` select
  - `#exSeconds` input[number]
  - `#exSaveBtn` button: Save exercise setting
  - `#exResult` p
  - `#transferPumpBtn` button: Transfer pump
  - `#boosterPumpBtn` button: Booster pump
  - `#mixerBtn` button: Tank mixer
  - `#mtExerciseResult` p
- **Flow meter check**
  - `#mtSweepState` span: ESP2 IDLE
  - `#mtSweepSeconds` input[number]
  - `#mtSweepBtn` button: Read the flow meters
  - `#mtSweepResult` p
  - `#mtFlowGrid` div

### Tab `#diagnostics`: Diagnostics

  - `#diagnostics` section
- **ESP1 isn't connected** (`#esp1OfflineHelp`)
  - `#esp1OfflineHelp` article (hidden)
- **Summary**
  - `#healthSummary` ul
  - `#diagnosticsGrid` div
- **Sensor readings before conversion**
  - `#rawEsp2Sweep` span: ESP2 IDLE
  - `#rawNanoGrid` div
  - `#sweepSeconds` input[number]
  - `#sweepBtn` button: Read ESP2's sensors
  - `#sweepResult` p
  - `#rawEsp2Grid` div
- **SD card logs (CSV)** (`#logsPanel`)
  - `#logsPanel` article (hidden)
  - `#logTodayState` span: TODAY: NOT SENT
  - `#logTodayBtn` button: Download today's log
  - `#logTodayNote` p: Waiting for the list.
  - `#logDay` input[date]
  - `#logRequestBtn` button: Upload from the rig
  - `#logRequestBlocked` p (hidden)
  - `#logsNote` p
  - `#logsList` ul
- **Recent events on the rig**
  - `#diagnosticEvents` div

### Tab `#system`: System

  - `#system` section
- **Rig lock**
  - `#sysLockStatus` span: Unavailable
  - `#sysLockSwitch` button: Rig lock
  - `#sysLockResult` p
- **Clock**
  - `#sysClockCurrent` dd: Unavailable
  - `#sysClockRtcOk` dd: Unavailable
  - `#sysClockDate` input[date]
  - `#sysClockTime` input[time]
  - `#sysClockNowBtn` button: Fill in the time now
  - `#sysClockSendBtn` button: Set ESP1's clock
  - `#sysClockResult` p
- **Watering thresholds**
  - `#sysThreshNow` dd: Unavailable
  - `#sysThreshStart` input[number]
  - `#sysThreshWetLabel` label: Too wet % (warn when the soil is wetter than this)
  - `#sysThreshWet` input[number]
  - `#sysThreshStopLabel` label: Soil stop % (older firmware only; must be above start)
  - `#sysThreshStop` input[number]
  - `#sysThreshGap` input[number]
  - `#sysThreshResLabel` label: Reservoir pause % (no watering below this; 18 to 50)
  - `#sysThreshRes` input[number]
  - `#sysThreshSendBtn` button: Send to ESP1
  - `#sysThreshNewNote` p (hidden): Too wet and the reservoir pause need ESP1's firmware of 18 Nov 2026 (b). Until the rig ru…
  - `#sysThreshResult` p
- **AC voltage limits** (`#sysAcVoltPanel`)
  - `#sysAcVoltPanel` article (hidden)
  - `#sysAcVoltCurrent` dd: Unavailable
  - `#sysAcVoltLast` dd: Unavailable
  - `#sysAcVoltMin` input[number]
  - `#sysAcVoltMax` input[number]
  - `#sysAcVoltSendBtn` button: Send to ESP1
  - `#sysAcVoltResult` p
- **AC current limits** (`#sysAcAmpPanel`)
  - `#sysAcAmpPanel` article (hidden)
  - `#sysAcAmpCurrent` dd: Unavailable
  - `#sysAcAmpLast` dd: Unavailable
  - `#sysAcAmpMin` input[number]
  - `#sysAcAmpMax` input[number]
  - `#sysAcAmpSendBtn` button: Send to ESP1
  - `#sysAcAmpResult` p
- **Battery switch fault**
  - `#sysBattSwitching` dd: Unavailable
  - `#sysBattSwitchFault` dd: Unavailable
  - `#sysBattSwitchStrikes` dd: Unavailable
  - `#sysClearBattSwitchBtn` button: Clear battery switch fault
  - `#sysBattSwitchResult` p
- **Restore factory settings**
  - `#sysRestoreDefaultsBtn` button: Restore factory settings…
  - `#sysRestoreResult` p
- **Website title** (`#sysSitePanel`)
  - `#sysSitePanel` article (hidden)
  - `#sitePreviewName` p: Pinamungahan Automated Farm
  - `#sitePreviewSub` p: Smart Irrigation System
  - `#siteNameInput` input[text]
  - `#siteSubInput` input[text]
  - `#siteSaveBtn` button: Save title
  - `#siteResetBtn` button: Back to the original
  - `#siteResult` p

### Tab `#users`: User Management

  - `#users` section
  - `#usersContainer` div

### Tab `#help`: Help

  - `#help` section
  - `#helpSearch` input[search]
  - `#helpNoMatch` p (hidden): Nothing matches that. Try a shorter word.
  - `#help-when-water` details
  - `#help-when-nutrients` details
  - `#help-what-blocks` details
  - `#help-ph` details
  - `#help-forced-vs-schedule` details
  - `#help-valves` details
  - `#help-set-time` details
  - `#help-rename` details
  - `#help-modes` details
  - `#help-operation` details
  - `#help-column-onoff` details
  - `#help-targets` details
  - `#help-crop-library` details
  - `#help-saved-setups` details
  - `#help-water-now` details
  - `#help-stop` details
  - `#help-pause` details
  - `#help-lock` details
  - `#help-held-fault` details
  - `#help-tank-check` details
  - `#help-test-pump` details
  - `#help-approve` details
  - `#help-requests` details
  - `#help-ask-access` details
  - `#help-clock` details
  - `#help-find-problem` details
  - `#help-column` details
  - `#help-controllers` details
  - `#help-tanks` details
  - `#help-irrigation` details
  - `#help-nutrients` details
  - `#help-npk` details
  - `#help-moisture` details
  - `#help-soil-ec` details
  - `#help-tank-ph-ec` details
  - `#help-air` details
  - `#help-power` details
  - `#help-soil-start` details
  - `#help-fert-gap` details
  - `#help-ac-volt` details
  - `#help-ac-amp` details
  - `#help-window` details
  - `#help-what-it-does` details
  - `#help-crop-profile` details
  - `#help-auto-stage` details
  - `#help-forced-run` details
  - `#help-estop` details
  - `#help-lockout` details
  - `#help-held` details
  - `#help-manual-mode` details
  - `#help-pulse` details
  - `#help-servo-switch` details
  - `#help-exercise` details
  - `#help-sweep` details
  - `#help-raw` details
  - `#help-logs` details
  - `#help-events` details
  - `#help-snapshot` details
  - `#help-site-title` details
  - `#help-restore` details
  - `#help-access` details
  - `#help-grants` details
  - `#help-esp1-states` details
  - `#help-command-status` details
  - `#help-run-phases` details
  - `#contributorsDialog` dialog
  - `#infoPopover` div (hidden)
  - `#toastStack` div

## Appendix F. Timers and this browser's own storage

**Timers** (`setInterval` / `setTimeout` with a fixed period at the top level of a function or the file):

- line 6781: every 1.2 s · `mtHoldKeepAliveTimer = setInterval(() => writeTestHold(true, target), 1200);`
- line 6857: every 20 s · `mtHoldTimer = setInterval(() => writeManualHold(true), 20000);`
- line 7809: every 15 s · `}, 15000);`
- line 7828: every 1 s · `}, 1000);`

**localStorage keys** (per browser, never sent to Firebase):

- `theme` · lines 7293, 7307
- `(variable UI_MODE_KEY)` · lines 7970, 7979
- `(variable PLAN_HIDDEN_KEY)` · lines 8381, 8393
- read before the first paint by the inline script in index.html's <head>: `theme`, `uiMode`

## Appendix G. The Help tab's entries

Each is `<details class="help-item" id="…" data-for="…">` in index.html. `data-for` says who sees it (`helpEntryAllowed()`): all = everyone signed in, control = Control access, zones = zone editing, privileged = operators / Sub-operators / 1-hour access, operator = the operators, asker = an account that can ask for something. An info icon opens one with `data-help="<id>"`.

**How the rig decides**

- `#help-when-water` (all): When does a column get watered?
- `#help-when-nutrients` (all): When are nutrients added?
- `#help-what-blocks` (all): Why didn't a column water today?
- `#help-ph` (all): Does the rig correct pH?
- `#help-forced-vs-schedule` (control): What does a forced run skip?
- `#help-valves` (control): Why is there no button for a single valve?

**How to**

- `#help-set-time` (zones): Set a column's watering time
- `#help-rename` (zones): Rename a column
- `#help-modes` (all): Simple and Complete modes
- `#help-operation` (all): Run a column by hand (Manual), and plan Manual or Automatic days
- `#help-column-onoff` (zones): Turn a column on or off
- `#help-targets` (zones): Change a column's nutrient targets
- `#help-crop-library` (privileged): Add or change a crop profile
- `#help-saved-setups` (zones): Save a column setup to reuse later
- `#help-water-now` (control): Water a column now (forced run)
- `#help-stop` (control): Stop everything now
- `#help-pause` (control): Stop the rig running anything during maintenance
- `#help-lock` (privileged): Lock or unlock the rig
- `#help-held-fault` (control): Deal with a held fault
- `#help-tank-check` (all): Confirm a tank check (scheduled runs are waiting)
- `#help-test-pump` (privileged): Test a pump or valve
- `#help-approve` (operator): Approve a new account, and give it more
- `#help-requests` (operator): Answer access requests
- `#help-ask-access` (asker): Ask for more access
- `#help-clock` (privileged): Set the rig's clock
- `#help-find-problem` (control): Find out why something isn't working

**Words used on this site**

- `#help-column` (all): Column (zone)
- `#help-controllers` (all): ESP1, ESP2 and the Nano
- `#help-tanks` (all): Reservoir and mixing tank
- `#help-irrigation` (all): Irrigation and fertigation
- `#help-nutrients` (all): Nutrients A, B and C
- `#help-npk` (all): N, P, K, ppm and targets
- `#help-moisture` (all): Soil moisture and NPK probe moisture
- `#help-soil-ec` (all): Soil EC and soil pH
- `#help-tank-ph-ec` (all): Mix tank pH and EC
- `#help-air` (all): Air temperature, humidity and light
- `#help-power` (all): Main battery, solar and second battery
- `#help-soil-start` (all): Soil start % and Too wet %
- `#help-fert-gap` (all): Fertigation gap
- `#help-ac-volt` (privileged): AC voltage limits
- `#help-ac-amp` (privileged): AC current limits
- `#help-window` (all): Watering times (rig default or my own time)
- `#help-what-it-does` (all): What it does (water + nutrients, or water only)
- `#help-crop-profile` (all): Crop profile
- `#help-auto-stage` (all): Auto stage (Complete mode)
- `#help-forced-run` (control): Forced run and countdown
- `#help-estop` (control): Emergency stop
- `#help-lockout` (control): Actuations disabled (pumps and valves off)
- `#help-held` (all): Held fault
- `#help-manual-mode` (privileged): Manual mode
- `#help-pulse` (privileged): Timed test and hold-to-run test
- `#help-servo-switch` (privileged): Pump selector switch
- `#help-exercise` (privileged): Pump exercise
- `#help-sweep` (control): ESP2 sweep (reading ESP2's sensors)
- `#help-raw` (control): Readings before conversion
- `#help-logs` (privileged): SD card logs (CSV)
- `#help-events` (control): Recent events on the rig
- `#help-snapshot` (all): Snapshot (live data)
- `#help-site-title` (privileged): Website title
- `#help-restore` (privileged): Restore factory settings (Restore Defaults)
- `#help-access` (all): Accounts and what each can do
- `#help-grants` (privileged): 1-hour access and Sub-operator

**States and replies**

- `#help-esp1-states` (all): ESP1 states
- `#help-command-status` (all): Command replies
- `#help-run-phases` (all): Current run (its phases)
