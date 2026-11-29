# Builds build\KidsMode-Setup.exe: deploys KidsMode.exe with the Qt runtime and the
# MSVC CRT, then packs everything into a single offline installer with the Qt
# Installer Framework. Build the Release target first.
param([string]$Version)   # defaults to the newest git tag, e.g. v0.4 -> 0.4.0
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$qt   = "E:\Qt\6.11.0\msvc2022_64\bin"
$ifw  = "E:\Qt\Tools\QtInstallerFramework\4.10\bin"
$build = Join-Path $root "build\Desktop_Qt_6_11_0_MSVC2022_64bit_Release"
$stage = Join-Path $root "build\installer-stage"
$data  = Join-Path $PSScriptRoot "packages\com.kidsmode.app\data"

if (-not (Test-Path (Join-Path $build "KidsMode.exe"))) { throw "build KidsMode Release first" }
# Otherwise a stale binary ships silently: every source file has to predate it.
$exeTime = (Get-Item (Join-Path $build "KidsMode.exe")).LastWriteTime
$stale = Get-ChildItem (Join-Path $root "src") -Include *.cpp, *.h -Recurse |
    Where-Object { $_.LastWriteTime -gt $exeTime }
if ($stale) { throw "KidsMode.exe is older than $(($stale.Name | Select-Object -First 3) -join ', ') - build the Release target first" }

# 1. Stage the app: exe + Qt DLLs/plugins + VC runtime (not on every PC).
Remove-Item $stage -Recurse -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory $stage | Out-Null
Copy-Item (Join-Path $build "KidsMode.exe") $stage
& (Join-Path $qt "windeployqt.exe") --release --no-translations --no-system-d3d-compiler --no-opengl-sw (Join-Path $stage "KidsMode.exe") | Out-Null
$crt = Get-ChildItem "C:\Program Files*\Microsoft Visual Studio\2022\*\VC\Redist\MSVC\*\x64\Microsoft.VC143.CRT\*.dll" -ErrorAction SilentlyContinue |
    Group-Object DirectoryName | Sort-Object Name | Select-Object -Last 1
if ($crt) { Copy-Item $crt.Group.FullName $stage } else { Write-Warning "VC redist not found; installer will need the VC++ runtime installed" }

# 2. Version: follow the newest git tag, so the installer metadata, the tag and the GitHub release
# all say the same thing. IFW wants dotted numeric, so v0.4 becomes 0.4.0.
if (-not $Version) {
    $tag = (& git -C $root describe --tags --abbrev=0 2>$null)
    if (-not $tag) { throw "no git tag to take the version from; pass -Version" }
    $Version = ($tag -replace '^v', '').Trim()
}
if ($Version -notmatch '^\d+(\.\d+){0,2}$') { throw "version '$Version' is not n, n.n or n.n.n" }
$Version = (@($Version.Split('.')) + '0', '0')[0..2] -join '.'
foreach ($meta in @((Join-Path $PSScriptRoot "config.xml"),
                    (Join-Path $PSScriptRoot "packages\com.kidsmode.app\meta\package.xml"))) {
    $xml = [IO.File]::ReadAllText($meta)
    $new = [regex]::Replace($xml, '<Version>[^<]*</Version>', "<Version>$Version</Version>")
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
