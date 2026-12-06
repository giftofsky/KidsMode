# Qt offline installer + release checklist

Portable notes for shipping a Windows Qt app as one offline `.exe` with the **Qt Installer
Framework (IFW)**, then publishing it as a GitHub release. Written for IFW 4.10 / Qt 6 / MSVC on
Windows, from a project where every one of these was hit for real. Copy this file (and the two
scripts it mentions) into a new Qt repo and change the knobs in §2.

## 1. Tooling

| Need | Where |
|---|---|
| Qt kit (the one you build with) | `E:\Qt\<ver>\msvc2022_64` — `windeployqt.exe` lives in its `bin` |
| IFW | `E:\Qt\Tools\QtInstallerFramework\<ver>\bin` — `binarycreator.exe`, `installerbase.exe` |
| MSVC CRT | `C:\Program Files*\Microsoft Visual Studio\2022\*\VC\Redist\MSVC\*\x64\Microsoft.VC143.CRT\*.dll` — not on every target PC, so ship it |
| `git` | anywhere on PATH |
| `gh` | optional but strongly preferred for releases (`scoop install gh`) |

## 2. Repo layout and the knobs to change

```
installer/
  config.xml                       global installer config
  build-installer.ps1              stage + pack  -> build\<App>-Setup.exe
  release.ps1                      version guard -> build -> tag -> push -> gh release
  packages/<com.vendor.app>/
    meta/package.xml               component metadata + script hooks
    meta/installscript.qs          operations (shortcuts etc.) and custom pages
    meta/<Page>.ui                 optional custom wizard page
    data/                          GENERATED payload - never edit, never commit
```

Per project you only change: `<Name>/<Title>/<Publisher>/<TargetDir>/<StartMenuDir>` in
`config.xml`, `<DisplayName>/<Description>/<Name>` in `package.xml`, the exe name in both scripts,
the Qt + IFW paths, the `robocopy` payload target, and the repo slug in `release.ps1`.
**Never write a version by hand:** `project(App VERSION 0.5.0)` in `CMakeLists.txt` is the only place
the number exists. `resources/version.rc.in` is a `configure_file` template for the exe's file
properties, and `<Version>` in both metadata files is rewritten at pack time from the built exe.
`data/` and `build/` go in `.gitignore`.

## 3. IFW gotchas (each cost real time)

1. **A custom page's `.ui` must be listed under `<UserInterfaces>` in `package.xml`.** If it is
   not, `installer.addWizardPage()` returns **true** and nothing appears. No warning, ever.
2. **The page widget is named `"Dynamic" + <the name you passed>`.** Look it up as
   `gui.pageWidgetByObjectName("DynamicMyWidget")`. The bare `"MyWidget"` returns `null` and, if
   you null-check silently, the page renders but ignores every input.
3. **Add pages from `component.loaded`**, not from the `Component()` constructor:
   `component.loaded.connect(this, Component.prototype.addMyPage)`. Only the installer has a
   wizard — guard with `if (!installer.isInstaller()) return;` so the maintenance tool stays sane.
4. **The component script loads late** (when the wizard reaches component selection), so a page
   you add is missing from the sidebar on earlier pages. Normal, not a bug.
5. **`createOperations()` must call `component.createOperations()` first**, and the file must
   declare `function Component() {}` before you override anything.
6. **Read the user's choices in `createOperations()`**, via `installer.value(...)` — that runs
   after the wizard finishes. Set the non-interactive defaults in `Component()` with
   `installer.setValue(...)`, because a headless install never shows a page at all.
7. **`<WizardStyle>Modern</WizardStyle>`.** Without it the default wizard style paints the
   title-bar band dark with black title text in Windows dark mode. Qt draws it; QSS cannot reach
   it. The page body follows the Windows theme, so pick note colours that read on light *and*
   dark (mid-tones, roughly 4:1 on both).
8. **No `<AdminRequiredFor*>` in `config.xml`** if you install per-user (`@HomeDir@/AppData/…`).
   It contradicts the per-user target and the wizard complains for no reason.
9. **Use the predefined variables, not hand-built paths**: `@HomeDir@`, `@TargetDir@`,
   `@StartMenuDir@` (the Start Menu group from `config.xml`, Windows only), `@DesktopDir@` ("the
   directory that contains the user's desktop" — so it follows a OneDrive-redirected desktop),
   `@ApplicationsDir@` / `@ApplicationsDirUser@`, `@RootDir@`, plus `@ProductName@` and
   `@ProductVersion@` from `config.xml`. There is no `@AppDir@`. Hardcoding `%USERPROFILE%\Desktop`
   breaks on redirected folders.
10. **`CreateShortcut` operations are undone automatically** by uninstall/purge — you do not write
    removal code. Verify by purging and checking the files are gone.
11. **`binarycreator` fails with no useful message if the output `.exe` is running** (or was
    launched moments ago). Kill any running copy of the setup exe before packing.
12. **`windeployqt` flags**: `--release --no-translations --no-system-d3d-compiler
    --no-opengl-sw`. The dxcompiler/dxil and "Cannot find Visual Studio installation" warnings it
    prints are harmless.
13. **`QFont::setPixelSize: Pixel size <= 0` in the installer log** comes from the Qt platform
    plugin, not from your scripts. Ignore it.
14. **One version, written once in `CMakeLists.txt`.** `project(App VERSION 0.5.0)` is the only
    number anyone types: `configure_file` stamps it into a `VERSIONINFO` `.rc` (file properties)
    and into a compile definition for `QApplication::applicationVersion()` (log line), and the pack
    script reads it back out of the built exe for `<Version>`. Everything else is derived, so
    nothing can drift. `<Version>` must be dotted numeric (`0.5.0`), and IFW *compares* versions:
    shipping `0.5.0` after `1.0.0` reads as a downgrade the moment you add an update repository
    (`repogen`), so keep the scheme monotonic.
15. **CMake's `project(VERSION …)` is not SemVer.** It accepts up to four dot-separated integers;
    a two-component `0.5` leaves `PROJECT_VERSION_PATCH` empty, so a `.rc` template yields
    `FILEVERSION 0,5,,0` and rc.exe refuses it. Pre-release/build suffixes (`0.5.0-rc1`,
    `0.5.0+build`) are rejected outright. Write all three components and carry the full number
    into the tag (`v0.5.0`); if you need SemVer prereleases, keep the canonical string in a
    separate variable and feed only the numeric part to `project()`.
16. **A `.rc` that only contains `ICON` gives the exe no version resource at all**: `FileVersion`
    and `ProductVersion` come back as empty strings, Properties ▸ Details is blank, and there is no
    build number to ask a reporter for. Check it on every release:
    `(Get-Item build\App.exe).VersionInfo.FileVersion`.
17. **The setup `.exe`'s own icon is `<InstallerApplicationIcon>`, and its value has no extension.**
    `app.ico` silently does nothing; `app` works. Verify by comparing icons, not by trusting the
    build: `ExtractAssociatedIcon` on your setup exe must differ from the one on `installerbase.exe`.
18. **`<InstallerWindowIcon>` needs a PNG**, not the `.ico` — IFW's own binary may not ship the ICO
    image plugin. Config-referenced filenames must be unique, so the same artwork used in two places
    is two files on disk (here `app.ico` + `windowicon.png` + `logo.png`).
19. **No `<Banner>` with `Modern` style.** QWizard paints the page title *over* the banner, in the
    theme's text colour, so a light strip turns unreadable when Windows is in dark mode. `<Logo>`
    (drawn top-right of the header band) is the safe place for artwork.
20. **IFW's own first page (Introduction) is only reachable from a control script** —
    `<ControlScript>` in `config.xml`. A component script is too late: `setDefaultPageVisible(
    QInstaller.Introduction, false)` has no effect and `addWizardPage(..., QInstaller.Introduction)`
    returns false. In the control script:
    `Controller.prototype.IntroductionPageCallback = function () { var p = gui.currentPageWidget();
    p.title = "Welcome"; p.MessageLabel.setText("<html>…</html>") }`.
21. **A control script runs in QJSEngine and has no `QInstaller` object.** Reading
    `QInstaller.Introduction` there throws — and the symptom is not an error dialog, it is a wizard
    that opens with an **empty component list** (space required falls to the installer's own size).
    Name the file `.js` and keep it to `function Controller() {}` plus
    `Controller.prototype.<PageName>Callback`.
22. **`addWizardPage` inserts *before* the page it is given.** To land after page X, name page X's
    successor.
23. **`<WizardShowPageList>false</WizardShowPageList>`** for a one-component product: the sidebar
    also lists pages this install never shows. And **`<WizardDefaultHeight>` may need raising** —
    IFW's default clips a first page with more than two paragraphs (the text is there, just cut off).
24. **A custom page is titled by the widget's `windowTitle` and nothing else.** There is no
    `windowSubTitle` or `windowText` property on the page object; assigning one is ignored.
25. **`--verbose` output is block-buffered when redirected**, so killing the wizard loses most of
    the log. To debug a script, put a temporary `QMessageBox.information("dbg","dbg","x=" + ok)` in
    it and screenshot the dialog; remove it once the answer is known.
26. **Hiding the component-selection page is safe when the component has `<Default>true</Default>`** —
    for a one-component product that page is a single pre-checked row asking for no decision, and
    `addWizardPage` may still be anchored on a hidden page.
27. **`<RunProgram>` puts a checkbox on the finish page and it is *checked by default*.**
    `<RunProgramDescription>` is its label; without it IFW writes "Run `<Name>` now". The finish page
    only exists in a GUI run (`--root` is refused graphically), so verifying it means installing for
    real and purging afterwards — read the checkbox instead of clicking Finish if launching the app
    would take over the machine you are testing on.

28. **A second release cannot be installed over the first one, by default.** IFW refuses a target
    folder that already holds an installation (`TargetDirectoryInUse`: "The directory you selected
    already exists and contains an installation"), and it checks in **two** places: the target-page
    `validatePage` and again at install time. Both are skipped only when `config.xml` has
    `<RemoveTargetDir>false</RemoveTargetDir>` — the built-in page's own check is gated on that value
    too, so a custom target page alone does not help. The cost of `false`: uninstall leaves the
    folder behind, and `purge` stops cleaning the maintenance tool (see 29).
29. **`purge` does not leave an empty folder, and the command-line install refuses anything that
    looks installed.** What IFW looks for is `maintenancetool.exe`; purge also leaves
    `maintenancetool.exe.new`, `installerResources/` and (with `RemoveTargetDir` true)
    `InstallationLog.txt`. A script that updates in place must delete all of them after purging —
    if it deletes only the log, `install` fails with the same refusal and the failure is silent
    unless the log is kept.
30. **XML comments cannot contain `--`.** Writing `install --root` inside a `<!-- -->` in
    `config.xml` kills `binarycreator` with `Expected '>', but got '[a-zA-Z]'` and a line number
    pointing at the comment's end, not at the dashes.
31. **Adding your own target-directory page does not remove IFW's.** `addWizardPage` inserts next to
    it, so the wizard asks for the folder twice, and which of the two comes first is not stable
    between runs. Hide the built-in one with `installer.setDefaultPageVisible(QInstaller.TargetDirectory,
    false)` from the `Component()` constructor; anchoring your page on that (now hidden) page id is fine.
32. **Installing over an existing root leaves the previous install's uninstall key behind**, so the
    OS app list shows the product twice (same folder, different GUID). Nothing in the installed
    folder references that GUID, so a script cannot find it — delete the stale key by hand. A GUI
    install over an existing root also leaves `maintenancetool.exe.new` (the full tool, tens of MB)
    until the maintenance tool runs once.
33. **The title bar is `<Title>` plus IFW's own hard-coded word "Setup"** (it is compiled into
    `packagemanagergui.cpp`), and assigning `gui.windowTitle` from a control script does not stick.
    If the setup file never carries a version in its name, put the number in `<Title>` and on the
    first page, reading `installer.value("ProductVersion")` in scripts so it always matches the
    payload.
34. **`@StartMenuDir@` is only a real path if IFW's own Start Menu page runs.** Hide that page
    (`setDefaultPageVisible(QInstaller.StartMenuSelection, false)`) and the variable stays the bare
    folder name from `<StartMenuDir>`, so `CreateShortcut` writes the `.lnk` beside the setup
    process's **current directory** instead of the Start Menu. A headless `--root` install resolves it
    correctly, so only a GUI run catches this. Either test the GUI path or spell the folder out with
    `@HomeDir@`.
 35. **The packed setup .exe has no file properties of its own** — `binarycreator` copies its
    `installerbase.exe`, whose version resource carries empty strings, so Properties ▸ Details on the
    download shows no company, product or version. Stamp **a copy of the template** and pass it with
    `-t`; **never stamp the finished setup**: `BeginUpdateResource` rewrites the PE and drops
    everything after the last section, which is where the offline payload sits (measured: 12 MB gone,
    and an installer that cannot install). Write the replacement in the language the template already
    uses — adding a second `RT_VERSION` leaves the empty one winning — and note `VS_FIXEDFILEINFO`
    begins with the DWORD `0xFEEF04BD` (`BD 04 EF FE` on disk): get one byte wrong and Windows reports
    the resource as absent, with no error from the API. A signing step goes after this one, because
    editing resources invalidates a signature.
 36. **Two PowerShell traps bite a raw-bytes resource writer.** A parameter keeps its declared type
    for the rest of the function, so `function F([string]$Key) { $key = …bytes }` silently coerces
    the bytes to `"67 0 111 0 …"` — PowerShell names are case-insensitive, so `$key` *is* `$Key`. And
    a function returning `[byte[]]` hands its caller an `Object[]`, which `List[byte].AddRange`
    rejects: cast at the call site.

## 4. Releasing — the order is the whole point

The version, the binary, the tag and the release page must agree. That is only true in this order:

```powershell
# 0. bump project(App VERSION 0.5.0) in CMakeLists.txt and commit it; tests green
powershell -File installer\build-installer.ps1      # 1. refuses a stale exe, <Version> from the exe
git add installer/config.xml installer/packages/*/meta/package.xml
git commit -m "Installer: version 0.5.0"             # 2. the derived bump goes in the repo
git tag -a v0.5.0 -m "App v0.5.0"                    # 3. tag the commit this build came from
git push origin main && git push origin v0.5.0       # 4. tag must be on GitHub before the release
gh release create v0.5.0 build\App-Setup.exe --repo <owner>/<repo> --verify-tag --title v0.5.0 --notes-file notes.md
```

- **Build before tagging**, and compare the exe's `FileVersion` with the tag before pushing
  anything. The tag then points at a tree that reproduces the artifact exactly.
- **Push the tag before `gh release create`.** Without a pushed tag, GitHub happily invents one at
  the current tip — so the release would claim a commit newer than the binary. `--verify-tag`
  refuses that. It proves the tag *exists*, not that the exe came from it: the order above, the
  stale-exe check and the file-version comparison are what keep the binary honest.
- **Name the asset exactly what the README links to** (e.g. `App-Setup.exe`), since the docs point
  at *latest release*.
- Refuse to run the flow on a dirty tree; refuse a tag that does not match the declared version.

## 5. Verify a release, every time

```powershell
Get-FileHash build\App-Setup.exe -Algorithm SHA256            # local
gh release view v0.5.0 --json assets --jq '.assets[].digest'    # remote: sha256:...
Invoke-WebRequest <browser_download_url> -Method Head -UseBasicParsing   # HTTP 200 + byte count
```

The digests must match. That single check catches "uploaded the wrong build".

## 6. Testing the installer without a mouse

```powershell
build\App-Setup.exe install com.vendor.app --root <temp> --am --confirm-command
<temp>\maintenancetool.exe purge --root <temp> --am --confirm-command
```

- **`--root` is rejected in graphical mode** — a GUI run installs for real.
- **`@DesktopDir@` and `@StartMenuDir@` ignore `--root`** and touch the *real* user folders, so a
  headless test creates and removes real shortcuts. Expect that; clean up after.
- **The wizard freezes if its stderr is a pipe nobody drains.** Capture output with
  `cmd /c App-Setup.exe --verbose > log.txt 2>&1` (file redirection never blocks), never
  `Start-Process -RedirectStandardError`.
- A headless run never shows custom pages, so it exercises the `installer.setValue` defaults only.
- Script `console.log()` output lands in `<install>\InstallationLog.txt` — that is where to print
  debug values from `installscript.qs`.
- **To check the pages themselves, drive the wizard.** `agent-desktop snapshot --app App-Setup.exe`
  returns a tree whose nodes carry a `ref_id`; `agent-desktop click <ref_id>` then presses that
  button through the accessibility API (the `click` command takes **no** `--app`, and `--headed`
  fails on this with *"Target window did not become foreground"*).
  `agent-desktop screenshot <file.png> --app App-Setup.exe` captures the window. Snapshot → click →
  screenshot, once per page, is a full visual regression pass with no mouse.
- **No accessibility CLI?** The same walk works with plain UI Automation from PowerShell:
  `Add-Type -AssemblyName UIAutomationClient`, find the window with
  `AutomationElement::RootElement.FindFirst(Children, PropertyCondition(NameProperty,"App Setup"))`,
  read every label with `FindAll(Descendants, TrueCondition)`, and press a button with
  `InvokePattern.Invoke()`. Qt exposes its widgets here, and unlike a physical click it needs no
  foreground window.
- **Hiding or re-ordering a default page is invisible to a headless run** — verify it in the walk
  above. A page that silently does nothing is a script error with no message: print the return value
  of `addWizardPage` / `setDefaultPageVisible` with a temporary `QMessageBox` (gotcha 25) instead of
  re-reading the script.
- **Purges are package-keyed, not root-keyed, and they are not synchronous from a script.**
  `maintenancetool.exe purge --root <scratch>` resolves *which* files through the shared registry, so
  a purge can reach an install in a different folder; PowerShell's `&` also returns before the tool
  exits. Run one purge at a time, wait for the process, and never leave a purge in flight while
  another install or purge runs.
- **Launch the wizard with `Start-Process`, not with an automation `launch` command**, which waits for
  the process to settle and burns its whole timeout on a wizard that stays open. Then poll
  `list-windows`. After each click, snapshot again: the primary button keeps its automation id but
  renames (`Next >` → `Install` → `Finish`), and a snapshot taken too early still shows the old page.

## 7. PowerShell and GitHub CLI traps

| Symptom | Cause → fix |
|---|---|
| GitHub API 422 "For 'properties/body' … is not a string" | `Get-Content -Raw` gives an object with note properties → use `[IO.File]::ReadAllText($p, [Text.Encoding]::UTF8)` |
| Em-dashes/… turn into `?` in the release body | PowerShell 5.1 reads UTF-8 as ANSI → same fix, explicit UTF-8 |
| Script dies on `gh auth status` "not logged in" | native stderr + `$ErrorActionPreference = 'Stop'` = terminating error → wrap the probe in `try { } catch { $false }` |
| `Invoke-WebRequest` fails in a script/non-interactive shell | add `-UseBasicParsing` |
| `git push` prints a red `NativeCommandError` but worked | git writes progress to stderr; trust `$LASTEXITCODE` and `git status -sb`, not colour |
| `gh auth login --with-token` → "missing required scope 'read:org'" | the token Git Credential Manager holds lacks that scope → set `$env:GH_TOKEN` for the child process (nothing written to disk), or log in once with `gh auth login --web` |
| Ternary `? :` is a syntax error | Windows PowerShell 5.1 has none; use `if`/`$(if () {} else {})` |

## 8. What the two scripts guarantee

`build-installer.ps1`: refuses a missing **or stale** exe (the newest of `src\*.{cpp,h}`,
`CMakeLists.txt` and the version template must predate it — otherwise a stale binary ships
silently), reads `<Version>` out of the exe's file properties, stages exe + Qt DLLs + CRT, mirrors
into `data/`, packs `--offline-only` from `installerbase.exe`.
`release.ps1`: refuses a tag that disagrees with `project(VERSION)`, enforces §4's order, compares
the built exe's `FileVersion` with the tag before pushing, reuses the git credential for `gh`, and
`-DryRun` runs every check while changing nothing — use it to confirm the plan before publishing.
Native commands (`git`, `gh`) are run through one helper that sets `$ErrorActionPreference` to
`Continue` locally and throws only on a non-zero `$LASTEXITCODE`.
