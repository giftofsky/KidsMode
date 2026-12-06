# Kids Mode

A calm, full-screen launcher for a Windows PC a child shares: they pick from only the apps a
parent approved, get a fixed amount of time each day, and when the time runs out the screen
gently locks until a grown-up types a PIN. In between, it builds in a screen break every
half hour, because that is what the wellbeing guidance for school-age children asks for. No
desktop, no icons, no way to wander off — and no account the child can get locked out of.

![What the child sees](docs/images/launcher.png)

**It is a boundary, not a lock.** It is a UI convenience, not parental control: Task Manager,
Ctrl+Alt+Del, another Windows account or a reboot can get around it. It covers **one screen — the
main display**; a second monitor keeps showing Windows as usual. Both limits are accepted: this is
a family tool for a shared PC, not surveillance or a walled garden.

## What it does

- **One screen the child trusts.** The launcher fills the whole main display — the only display it
  covers, so use one monitor or make the child's the main one. While an app runs, the
  launcher stays behind it as a plain cream backdrop, so the desktop and its icons never flash
  into view around a small window.
- **A daily time limit**, counted only while the launcher or the approved app is actually on
  screen. Warnings at 5 and 1 minute (amber, never alarming red). The count is saved, so a
  restart or reboot does not refill the day.
- **A break every 30 minutes.** After half an hour of play the game is hidden — not closed, so
  nothing is lost — and a calm page counts down 5 minutes to look out of the window, stretch and
  drink. Then the same game comes back on its own. The break costs none of the day's time, and a
  parent can change both numbers or switch breaks off.
- **A friendly lock** when time is up, with a big touch-friendly keypad — a parent types the PIN,
  then chooses **Add 15 minutes**, **Settings…** or **Quit Kids Mode**. The same keypad is what the
  **Parent** button opens, so a touchscreen is enough for the whole thing.
- **Approved apps only.** Add them by name from the Start Menu — the same names and icons
  Windows shows — or point at an `.exe`. Store games like Math Kids or Coloring Book work too.
- **A parent way out**, always: a small **Parent** button (or a two-second hold on the time bar).
- **Quiet updates.** Once a day Kids Mode asks GitHub whether a newer version exists. If it does,
  a small blue dot appears on the **Parent** button — that is all a child ever sees. Behind the
  PIN, a parent reads the version, downloads it, and the download is checked against the release's
  own SHA-256 before anything installs — and nothing installs without the parent's button press.
- **Everything logged, almost nothing phoned home.** `kidsmode.log` records every launch and state
  change. The one network use is that daily update check (anonymous, no token, no account); the
  download starts only when a parent presses the button. No telemetry, no account.

## Where the numbers come from

Kids Mode watches two things, because the guidance does: how much screen time in a day, and how
long in one unbroken stretch. Both defaults are published recommendations, not taste.

| | Kids Mode | The guidance behind it |
|---|---|---|
| **A break in the middle** | a break page after **30 min** of play | Break up screen time **at least once every 30 minutes for ages 5–11**, once an hour from 12 — Sedentary Behaviour Research Network school recommendations, echoed in the *Handbook of Children and Screens* (2025) for under-12s |
| **A break long enough to help** | **5 min** | The optometry 20-20-20 rule, and the newer 20-20-**2** version: under about 2 minutes does little for tired eyes, and the AAP suggests walking away from the screen for longer still |
| **A daily total** | **1 hour**, parent-set from 5 to 480 min | WHO and AAP: none under 2, at most 1 hour at 2–4, "limit it" at 5–17 — national guidelines read that as 2 hours or less |
| **No surprises** | the bar says **"Break soon"** two minutes ahead; the day's time warns at 5 and 1 minute | A transition a child did not see coming is the one that ends in tears |
| **Never a punishment** | cream and amber, never red; the app is hidden, not killed; **the break costs no playtime** | A break the child fights is a break the parent switches off |

A parent changes or switches off the break in **Settings → Remind my child to take a break**. It
is on by default, because 30 minutes of play with a 5 minute break *is* the recommendation for a
child of primary-school age.

What it deliberately does not do: no bedtime window, no per-child profiles, no per-app limits, no
streaks, badges or screen-time score. One launcher, one child's account, and the two numbers a
parent can read out loud.

## Screens

<table>
  <tr>
    <td width="50%">
      <img src="docs/images/game.png" alt="An approved app running fullscreen with the time and Home strip along the bottom"><br>
      <sub>An approved app, launched by a tile. The desktop is <i>behind</i> it, never around it,
      and the small strip at the bottom holds the time left and <b>Home</b>.</sub>
    </td>
    <td width="50%">
      <img src="docs/images/break.png" alt="The break page: Time for a break, a green bar running down, and three picture cards"><br>
      <sub>Half an hour in, the game is hidden — not closed — and this page counts the break down.
      Nothing to press, nothing to negotiate, and it costs none of the day's time.</sub>
    </td>
  </tr>
  <tr>
    <td width="50%">
      <img src="docs/images/lock.png" alt="Time's up lock screen with a keypad"><br>
      <sub>Time's up. A keypad big enough for a finger, then <b>Add 15 minutes</b>,
      <b>Settings…</b> or <b>Quit</b>.</sub>
    </td>
    <td width="50%">
      <img src="docs/images/startmenu.png" alt="Add apps by name from the Start Menu, with icons"><br>
      <sub>Parents add apps by name — the same names and icons Windows shows, no file paths,
      no hunting through folders.</sub>
    </td>
  </tr>
  <tr>
    <td colspan="2" align="center">
      <img src="docs/images/parent-control.png" alt="The parent settings dialog: time per day, the break reminder, approved apps and PIN" width="620"><br>
      <sub>Everything a parent sets, in one plain dialog: the daily limit, the break reminder with
      the guidance behind it written out, the approved apps, the PIN. Applied when you press OK.</sub>
    </td>
  </tr>
</table>

## Get it

Download **`KidsMode-Setup.exe`** from the [latest release](https://github.com/giftofsky/KidsMode/releases/latest)
— one offline file, about 45 MB, that includes everything it needs (no Qt or developer tools
required). It installs for the current user only and asks for no administrator rights. The wizard's
title bar and first page name the version they are carrying, so you can check it against the version
you already have (installed: press **Parent**, enter the PIN, **Settings…** — the number is the last
line of the dialog).

### If Windows says "unknown publisher"

The setup file is **not code-signed**, so a file you just downloaded opens with a blue
**"Windows protected your PC"** and **"Publisher: Unknown publisher"**. That is Microsoft Defender
SmartScreen reacting to a program it cannot match to a known publisher — it has not found anything
wrong with the file. Press **Run anyway** and the install carries on normally. Installing over an
older version is fine: pick the same folder and setup replaces it, while your PIN, the daily limit
and the app list live in your user profile and are kept.

If you would rather check the file first, GitHub publishes a SHA-256 for every release file (open the
**•••** menu beside it on the release page) and you can get your copy's value with:

```powershell
(Get-FileHash "$env:USERPROFILE\Downloads\KidsMode-Setup.exe").Hash
```

Two honest notes:

- **One Windows setting has no "Run anyway".** Windows 11's *Smart App Control* refuses unsigned
  programs outright. It is off by default on most home PCs and on upgraded machines; if yours has it
  on, the options are to turn it off (Settings ▸ Privacy & security ▸ Windows Security ▸ App & browser
  control — and it cannot be switched back on without reinstalling Windows, so decide deliberately)
  or wait for a signed release.
- **Why it is still unsigned.** A publisher name costs money or a public build pipeline: certificate
  authorities charge roughly $100–1,000 a year, Microsoft's own signing service $9.99 a month, and
  the free route for open-source projects (SignPath Foundation) requires every release to be built by
  CI from this repository rather than on a developer's machine. The app itself is unsigned too; that
  one never warns, it only shows in the file's properties.

## Set it up (about two minutes)

Do all of this **while logged in as the child's Windows account**. The installer writes to that
account only (`AppData\Local\Programs`, no administrator rights), and it is that account's sign-in
Kids Mode takes over — install it under your own name and it will lock *your* desktop, not theirs.

1. Run **`KidsMode-Setup.exe`**. On the **Shortcuts** page it asks where the launchers go: a Start
   Menu entry (always), a **desktop** icon (ticked for you), and **Open Kids Mode by itself when
   this user signs in** (left clear). **Tick that last one on the child's own PC** — it is what
   makes signing in drop straight into Kids Mode instead of the normal Windows desktop, and it is
   the one thing a reboot cannot undo on its own. Left off, someone has to open Kids Mode by hand
   after every restart, and until then the child sees the plain desktop. (Already installed? The
   same switch is Task Manager → Startup apps → Kids Mode.)
2. Start Kids Mode. The first launch asks for a 4-digit PIN, a daily limit, and at least one app.
   The break reminder comes ticked, at 30 minutes of play and 5 minutes of break; untick the box
   in **Settings** if you do not want it.
3. Press **Add from Start Menu…** and tick the apps and games your child may open — type
   "game" to see just the games. Store games included.
4. To change the limit or the apps later: press **Parent**, enter the PIN, choose **Settings…**.
   You never need the PIN to edit an app or the time limit — the PIN is only the way in.

Kids Mode starts when *this* account signs in — not when the machine boots, and not for any other
account on it. And it covers the **main display** only: on a two-monitor PC, make the child's
monitor the main one, or the second screen keeps showing Windows.

To reset everything, delete `%APPDATA%\KidsMode\` and run it again. The settings and today's
usage are two readable JSON files in that folder — nothing is hidden, and a child who edits them
has outgrown the tool.

## How it works

Kids Mode is a normal Windows program: a full-screen window that stays on top, launches one
approved app at a time, and watches the clock. Some Store apps (`calc`, Windows 11 `notepad`)
are tiny stubs whose window belongs to another process; Kids Mode follows the window they open
and closes that window when time is up. Chrome and Edge are given their own profile so a launch
can't hand off to an already-open window and vanish. When the child minimizes or an app steals
focus, a one-second guard puts the screen back. None of it needs elevated rights, and none of it
is a security boundary — see the honest note up top.

## Build from source

Qt 6 Widgets, C++20, CMake. No third-party libraries.

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_PREFIX_PATH=E:/Qt/6.11.0/msvc2022_64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

To produce the installer, build the Release target and run
`powershell -File installer\build-installer.ps1`; it stages the app with `windeployqt` and packs
a single offline `KidsMode-Setup.exe` with the Qt Installer Framework.

## License

LGPLv3. Qt is linked dynamically and its DLLs are shipped with the app via `windeployqt`; the
app does not build Qt statically and does not modify it. The app icon uses the Teddy bear emoji
from [Microsoft Fluent Emoji](https://github.com/microsoft/fluentui-emoji) (MIT) — see
[CREDITS.md](CREDITS.md).
