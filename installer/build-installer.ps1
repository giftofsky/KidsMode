# Builds build\KidsMode-Setup.exe: deploys KidsMode.exe with the Qt runtime and the
# MSVC CRT, then packs everything into a single offline installer with the Qt
# Installer Framework. Build the Release target first.
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$qt   = "E:\Qt\6.11.0\msvc2022_64\bin"
$ifw  = "E:\Qt\Tools\QtInstallerFramework\4.10\bin"
$build = Join-Path $root "build\Desktop_Qt_6_11_0_MSVC2022_64bit_Release"
$stage = Join-Path $root "build\installer-stage"
$data  = Join-Path $PSScriptRoot "packages\com.kidsmode.app\data"

$exe = Join-Path $build "KidsMode.exe"
if (-not (Test-Path $exe)) { throw "build KidsMode Release first" }
# Otherwise a stale binary ships silently. Every input has to predate the exe - the version
# template included, or the installer advertises a version the binary does not carry.
$exeTime = (Get-Item $exe).LastWriteTime
$inputs = @(Get-ChildItem (Join-Path $root "src") -Include *.cpp, *.h -Recurse)
$inputs += Get-Item (Join-Path $root "CMakeLists.txt"), (Join-Path $root "resources\version.rc.in")
$stale = $inputs | Where-Object { $_.LastWriteTime -gt $exeTime }
if ($stale) { throw "KidsMode.exe is older than $(($stale.Name | Select-Object -First 3) -join ', ') - rebuild the Release target first" }
# The setup icon and the header art are copies made by make-assets.ps1, so they can go stale the same
# way the exe can - and a wrong icon on the download is the first thing anyone sees. logo.png is the
# marker: unlike a copied app.ico it always carries the time it was generated.
$art = Get-Item (Join-Path $PSScriptRoot "logo.png") -ErrorAction SilentlyContinue
$artSource = Get-ChildItem (Join-Path $root "resources") -Include *.png, *.ico -Recurse
if (-not $art -or ($artSource | Where-Object { $_.LastWriteTime -gt $art.LastWriteTime })) {
    throw "installer\logo.png is missing or older than resources\ - run installer\make-assets.ps1 first"
}

# 1. Stage the app: exe + Qt DLLs/plugins + VC runtime (not on every PC).
Remove-Item $stage -Recurse -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory $stage | Out-Null
Copy-Item (Join-Path $build "KidsMode.exe") $stage
& (Join-Path $qt "windeployqt.exe") --release --no-translations --no-system-d3d-compiler --no-opengl-sw (Join-Path $stage "KidsMode.exe") | Out-Null
$crt = Get-ChildItem "C:\Program Files*\Microsoft Visual Studio\2022\*\VC\Redist\MSVC\*\x64\Microsoft.VC143.CRT\*.dll" -ErrorAction SilentlyContinue |
    Group-Object DirectoryName | Sort-Object Name | Select-Object -Last 1
if ($crt) { Copy-Item $crt.Group.FullName $stage } else { Write-Warning "VC redist not found; installer will need the VC++ runtime installed" }

# 2. Version: read it back out of the binary. CMake stamps it from project(VERSION) in
# CMakeLists.txt, so the installer can never advertise a version the exe does not carry.
$Version = (Get-Item $exe).VersionInfo.FileVersion
if ($Version -notmatch '^\d+(\.\d+){1,3}$') {
    throw "KidsMode.exe carries no file version (got '$Version') - re-run CMake and rebuild; the version comes from project(VERSION) in CMakeLists.txt"
}
$Version = (@($Version.Split('.')) + '0', '0')[0..2] -join '.'   # IFW wants a dotted triple
foreach ($meta in @((Join-Path $PSScriptRoot "config.xml"),
                    (Join-Path $PSScriptRoot "packages\com.kidsmode.app\meta\package.xml"))) {
    $xml = [IO.File]::ReadAllText($meta)
    $new = [regex]::Replace($xml, '<Version>[^<]*</Version>', "<Version>$Version</Version>")
    if ($meta.EndsWith("config.xml")) {   # the title bar carries the version too: <Title> + IFW's own "Setup"
        $new = [regex]::Replace($new, '<Title>[^<]*</Title>', "<Title>Kids Mode $Version</Title>")
    }
    if ($new -ne $xml) {
        [IO.File]::WriteAllText($meta, $new)
        "version $Version written to $([IO.Path]::GetFileName($meta))"
    }
}

# 3. Pack: mirror the stage into the package payload, then run binarycreator.
robocopy $stage $data /MIR /NFL /NDL /NJH /NJS | Out-Null
if ($LASTEXITCODE -ge 8) { throw "staging copy failed" }
$setup = Join-Path $root "build\KidsMode-Setup.exe"
Remove-Item $setup -Force -ErrorAction SilentlyContinue
& (Join-Path $ifw "binarycreator.exe") --offline-only -t (Join-Path $ifw "installerbase.exe") `
    -c (Join-Path $PSScriptRoot "config.xml") -p (Join-Path $PSScriptRoot "packages") $setup
if ($LASTEXITCODE -ne 0 -or -not (Test-Path $setup)) { throw "binarycreator failed" }
"created $setup ({0:N1} MB)" -f ((Get-Item $setup).Length / 1MB)
