# Publishes a release in the one order that keeps the version, the binary, the tag and the
# release page telling the same story. The version lives in exactly ONE place: project(VERSION)
# in CMakeLists.txt. Bump that number, commit it, then run:
#   powershell -File installer\release.ps1 [-NotesFile notes.md] [-DryRun]
# The tag defaults to v<that version>; -Tag is only for confirming you mean the same number.
param(
    [string]$Tag,
    [string]$NotesFile,
    [switch]$DryRun
)
$ErrorActionPreference = "Stop"
$root  = Split-Path -Parent $PSScriptRoot
$setup = Join-Path $root "build\KidsMode-Setup.exe"
$app   = Join-Path $root "build\Desktop_Qt_6_11_0_MSVC2022_64bit_Release\KidsMode.exe"
$repo  = "giftofsky/KidsMode"

# git and gh write progress to stderr, which "Stop" turns into a fatal error; run them here so
# only a non-zero exit code counts as failure.
function Invoke-Tool {
    param([string]$File, [Parameter(ValueFromRemainingArguments)]$Args)
    $ErrorActionPreference = "Continue"
    $out = & $File @Args 2>&1
    if ($LASTEXITCODE) { throw "$File $($Args -join ' ') failed ($LASTEXITCODE): $($out -join ' ')" }
    $out
}

# 1. The declared version is the truth; the tag has to agree with it.
$declared = [regex]::Match(
    [IO.File]::ReadAllText((Join-Path $root "CMakeLists.txt")),
    'project\s*\(\s*KidsMode\s+VERSION\s+([0-9][0-9.]*)').Groups[1].Value
if (-not $declared) { throw "no project(KidsMode VERSION x.y) in CMakeLists.txt" }
if (-not $Tag) { $Tag = "v$declared" }
if ($Tag -ne "v$declared") {
    throw "tag $Tag does not match project(VERSION $declared) in CMakeLists.txt - bump that number first, or drop -Tag"
}
$version = (@($declared.Split('.')) + '0', '0')[0..2] -join '.'   # what the exe and IFW will say
if (Invoke-Tool git -C $root ls-remote --tags origin "refs/tags/$Tag") {
    throw "$Tag is already on GitHub - bump project(KidsMode VERSION ...) in CMakeLists.txt and commit it first"
}

# 2. A tag is only honest if it points at committed code.
$dirty = Invoke-Tool git -C $root status --porcelain
if ($dirty) { throw "commit everything first, or the tag will not describe the build:`n$($dirty -join ' ')" }

# 3. gh needs a token. Reuse the one Git Credential Manager already holds for github.com; it is
#    passed to the child process only, never written to disk. (gh auth login wants a read:org
#    scope that this token does not have.)
$haveLogin = try { [bool](gh auth status 2>&1) } catch { $false }
if (-not $haveLogin -and -not $env:GH_TOKEN) {
    $raw = ("protocol=https`nhost=github.com`n`n" | git credential fill) | Out-String
    $env:GH_TOKEN = [regex]::Match($raw, "password=(.+)").Groups[1].Value.Trim()
    if (-not $env:GH_TOKEN) { throw "no github credential found" }
}
"gh as: $(Invoke-Tool gh api user --jq .login)"

if ($DryRun) {
    "dry run: would build $version, commit the metadata bump, tag HEAD as $Tag, push main + $Tag,"
    "  then gh release create $Tag build\KidsMode-Setup.exe --verify-tag --title $Tag --notes-file ..."
    return
}

# 4. Build. build-installer.ps1 refuses a stale exe and takes <Version> from the exe itself.
& (Join-Path $PSScriptRoot "build-installer.ps1")

# 5. The binary must carry the version the tag announces.
if ((Get-Item $app).VersionInfo.FileVersion -ne $version) {
    throw "KidsMode.exe says '$((Get-Item $app).VersionInfo.FileVersion)', releasing $version - rebuild the Release target"
}

# 6. Commit the derived metadata so the repo says the same version as the exe.
$meta = @("installer/config.xml", "installer/packages/com.kidsmode.app/meta/package.xml")
if (Invoke-Tool git -C $root status --porcelain -- $meta) {
    Invoke-Tool git -C $root add -- $meta | Out-Null
    Invoke-Tool git -C $root commit -q -m "Installer: version $version" | Out-Null
}

# 7. Tag the commit this build came from, and push both before the release: --verify-tag refuses
#    a tag GitHub has never seen (otherwise GitHub invents one at a newer commit than the exe).
if (-not (Invoke-Tool git -C $root tag -l $Tag)) {
    # long forms only: "-a" would prefix-match Invoke-Tool's own $Args parameter and then "-C"
    # fails to bind; a single-dash short option is a landmine in this helper.
    Invoke-Tool git -C $root tag --annotate $Tag --message "Kids Mode $Tag" | Out-Null
}
Invoke-Tool git -C $root push origin HEAD | Out-Null
Invoke-Tool git -C $root push origin $Tag | Out-Null

# 8. Release. The asset keeps the name the README links to.
$notes = if ($NotesFile) { @("--notes-file", $NotesFile) } else { @("--generate-notes") }
Invoke-Tool gh release create $Tag $setup --repo $repo --verify-tag --title $Tag @notes | Out-Null
"sha256 $((Get-FileHash $setup -Algorithm SHA256).Hash)  $((Get-Item $setup).Length) bytes"
"link   https://github.com/$repo/releases/tag/$Tag"
"check  gh release view $Tag --repo $repo --json assets --jq '.assets[].digest'"
