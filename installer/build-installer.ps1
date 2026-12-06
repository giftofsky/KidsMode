# Builds build\KidsMode-Setup.exe: deploys KidsMode.exe with the Qt runtime and the
# MSVC CRT, gives the setup .exe its own file properties, then packs everything into a single
# offline installer with the Qt Installer Framework. Build the Release target first.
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

# 3. The setup .exe's own file properties, stamped into the TEMPLATE binarycreator starts from.
# installerbase.exe carries a version resource whose strings are all empty, so Properties > Details
# on the downloaded file was blank: no version for a parent to read over the phone, nothing for a
# support ticket to name, and a signing service (SignPath) refuses artifacts whose metadata it
# cannot check. Stamp the template and never the packed setup: BeginUpdateResource rewrites the PE
# and drops whatever sits after the last section, and that is where binarycreator keeps the payload
# (measured: stamping a finished setup lost 12 MB and left an installer that cannot install).
# The bytes are written by hand instead of compiled from a .rc, so this needs no Windows SDK.
# A future signing step has to come after this one - editing resources invalidates a signature.
if (-not ('Km.Res' -as [type])) {
    Add-Type -Namespace Km -Name Res -MemberDefinition @'
[DllImport("kernel32.dll", SetLastError = true)] static extern IntPtr LoadLibraryEx(string f, IntPtr h, uint flags);
[DllImport("kernel32.dll")] static extern bool FreeLibrary(IntPtr m);
delegate bool LangCb(IntPtr mod, IntPtr type, IntPtr name, ushort lang, IntPtr param);
[DllImport("kernel32.dll")] static extern bool EnumResourceLanguages(IntPtr m, IntPtr t, IntPtr n, LangCb cb, IntPtr p);
[DllImport("kernel32.dll", SetLastError = true, CharSet = CharSet.Unicode)]
static extern IntPtr BeginUpdateResource(string p, bool del);
[DllImport("kernel32.dll", SetLastError = true)]
static extern bool UpdateResource(IntPtr h, IntPtr t, IntPtr n, ushort lang, byte[] data, int len);
[DllImport("kernel32.dll", SetLastError = true)] static extern bool EndUpdateResource(IntPtr h, uint flags);
static System.Collections.Generic.List<int> _langs = new System.Collections.Generic.List<int>();
static bool Cb(IntPtr m, IntPtr t, IntPtr n, ushort l, IntPtr p) { if (!_langs.Contains((int) l)) _langs.Add((int) l); return true; }
static string Win32() { return new System.ComponentModel.Win32Exception(System.Runtime.InteropServices.Marshal.GetLastWin32Error()).Message; }
// Replaces RT_VERSION (16) id 1 in every language the file already carries, so the new strings
// land on top of installerbase's empty ones instead of sitting beside them.
public static string Stamp(string path, byte[] data) {
    _langs.Clear();
    IntPtr mod = LoadLibraryEx(path, IntPtr.Zero, 0x22);   // as datafile, as image resource
    if (mod != IntPtr.Zero) { EnumResourceLanguages(mod, new IntPtr(16), new IntPtr(1), Cb, IntPtr.Zero); FreeLibrary(mod); }
    if (_langs.Count == 0) { _langs.Add(1033); }
    IntPtr h = BeginUpdateResource(path, false);
    if (h == IntPtr.Zero) { throw new Exception("BeginUpdateResource: " + Win32()); }
    foreach (int l in _langs) {
        if (!UpdateResource(h, new IntPtr(16), new IntPtr(1), (ushort) l, data, data.Length)) {
            throw new Exception("UpdateResource(" + l + "): " + Win32());
        }
    }
    if (!EndUpdateResource(h, 0)) { throw new Exception("EndUpdateResource: " + Win32()); }
    return string.Join(", ", _langs.ToArray());
}
'@
}
function U16([int]$n) { [BitConverter]::GetBytes([uint16]$n) }
function Uni([string]$s) { [Text.Encoding]::Unicode.GetBytes($s + [char]0) }
function Pad4([int]$n) { if ($n % 4) { 4 - ($n % 4) } else { 0 } }   # every block starts on 4 bytes
function Combine([object[]]$Parts) {
    $all = New-Object Collections.Generic.List[byte]
    foreach ($p in $Parts) { $all.AddRange([byte[]]$p) }
    $all.ToArray()
}
# One block of a VS_VERSION_INFO tree: length, value length, type, key, value, children - the
# layout Windows reads as Properties > Details. Type 1 is text, 0 binary.
function VersionBlock([string]$Key, [byte[]]$Value, [int]$Type, [byte[]]$Children = @()) {
    # Named apart from $Key on purpose: a parameter keeps its [string] type, so assigning bytes to
    # $key would quietly turn them into "67 0 111 0 ...".
    $keyBytes = [byte[]](Uni $Key)
    $pad = Pad4 (6 + $keyBytes.Length)
    $valPad = if ($Value) { Pad4 $Value.Length } else { 0 }
    $len = 6 + $keyBytes.Length + $pad + $(if ($Value) { $Value.Length + $valPad } else { 0 }) + $Children.Length
    if ($len % 4) { $len += 4 - ($len % 4) }
    $b = New-Object Collections.Generic.List[byte]
    $b.AddRange([byte[]](U16 $len))
    $b.AddRange([byte[]](U16 $(if (-not $Value) { 0 } elseif ($Type -eq 1) { $Value.Length / 2 } else { $Value.Length })))
    $b.AddRange([byte[]](U16 $Type))
    $b.AddRange($keyBytes); $b.AddRange([byte[]](New-Object byte[] $pad))
    if ($Value) { $b.AddRange($Value); $b.AddRange([byte[]](New-Object byte[] $valPad)) }
    $b.AddRange($Children)
    while ($b.Count -lt $len) { $b.Add(0) }
    $b.ToArray()
}
function VersionString([string]$Key, [string]$Value) { VersionBlock $Key (Uni $Value) 1 }

$ver = [version]$Version
# VS_FIXEDFILEINFO: 13 DWORDs, starting with the 0xFEEF04BD signature. A byte out of order here and
# Windows reads the whole resource as absent.
$fixed = [byte[]](0xBD, 0x04, 0xEF, 0xFE)
foreach ($n in 0x00010000, (($ver.Major -shl 16) -bor $ver.Minor), ($ver.Build -shl 16),
               (($ver.Major -shl 16) -bor $ver.Minor), ($ver.Build -shl 16),
               0x3F, 0, 0x00040004, 1, 0, 0, 0) {   # an app on NT, no flags, no date
    $fixed += [BitConverter]::GetBytes([uint32]$n)
}
$text = [ordered]@{
    CompanyName      = "JackyPowerStation"           # must match the app's and the certificate's
    FileDescription  = "Kids Mode Setup"
    FileVersion      = $Version
    InternalName     = "KidsMode-Setup"
    LegalCopyright   = "Copyright (C) 2026 JackyPowerStation"
    OriginalFilename = "KidsMode-Setup.exe"
    ProductName      = "Kids Mode"
    ProductVersion   = $Version
}
$strings = New-Object Collections.Generic.List[byte]
foreach ($k in $text.Keys) { $strings.AddRange([byte[]](VersionString $k $text[$k])) }
$codepage = [byte[]](0x09, 0x00, 0x00, 0x12)   # 0x0409 latin1, 0x1200 UTF-16
$locale = VersionBlock "040904b0" $null 1 $strings.ToArray()
$stringsBlock = VersionBlock "StringFileInfo" $null 1 (Combine @($locale))
$translation = VersionBlock "Translation" $codepage 0
$varBlock = VersionBlock "VarFileInfo" $null 1 (Combine @($translation))
$tree = VersionBlock "VS_VERSION_INFO" $fixed 0 (Combine @($stringsBlock, $varBlock))

$template = Join-Path $root "build\installerbase.exe"
Copy-Item (Join-Path $ifw "installerbase.exe") $template -Force
$stamped = [Km.Res]::Stamp($template, [byte[]]$tree)
$vi = (Get-Item $template).VersionInfo      # read once, after the write: PowerShell caches per path
if ($vi.FileVersion -ne $Version -or -not $vi.CompanyName) {
    throw "the stamped template does not read back (got '$($vi.FileVersion)' / '$($vi.CompanyName)')"
}
"template stamped ($($stamped)): $($vi.FileDescription) $($vi.FileVersion) by $($vi.CompanyName)"

# 4. Pack: mirror the stage into the package payload, then run binarycreator on the stamped template.
robocopy $stage $data /MIR /NFL /NDL /NJH /NJS | Out-Null
if ($LASTEXITCODE -ge 8) { throw "staging copy failed" }
$setup = Join-Path $root "build\KidsMode-Setup.exe"
Remove-Item $setup -Force -ErrorAction SilentlyContinue
& (Join-Path $ifw "binarycreator.exe") --offline-only -t $template `
    -c (Join-Path $PSScriptRoot "config.xml") -p (Join-Path $PSScriptRoot "packages") $setup
if ($LASTEXITCODE -ne 0 -or -not (Test-Path $setup)) { throw "binarycreator failed" }
$vi = (Get-Item $setup).VersionInfo
if ($vi.FileVersion -ne $Version) { throw "the packed setup does not carry the version resource (got '$($vi.FileVersion)')" }
"created $setup ($([Math]::Round((Get-Item $setup).Length / 1MB, 1)) MB), file properties: $($vi.FileDescription) $($vi.FileVersion)"
