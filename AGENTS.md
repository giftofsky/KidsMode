# AGENTS.md

Windows 11 kids launcher: a full-screen grid of parent-approved apps with a daily time budget.
When the time runs out it closes the running app and locks the screen until a parent types the
PIN. Then the parent can **add 15 minutes** or **quit Kids Mode**.

**Status:** v1.0.1 released on GitHub (`origin` = giftofsky/KidsMode). 1.0.1 is the installer fix:
installing over an existing folder works, and the setup names its version on three surfaces plus its
own file properties. v0.6.0 was the first OTA-capable release, OTA proven live 0.6.1 → 1.0.0; the
in-app **1.0.0 → 1.0.1** path is now unblocked (1.0.1's `RemoveTargetDir=false` is what lets the
downloaded setup install into the folder 1.0.0's helper purged) but was **not** exercised end to end —
this box was already on 1.0.1 by the time v1.0.1 was published. `KidsModeCore` (timer, policy, state,
pin), `SessionController` and the Widgets UI build; the QTest suites pass.

**Simple by design.** This is a family tool, not parental-control software. It is a UI boundary,
not a security boundary: Ctrl+Alt+Del, Task Manager, another account or a reboot can get around
it, and that is accepted. Do not add elevation, ACLs, services, registry policy, a keyboard hook
or shell replacement. Say the same sentence in the README and the settings dialog.

**Stack:** Qt 6 Widgets, C++20, CMake. No third-party libraries.

## What it does

- Full-screen launcher, one child app at a time, Win32 `.exe` only. No `.lnk`. A Store stub
  (`calc.exe`, Windows 11's `notepad.exe`) is followed to the window it opens, see Process handling.
- Counts seconds only while the launcher or the child app is on screen, against a daily budget.
  The count is saved, so a restart or reboot does not refill the day.
- After 30 minutes of that same continuous screen time it hides the app (hide, not kill), counts
  down a 5-minute break, then puts the same app back. The break costs none of the day's budget.
  Both numbers are policy; `breakEverySeconds == 0` means the parent switched breaks off.
- At zero: hide the child (it stays alive, so nothing is lost), save, then show the lock screen.
  **+15 minutes** shows the same session again; **Quit Kids Mode** kills it.
- While an app runs the launcher stays behind it as a blank cream backdrop, so the desktop is
  never visible around a small window.
- Lock screen: "Time's up!", a 4-dot PIN display and a 3x4 keypad. Correct PIN → three buttons:
  **Add 15 minutes** / **Settings…** / **Quit Kids Mode**. Settings closes back onto the lock
  screen, which re-locks while the day is still spent.
- The launcher has a small **Parent** button (and a 2 s press on the time bar). It opens the same
  keypad page (titled "Parent", with a **Cancel** key) — no native text box, so a touchscreen is
  enough. Correct PIN → the **same parent page** the lock screen uses, with **Add 15 minutes**
  hidden (time is left) and **Cancel** shown. Without the gate there is no way out. A wrong PIN
  stays on the keypad and says so inline.
- Warnings at 5 and 1 minute, amber. Never pure red.
- Quiet updates (see Updates): one anonymous GitHub Releases check a day; a newer version puts a
  soft-blue dot on the footer **Parent** button (a 20 s burst of ten slow 2 s breaths when the
  tiles appear, then every 5 min — never a hard blink) and an **Update to v0.N.0** button on the
  parent page. Download + sha256 check + a parent's press — nothing installs by itself.
- Everything the app does is logged to `kidsmode.log`. No telemetry.
- Single child account, primary screen only. One network use: the daily update check — anonymous,
  no token in the app, and the download starts only on a parent's press.

## Wiring

`main.cpp` builds the objects. `SessionController` owns the state machine, the timer and the
`QProcess`. Windows draw and emit signals; they never touch `QProcess`, files or `Policy`.

| Class | Owns |
|---|---|
| `main.cpp` | application name, logger, single-instance `QLockFile`, constructs the three objects |
| `SessionController` | states, `Policy`, `UsageState`, `SessionTimer`, `QProcess`, the child window handle and its 1 s guard, saves |
| `LauncherWindow` | tiles, time bar, lock keypad; emits `appRequested`, `parentRequested`, `pinSubmitted`, `addTimeRequested`, `quitRequested` |
| `HudWindow` | remaining time + Home; emits `homeRequested` |
| `SettingsDialog` | PIN, budget, app list; returns a `Policy` |
| `UpdateChecker` | the one GET a day, the setup download, the sha256 check |

## State machine

| State | Visible | Child | Timer |
|---|---|---|---|
| `Launcher` | full screen, topmost | none | running |
| `AppRunning` | cream backdrop (launcher, bottom of the z-order) + HUD strip | exactly 1 | running |
| `OnBreak` | full screen, topmost | exactly 1, hidden | budget paused, break counting |
| `Locked` | full screen, topmost | none | paused |
| `ParentGate` | full screen lock page (keypad, then the parent page; Cancel shown), topmost | none | paused |
| `Settings` | modal dialog over the cream backdrop | none | paused |

- start → `Settings` (setup) when `policy.json` is missing, has no PIN or has no apps;
  cancelled → quit.
- start → `Locked` when today's budget is spent, else `Launcher`.
- `Launcher` + tile → clear topmost, show the blank cream shield page, *then* start the process.
- child `finished()` → `Launcher` (which locks instead if the budget just ran out).
- HUD Home → confirm, stop the child → `Launcher`.
- exhausted → hide the child (`suspendChild()`), save → `Locked`.
- 30 min of continuous screen time (`secondsUntilBreak() == 0`) → hide the child, save →
  `OnBreak`. Break over → `resumeChild()` (same process) → `AppRunning`; if that app died, or none
  was running, → `Launcher`. `secondsSinceBreak` is cleared only when a break *ends*, so killing
  and restarting Kids Mode cannot dodge one — the first tick in `Launcher` asks for it again.
  **A parent Quit is the one exception**: the quit door zeroes the clock before saving, because a
  grown-up ending the session is not a child dodging a break. Restart after a Quit therefore
  starts on the tiles (or on `Locked`, if the day is spent — `enterLauncher()` checks exhaustion
  first, so the lock always wins over an owed break).
- `Locked` + correct PIN → parent choices → add 15 min, Settings… or quit. The top-up shows the
  suspended app again (`resumeChild()`, same process, same progress) and puts the timer back in
  `AppRunning`; if that app died while hidden it lands in `Launcher` instead. A top-up also clears
  `secondsSinceBreak` — the time behind the lock was a rest, so the 15 minutes start a new stretch.
  Quit kills it via `aboutToQuit`. Settings… runs `openSettingsDialog()`, then `enterLauncher()`,
  which re-locks while the day is still spent.
- `Launcher`: the **Parent** button, or a 2 s press on the time bar → `ParentGate` (the lock
  keypad, Cancel visible) → correct PIN → the lock screen's parent page with the top-up hidden and
  Cancel shown → Settings… / Quit / Cancel. The gate is not a dialog: the launcher stays topmost,
  so the 1 s guard treats it like `Launcher`/`Locked`. **One parent menu for both doors**
  (`showParentChoices()` reads `m_gateMode`): no `QMessageBox` menu — a native box is mouse-sized,
  dark and reads as an error. Native dialogs stay for yes/no (`confirm()`) and warnings.

Rules:

- **The launcher is never hidden.** While an app runs it shows a blank cream page and acts as the
  fake desktop: `shieldAsDesktop()` puts it at `HWND_TOP` of the non-topmost band, then every
  window of the child app is raised above it (bottom-most first, so the app's own dialogs keep
  their order). Nothing between the two is ever visible.
- **The taskbar is hidden for the whole session** (`setTaskbarVisible(false)` in `start()`,
  restored in `aboutToQuit`). `shortcut: a hard kill leaves it hidden; a reboot fixes it.`
- **The launcher ignores `closeEvent`** — Alt+F4 is not a way out.
- **A break is free and it is not arguable.** The budget timer is paused for the whole `OnBreak`
  (a break that costs playtime is a punishment), and the break page has no buttons: no keypad,
  Escape does nothing, `closeEvent` stays ignored, and the 1 s guard treats `OnBreak` like
  `Launcher`/`Locked`. Its only control is the same 🔒 Parent button as the footer, opening the
  existing gate; `m_gateReturn` is what sends Cancel and Settings… back to the break through
  `backToBreak()` instead of the launcher — that path must not restart the countdown, and going
  to `Launcher` would flash the tiles for a frame.
- **Topmost is a state, not a window property.** Only `Launcher`, `OnBreak`, `Locked` and the HUD
  are topmost. A topmost child window would hide its own file dialogs, so the app is *not* made
  topmost; it is raised with `HWND_TOP` and `SetForegroundWindow` instead.
- **The launcher flips topmost with Win32, not Qt** (`LauncherWindow::setTopmost` →
  `SetWindowPos(HWND_TOPMOST | HWND_NOTOPMOST)`). Qt's flags are set once in the constructor:
  `setWindowFlag()` on the visible launcher hides and re-creates the window, and the real desktop
  shows for a frame — that was the flicker in backlog 004. Because Qt no longer owns the style,
  `showEvent()` and the 1 s guard re-assert it.
- **Our dialogs are topmost** (`onTop()`), and `keepDialogOnTop()` re-raises one that outlived the
  app it was opened over — otherwise the launcher turning topmost again buries it and the child is
  stuck with no way home. The exception is `SettingsDialog`: topmost would push its native file
  picker behind it.
- The launcher does **not** re-assert focus while `QApplication::activeModalWidget()` is set, for
  the same reason.
- **`setWindowFlag()` hides a shown widget.** Always `showFullScreen()` after changing flags.
- **Quit is deferred**: `save()` then `QTimer::singleShot(0, qApp, [] { qApp->exit(0); })`. A direct
  `qApp->quit()` inside the click handler is swallowed on this machine (Qt 6.11) — the loop never
  returns and the taskbar stays hidden. Both quit paths (lock screen and Parent choice) do this.
- **The 1 s guard (`enforceZOrder`) runs for the whole session**, not just while an app runs: it
  re-raises the launcher in `Launcher`/`Locked` (Win+D, Alt+Tab, "Show desktop") and the backdrop +
  app in `AppRunning`. A window can be lifted without becoming foreground, so re-assert every tick.
  It stands down for a modal dialog **and for a visible tooltip** — both are popups the fullscreen
  raise would bury (a topmost `SetWindowPos` lands on top of the topmost tooltip band; the guard
  retries a second later, so a skipped tick costs nothing).
- **Store apps**: adopt the `ApplicationFrameWindow` frame (owned by ApplicationFrameHost), not the
  app's own content window — that frame is what the child sees, what stays on top and what
  `WM_CLOSE` closes.
- **Hide the child before showing the lock screen** — `ShowWindow(SW_HIDE)`, not a kill: an
  exclusive-fullscreen window can survive `SW_HIDE`, so `suspendChild()` falls back to the old
  kill when the window is still visible afterwards. While `Locked`, the 1 s guard re-hides the
  window if the app shows itself again.
- Re-assert focus only in `Launcher`/`Locked` on `WindowDeactivate`: `raise()` +
  `activateWindow()` after a 200 ms single-shot. Never while an app runs.
- A 1 s guard (`enforceZOrder` → `enforceChildOnTop` in `AppRunning`) puts the app back in front
  every tick, and restores it if it was minimized.

## Time budget

- Today's allowance is `budgetSeconds + bonusSeconds`; `bonusSeconds` holds the 15-minute
  top-ups and resets at midnight.
- The break clock is `secondsSinceBreak` (state.json): it counts the same seconds as the budget —
  choosing a tile is still sitting at a screen — and is cleared when a break ends, at midnight, and
  by either parent door: **Quit Kids Mode** (a session a grown-up closed owes no break) and **Add
  15 minutes** (the lock-out was a rest, so a top-up starts a fresh stretch — otherwise 15 minutes
  handed back can run into a break already owed inside them).
  `UsageState::secondsUntilBreak(every)` answers the rest (`-1` = breaks off, `0` = due); the HUD
  says "Break soon" for the last `kBreakHeadsUpSeconds` (2 min).
- `SessionTimer` takes an injected clock and a manual `tick()`. Tests never use wall time.
- Save on every state change, every 10 ticks, and on `aboutToQuit`.
  `shortcut: a hard power-off can lose the last few seconds; acceptable.`
- Warnings at 5 and 1 minute, re-armed when the parent adds time.
- `budgetSeconds == 0` is no time, not unlimited. The spin box floor is 5 minutes.

## Updates

- `UpdateInfo::parseReleaseJson` (pure, headless-tested) is the whole decision: GitHub's
  `/releases/latest` JSON in, offer-or-nothing out. No `v`, `QVersionNumber` compare (no
  downgrades, `0.6` == `0.6.0` never nags), the `KidsMode-Setup.exe` asset must be `https:`, and
  its `digest` (`sha256:<hex>`) is stored lowercased. A newer tag without the asset offers nothing.
- Timing: at start the cached `update.json` shows its dot immediately; a fresh check runs 5 s later
  only when the cache is older than 20 h, plus daily at 13:00 (`m_updateTimer`, re-armed after
  every fire). Failure is log-only and leaves `lastCheckEpoch` unstamped, so the next start
  retries. Offline is a normal day; the child sees nothing either way. The cache is trusted for
  *when we asked*, never for *whether it is an upgrade*: `UpdateInfo::load` drops an offer at or
  below the running version — a successful update clears its own dot immediately instead of up to
  20 h later, and an edited `update.json` can never offer a downgrade.
- The kid side is the dot on the existing Parent button (`setUpdateAvailable`) — one PIN gate
  invariant kept. `pulseUpdateDot()` is a 20 s burst of ten 2 s opacity breaths (a sequential
  group of dim+back with `setLoopCount(10)` on the **group** — looping only the dim run snaps
  back to full opacity, a siren not a breath; Qt 6 dropped key values), on tile entry and every
  5 min while an update is known (`m_updateBlink` — the entry pulse is the one that matters, the
  timer only covers a child sitting on the tiles; it no-ops on the other pages) — never a hard
  blink. The burst is deliberately long enough for a curious child to notice and fetch a grown-up:
  a lazy parent may never look at the launcher, the child is the messenger. Hovering the button
  shows a tooltip naming the version ("Kids Mode v0.N.0 is available…") — only while an update is
  known.
- The parent page (both doors) grows **Update to v0.N.0** → download with progress → sha256 vs the
  stored digest (mismatch deletes the file) → **Install and restart** / **Later** (Later cancels an
  in-flight download).
- `installAndRestart()` cannot replace a running exe, and IFW's `install` **refuses a root that
  already holds an installation** (`TargetDirectoryInUse`; the file it really looks for is
  `maintenancetool.exe`, and the symptom is an update that "succeeds" silently forever). `purge`
  does not remove that file — proven on a root installed by the released 1.0.0 setup, which is why
  **1.0.0's own helper could never finish an update**: it deleted only `InstallationLog.txt`. So the
  detached cmd helper:
  wait for this PID → `robocopy` the whole dir to temp **plus** copy the Startup-folder shortcut
  (purge removes it and a headless install defaults that box **off**) → `maintenancetool.exe purge
  --root` → `del <installdir>\InstallationLog.txt maintenancetool.exe maintenancetool.exe.new` plus
  `rd /s /q <installdir>\installerResources` (purge leaves all of these and any one of them trips
  the same refusal) → wait 3 s → `KidsMode-Setup.exe install com.kidsmode.app --root <installdir>
  --am --confirm-command` → wait 3 s — one press lost **freshly installed** files after a
  successful install (`Qt6Gui.dll` + exe gone, app died at the loader); cause never pinned down
  (purge is synchronous, Defender logged nothing) — → if `Qt6Gui.dll` is missing, restore the
  backup (`robocopy /mir`);
  if only the exe is missing, restore the exe → restore the shortcut → start the exe → delete the
  temp copies and itself. The installer's output and step markers go to
  `%TEMP%\kidsmode-update.log` — the app is gone while the helper runs, so that file is the
  only witness. Worst case by design: the OLD version starts, never a broken one. It reuses
  `quitSession()`, so a restart is also a parent-closed session (no break owed) and the taskbar
  is restored.
  `shortcut: the debugger kills this helper when the debuggee exits (tree kill) — never press
  Install-and-restart under debugger_start; launch with Start-Process to test the real path.`
  `shortcut: if power dies between exit and install, nothing relaunches Kids Mode; upgrade is a
  run-once Run key entry, only if a real family hits it.`
- No token ever ships in the app (anonymous 60 req/h/IP, one GET a day); GitHub 403s a request
  without a `User-Agent`.

## Files

Both in `QStandardPaths::AppDataLocation` (`%APPDATA%\KidsMode\`); the app writes them
unelevated:

| File | Holds |
|---|---|
| `policy.json` | PBKDF2 salt + hash + iterations, `budgetSeconds`, `breakEverySeconds` (0 = off), `breakSeconds`, apps (`exePath`, `args`, Windows `name`, optional `shownName`) |
| `state.json` | `date`, `secondsUsed`, `bonusSeconds`, `secondsSinceBreak`, `failedPins`, `failedPinUntilEpoch`, `childPid`, `childExe` |
| `update.json` | the last update check: `lastCheckEpoch`, `availableVersion`, `assetUrl`, `sha256` (a cache, not evidence) |
| `kidsmode.log` | every state change, launch and child event; rotates to `.1` at 1 MB |
| `browser-profile/` | the profile Chrome/Edge start with, so we own their process |

`shortcut: the kid can edit or delete these files to extend the day. Accepted — a kid who does
that has outgrown the product; the README says so.`

- Missing `state.json` means zero used. Date changed → zero used, zero bonus.
- PIN: PBKDF2-SHA256, 16-byte random salt, 100k iterations, exactly 4 digits.
  `QPasswordDigestor` lives in **QtNetwork**, not QtCore — link `Qt6::Network`.
- Brute force: after 5 failures block for 5 minutes, doubling to a 1-hour cap.
- Save with `QSaveFile` so a crash cannot leave a truncated file.

## Process handling

- `QProcess::start(exePath, args)`, never through a shell. Keep the process object; never kill
  by image name — that kills the parent's copy of the same app too.
- Chromium (`chrome.exe`, `msedge.exe`): a normal launch hands the URL to an already-running
  browser and exits, so Kids Mode sees the app close at once and the fullscreen launcher comes
  back over it. Give it `--user-data-dir=<AppData>/browser-profile` (plus `--no-first-run`,
  `--no-default-browser-check`) so the process we start is the browser we own. The child has no
  access to the parent's Chrome profile, bookmarks or saved passwords — intended.
- `terminate()` posts `WM_CLOSE`; after 5 s `kill()`. Games ignore the first.
- A Store app is a stub: `calc.exe` exits in ~500 ms and the window belongs to
  `ApplicationFrameHost`; Windows 11's `notepad.exe` exits in ~200 ms and the window belongs to
  another `Notepad.exe`. The process `finished()` in under 5 s without a window is therefore not
  the end: `pollChildWindow()` adopts the first window that was not on screen before the launch
  (`m_windowsBefore`), and closing time posts `WM_CLOSE` to that window instead.
  `shortcut: only a window that appears within 10 s is adopted; otherwise the launcher comes back.`
- Store apps added from the Start Menu are stored as `explorer.exe` + `shell:AppsFolder\<AUMID>`;
  explorer exits at once and the game's `ApplicationFrameWindow` is adopted like any Store stub.
  `installedApps()` (in `policy.*`) runs `Get-StartApps` once to build the picker list.
- Apps that spawn their own children can leave orphans. Accepted for v1; the fix is a job object
  with `KILL_ON_JOB_CLOSE`, do not half-implement it.
- Record the child PID in `state.json`; on start, kill it only if the PID is alive **and** its
  image path matches the recorded exe.
- Single instance: `QLockFile` in the temp dir, 30 s stale time.

## UI

**Kid screen:** warm cream background, big tiles (icon 112 px, button 212x204, all one cream card
colour `#fffaf0` — a per-name pastel tint was tried and read as random: two pinks in a row, then
two mints; the icons are the colour on this screen), the kid pages in
`'Segoe UI Rounded','Comic Sans MS','Segoe UI'`, a bear beside "What shall we play?", a rounded
time bar with "N min left" centred inside it (amber under 5 minutes), and a small
low-contrast "🔒 **Parent**" button beside it. Glyphs live in their own labels so they stay out of
the a11y names ("Kids Mode", "N minutes left", "Parent"). Tile labels are
`friendlyName()` or the parent's `shownName` (Settings → **Rename…**), wrapped onto two lines by
`wrapName()`; the tooltip keeps the real Windows name and path. A tile whose exe is gone is
disabled with a tooltip, never crashing the paint. Tab + Enter must work on the tiles; visible
focus ring on the tiles (not on the PIN keys, see below). No badges, streaks or red.

**Lock screen:** same warm palette, "Time's up!", "Ask a grown-up to unlock.", four PIN dots and
a 3x4 keypad — a touchscreen with no keyboard is enough. A wrong PIN clears the dots and says so;
a lockout says how many minutes. The correct PIN swaps to three big buttons: *Add 15 minutes*,
*Settings…* and *Quit Kids Mode*. Both pages of this stack double as the launcher's **Parent** gate
(`showParentGate()`): the keypad's title and subtitle swap to "Parent" / "Enter your PIN." and a
**Cancel** key appears, and the parent page hides *Add 15 minutes* and shows its own **Cancel** —
on the lock screen both are hidden, where cancelling could only return to being locked.
**The PIN keys take no focus and have no pressed state** (`keypadButton`): a key that lights up
says which digit was typed, which is the one thing a PIN screen must not do. A mouse still gets the
hover border. The page is also a keyboard field — `LauncherWindow::keyPressEvent` takes digits,
Backspace and Escape (Escape only cancels a gate), so the keys never need focus to be typed into.

**Break page:** "Time for a break!" with the bear, the footer's rounded bar grown to 520x36 with
"N min left" centred inside it (green, never red — a break is not a punishment, and the shape the
child already reads is the one that counts down), and three equal 160x96 picture cards: 👀 Look far
away · 🚶 Stretch · 💧 Water. A pre-reader needs no words on those. The bar is the countdown, so
there is nothing to press; the small 🔒 Parent button is the one exception, so a grown-up is never
locked out of Settings or Quit. The accessible name says "Break time. N minutes left." rather than
the raw second count the progress bar holds.

**HUD:** 300x44 strip, bottom-centre: remaining minutes, a bar running down, Home. Faded to 55%
opacity and woken to full by mouse-enter or a press; it fades again when the mouse leaves, and a
4 s timer covers a cursor that parks on it. Faded, never hidden — a touchscreen has no hover and
this is the only way home. One dim level for every state: pinning the amber "low" state to full
opacity left the strip solid for whole sessions on a 5-minute budget. Two things can run out on one
strip: when a break is 2 minutes away the label becomes "Break soon" and the bar goes amber — the
break takes the words because it is the thing to act on now, and the day's total stays the bar.
`Qt::Tool | FramelessWindowHint | WindowStaysOnTopHint | WindowDoesNotAcceptFocus` plus
`WA_ShowWithoutActivating`. It is the only way back from a running app, so it is not optional.

**Settings:** neutral, dense, plain form. Budget spin box (5..480 min), a checkable **Remind my
child to take a break** group (after 10..120 min, for 1..15 min, default 30/5, the wellbeing reason
in a tooltip — the checkbox on the group *is* the off switch, which stores `breakEverySeconds = 0`,
and greys the two spin boxes), app list with icons,
**Add from Start Menu…** (a searchable, checkable list of the Start Menu "All apps" — desktop
apps and Store games both; `installedApps()` in `policy.*`), Add (`*.exe`) / **Rename…** (sets
`shownName`, pre-filled with `friendlyName()`) / Remove (confirm),
PIN + confirm in setup; outside setup the PIN box stays hidden behind **Change PIN…**, because
getting in already took the PIN and the apps and budget need none — two empty password boxes in the
form read as "type the PIN to change an app". Blank PIN keeps the old one. The four app buttons each
carry a tooltip saying what they really do (two of them add, and *Rename…* is only the tile label);
the app rows carry none — the exe path is for debugging, not for the parent. A parent dialog is
always opened over the blank cream page (`showShield()` first), never over the keypad the parent
just typed into. The dialog keeps the plain system
font — it is for the parent, not the child.
One honest line: "Kids Mode is a boundary, not a lock: an administrator can always remove it."
Below it the version line ("Kids Mode 0.5.0") — the number a parent reads off when something is
wrong; same `project(VERSION)` as the exe properties and the update check.

## Layout

```
src/main.cpp              entry, application name, logger, single instance
src/sessioncontroller.*   states, timer, QProcess, save
src/launcherwindow.*      tiles, time bar, parent entry, lock keypad, break page
src/hudwindow.*           running-app strip
src/settingsdialog.*      PIN, budget, apps
src/logging.*             qCInfo/qCWarning → kidsmode.log
src/policy.*              policy.json + AppTile
src/appicon.*             tile icons: shell jumbo logo for Store apps, exe icon otherwise
src/state.*               state.json
src/sessiontimer.*        injected clock, tick accounting
src/pin.*                 PBKDF2, lockout schedule
src/updatechecker.*       the daily GitHub check, the download, the checksum (the only network use)
tests/                    QTest: timer, policy/state, pin, update parse/verify
```

## Build

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_PREFIX_PATH=E:/Qt/6.11.0/msvc2022_64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
E:\Qt\6.11.0\msvc2022_64\bin\windeployqt.exe build\Release\KidsMode.exe
```

- `find_package(Qt6 6.8 REQUIRED COMPONENTS Core Network Widgets Test)`.
- **One version: `project(KidsMode VERSION 0.5.0)` at the top of `CMakeLists.txt`.** It is the only
  version in the repo: `configure_file` turns `resources/version.rc.in` into `version.rc` (file
  properties → Properties ▸ Details) and `KIDSMODE_VERSION` into `QApplication::applicationVersion()`,
  which the startup log line prints — the number to ask a parent for. `build-installer.ps1` reads
  the number back out of the built exe. **Write all three components**: `VERSION 0.4` would leave
  `PROJECT_VERSION_PATCH` empty (`FILEVERSION 0,4,,0` will not compile); CMake's version grammar is
  not SemVer — it takes up to four integers, with no `-rc1` / `+build`. Bump the number, commit it,
  then release as `v<that number>`.
- `KidsModeCore` is a static lib (no Widgets) so the tests stay headless. The `KidsMode` target
  is `qt_add_executable(... WIN32 ...)` — without `WIN32` every launch flashes a console.
- `QPasswordDigestor` is in QtNetwork, so `KidsModeCore` links `Qt6::Network`. The only code that
  actually opens a socket is `UpdateChecker`.
- Windows headers: `WIN32_LEAN_AND_MEAN` + `NOMINMAX`, included **after** all Qt headers and only
  in `.cpp` files. `sessioncontroller.cpp` (orphan cleanup) and `appicon.cpp` (shell icon lookup,
  which is why `KidsMode` links `shell32` + `comctl32`) need them.
- Do not use Ninja from a plain shell on this machine — MSVC's environment is not loaded. The
  Visual Studio generator does not need `vcvars`.
- From a plain shell `cmake`/`ctest` are not on PATH — use `E:\Qt\Tools\CMake_64\bin\`, and put
  `E:\Qt\6.11.0\msvc2022_64\bin` in PATH when running ctest, or every test fails with
  `0xc0000135` (the Qt DLLs are not next to the test exes).
- Kill `KidsMode.exe` before building, or the link step dies with LNK1104 (running exe locked).
- `jom` can skip dependents of a changed header: `hudwindow.h` gained a `QTimer` member,
  `main.cpp` was not rebuilt, and the app then crashed with an access violation in `Qt6Core`
  during startup (old object size, new constructor). After a header change that grows a class,
  touch the `.cpp` files that use it — or clean-build — before believing any crash you see.
- Qt Creator has the project open with the **Desktop Qt 6.11.0 MSVC2022 64bit** kit and a
  Release config; builds land in `build/Desktop_Qt_6_11_0_MSVC2022_64bit_Release`. Prefer the
  MCP tools so the kit stays consistent.
- Installer: `powershell -File installer\build-installer.ps1` → `build\KidsMode-Setup.exe` —
  one offline exe (IFW = Qt Installer Framework, `E:\Qt\Tools\QtInstallerFramework\4.10`),
  per-user install to `AppData\Local\Programs`. The **version is read out of the built exe** (CMake
  stamped it from `project(VERSION)`) and written into `config.xml` + `package.xml` at pack time, so
  the installer can never advertise a version the binary does not carry — commit that metadata bump
  with the release. The script also **refuses a stale exe**: the newest of `src/*`, `CMakeLists.txt`
  and `resources/version.rc.in` has to predate it, which is how a stale binary ships silently.
  A **Shortcuts** wizard page (after *Installation
  Folder*) asks where to put the launchers: Start Menu always, Desktop ticked by default, Startup
  clear by default — that box carries the red "off means no autostart" note, because ticking it is
  what makes Kids Mode take over the child's sign-in. `@DesktopDir@` is used for the desktop entry,
  so a OneDrive-redirected desktop still works. The **Start Menu entry spells the path out**
  (`@HomeDir@\AppData\Roaming\Microsoft\Windows\Start Menu\Programs\Kids Mode\Kids Mode.lnk`) instead
  of using `@StartMenuDir@`: IFW only turns that variable into a real path in its own Start Menu
  page, which this installer hides, so in a GUI run it stays the bare folder name and the shortcut is
  written beside whatever folder the setup was started from — a headless `--root` install resolves it
  correctly, which is exactly how the test missed it. The **first page's text is rewritten in
  `installer/controlscript.js`** (IFW's own Introduction page: the bear comes from `<Logo>`, the copy
  from its `MessageLabel`) - a component script is too late for that page. The wizard is Welcome ->
  Installation Folder -> Shortcuts -> Summary: IFW's Start Menu folder page (the folder is
  `config.xml`'s `<StartMenuDir>`), its one-row component page and its page list are all hidden.
  The **Installation Folder page is ours** (`targetwidget.ui` + `addTargetPage`/`targetChanged` in
  `installscript.qs`), and IFW's own page must be hidden with
  `setDefaultPageVisible(QInstaller.TargetDirectory, false)` — without that the wizard shows **two**
  folder pages, in an order that is not stable between runs (that is how a build that looked fixed
  still had the built-in page in front of ours). Ours keeps Browse and the "type a folder or press
  Browse" refusal, and says in green that the version in that folder gets replaced while the PIN and
  app list are kept — a parent updating a pre-OTA install by hand has no other way up, and the
  built-in page blocked exactly that. **`<RemoveTargetDir>` must stay `false`** for this: IFW repeats
  the same refusal at install time, and only that value skips it. The version goes on **three**
  surfaces, because the setup file is always `KidsMode-Setup.exe` and carries no number: the title
  bar (`<Title>`, shown by IFW with its own hard-coded "Setup" appended — setting `gui.windowTitle`
  from a control script does not stick), the welcome page's subtitle, and the folder page's green
  line. All three read `installer.value("ProductVersion")`, which `build-installer.ps1` stamps from
  the built exe, so none can advertise a version the binary does not carry. `shortcut: the costs are
  that uninstall leaves the folder behind, purge leaves maintenancetool.exe + installerResources (the
  helper deletes them, see Updates), and installing over an existing root leaves the OLD uninstall
  key behind, so Windows Settings lists Kids Mode twice — nothing in the install references that
  GUID, so the stale key goes by hand.` The
  finish page offers **Start Kids Mode now**, ticked by default (`<RunProgram>`), because the first
  run is the setup dialog.
  The setup .exe gets its **own file properties** (what Properties ▸ Details shows) from **a stamped
  copy of `installerbase.exe`, passed to `binarycreator -t`**. That template ships a version resource
  whose strings are all empty, so the downloaded file carried no company, product or version at all —
  nothing for a parent to read over the phone, and signing services refuse artifacts whose metadata
  they cannot check. **Never stamp the packed setup**: `BeginUpdateResource` rewrites the PE and
  drops everything after the last section, which is where IFW keeps the payload (measured: 12 MB
  gone, an installer that cannot install). `build-installer.ps1` writes the resource as raw bytes
  (no Windows SDK needed), replaces it in every language the template already carries (1033 — adding
  a second one leaves the empty strings winning), and `VS_FIXEDFILEINFO` has to start with
  `BD 04 EF FE` (`0xFEEF04BD`): one byte out of order and Windows reports the resource as absent.
  Any signing step goes **after** this one, since editing resources invalidates a signature.
  The company name is **`JackyPowerStation`** in all three places (the app's `CompanyName`, the
  setup's, and `<Publisher>`), the same name ScreenFilter claims, so one signing identity covers both.
  `installer/make-assets.ps1` regenerates `app.ico` / `windowicon.png` / `logo.png` from
  `resources/app-icon.png`. Ships the Qt DLLs and the MSVC CRT so it works on any
  Windows 10/11 x64 PC without admin. `installer/` holds the IFW config; the payload in
  `packages/com.kidsmode.app/data/` is generated — do not edit or commit it.
  `shortcut: IFW 4.10 quirks — no <AdminRequiredFor*> in config.xml (per-user target dir makes it
  moot); the component script must declare function Component() {} before overriding
  createOperations; <WizardStyle>Modern</WizardStyle> is required — the default wizard style paints
  the title-bar band dark with black title text in Windows dark mode (Qt renders it, QSS cannot
  reach it), and for the same reason **no <Banner>** - Modern paints the page title *over* the banner
  in the theme's text colour, so a light banner is unreadable in dark mode; use <Logo>.
  <InstallerApplicationIcon> wants the icon name **without** an extension (`app`, not `app.ico`) and
  silently does nothing otherwise, while <InstallerWindowIcon> needs a PNG. addWizardPage inserts
  *before* the page it is named for. A custom page's .ui must also be listed under <UserInterfaces>
  in package.xml or addWizardPage silently adds nothing, and its widgets are only reachable as
  `gui.pageWidgetByObjectName("Dynamic" + <page name>)` - the bare name returns null, and
  `windowTitle` is the only property that titles a page. A **control script** (.js, QJSEngine) has no
  `QInstaller` object; touching it there throws, and the visible symptom is a wizard that opens with
  an *empty component list*. The page script loads late (at component selection), so a page you add
  is missing from the sidebar on earlier pages — that is normal. All of it is written up in
  `docs/qt-installer-release-checklist.md`.`
- Test the installer headless: `KidsMode-Setup.exe install com.kidsmode.app --root <dir> --am
  --confirm-command`, then `maintenancetool.exe purge --root <dir> --am --confirm-command`. That
  path never shows the wizard, so it takes the script defaults (desktop yes, startup no).
  `@StartMenuDir@` and `@DesktopDir@` ignore `--root` and touch the **real** user folders — the
  test creates and removes real shortcuts. Worse: the uninstall registry key and those shortcuts
  are keyed by **package**, not root — purging a scratch root wipes the real installs' key and
  shortcuts (restore per root: purge, delete what purge leaves, install). And purge removes what
  the install found in the root, not just the payload, and it picks *which* files through the shared
  package registry rather than the root it is pointed at — so **run purges one at a time and wait
  for each to exit** (PowerShell's `&` returns before maintenancetool.exe is done, and one late
  scratch purge deleted a real install folder during the 1.0.1 work). Never point `--root` at a
  directory you share with other files (a scratch purge ate a whole CMake build tree; the kit
  reconfigure rebuilt it). `--root` is refused in graphical mode, and the wizard freezes if its
  stderr is a pipe nobody drains (`cmd /c setup.exe --verbose > log.txt 2>&1`).

## Releasing

Bump `project(KidsMode VERSION 0.5.0)` in `CMakeLists.txt`, commit it, then
`powershell -File installer\release.ps1 [-NotesFile notes.md]` does the rest in the one order that
keeps the version, the binary, the tag and the release page honest: clean tree → build (`<Version>`
taken from the exe, stale exe refused) → commit the metadata bump → annotated tag `v0.5.0` at that
commit → push `main` + the tag → `gh release create v0.5.0 build\KidsMode-Setup.exe --verify-tag`.
The tag defaults to `v<project(VERSION)>`; `-Tag` that disagrees is refused, so a release cannot
claim a number the code does not carry, and a tag GitHub already has is refused before anything is
built. `-DryRun` runs every check and prints the plan. Never release from a dirty tree.

- `gh` is installed by scoop. It is **not** logged in interactively: `gh auth login` rejects the
  token Git Credential Manager holds (missing `read:org`), so `release.ps1` hands that token to
  `gh` through `GH_TOKEN` for its own process only — nothing new is stored on disk. If you would
  rather gh keep its own login, `gh auth login --web` does that.
- The asset is always named `KidsMode-Setup.exe`, because the README links *latest release* →
  that file. The script prints the local SHA-256; compare it with the asset's `digest` from
  `gh release view <tag> --json assets`.
- `--verify-tag` only proves the tag exists on GitHub, not that the exe came from it — the order
  above, the stale-exe check in `build-installer.ps1`, and `release.ps1` comparing the exe's file
  version with the tag before it pushes anything, are what keep the binary honest.
- `docs/qt-installer-release-checklist.md` is the portable version of this section — every IFW and
  PowerShell/GitHub trap hit here, written project-agnostic. Copy it plus the two scripts into a new
  Qt repo; keep it updated when a new trap shows up.

## Testing

- `SessionTimer`: counts only while running, exhaustion exactly at the boundary once, warnings at
  5/1 min, warnings re-arm and exhaustion can fire again after a top-up, day rollover zeroes.
- `policy`/`state`: JSON round-trip, missing file defaults, date rollover zeroes usage, bonus and
  the break clock, lockout window, `secondsUntilBreak` (off → -1, counting, overdue → 0), the break
  keys round-trip, missing break keys = 30/5, breaks-off stays off, a 0-second break repaired to 5.
- `pin`: verify/reject, corrupt input, lockout 5 → 5 min, doubling, 1 h cap.
- `policy`: `parseStartMenuApps` on a `Get-StartApps` sample — Store `!App` ids become
  `explorer.exe + shell:AppsFolder\…`, absolute `.exe` paths are kept, `Uninstall`/`ms-settings:`
  /shell-GUID junk is dropped, result sorted by name.
- No test needs a real child process, wall clock, admin rights or a PIN dialog.

## Running it

- Set up while logged in as the child: run `KidsMode.exe`, the parent sets the PIN, budget and
  apps. Put a shortcut in the child's Startup folder (`shell:startup`).
- Reset: delete `%APPDATA%\KidsMode\` and run again.
- Nothing is hidden: the budget and today's usage are in the two JSON files.
- A hard kill (`Stop-Process -Force`) skips `aboutToQuit`: the taskbar stays hidden — fix with
  `ShowWindow(FindWindow("Shell_TrayWnd"), 5)` — and `%TEMP%\KidsMode.lock` is left behind;
  delete it before the next start.
- The HUD is invisible to accessibility tools (`Qt::Tool`, no focus), so UI automation cannot
  click it; post `WM_LBUTTONDOWN/UP` to the `QWindowTool*` window instead (Home is at the right
  end of the 300 px strip, and a `WM_MOUSEMOVE` is what wakes it from 55% opacity).
- Screenshotting a running child app needs the **whole display**: a capture filtered by app (e.g.
  `agent-desktop screenshot --app KidsMode`) grabs only our own window, which in `AppRunning` is the
  blank cream backdrop. The lock pages, the Parent gate and the settings dialog are ordinary
  top-levels, so keypad keys, the PIN and **Settings…** are all drivable through accessibility.
- A hand-written `policy.json` is edited by the parent dialog: pressing **OK** rewrites the whole
  file, so a test value below a spin box's floor (e.g. `breakEverySeconds: 20`, floor 10 min) comes
  back as 600 and the break looks broken. Nothing is wrong — re-read the file after OK.

## Qt Creator MCP server

Qt Creator runs an MCP server at `http://127.0.0.1:52697/` (Preferences > AI > Qt Creator MCP
Server), registered in `opencode.json`. The port is **pinned** (not Automatic) and the auth token is
**disabled** — loopback only — so the URL is stable across Qt Creator restarts and no token needs
copying. If it ever 401s again, someone re-enabled "Require an authentication token" there.
Do not commit `opencode.json` to a public repository. When connected, use it for configure, build
and test — it uses the kit Qt Creator has selected, which is the one that will actually build.

- `run_project` ties the app's lifetime to the MCP call: the app dies when the call returns or is
  interrupted. To keep KidsMode running, use `debugger_start` / `debugger_stop` — they return
  immediately and the app outlives the call.
- The Run button runs the *active* run config, which may be a test. `run_configure` with the
  KidsMode id to switch, and run the tests via `test_run`/ctest instead.
