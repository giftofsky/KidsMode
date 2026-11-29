# Publishes a release in the only order that keeps the tag, the binary and the release page
# telling the truth: commit -> tag -> build (version comes from that tag) -> push -> gh release.
#   powershell -File installer\release.ps1 -Tag v0.5 [-NotesFile notes.md] [-DryRun]
param(
    [Parameter(Mandatory)][string]$Tag,
    [string]$NotesFile,
    [switch]$DryRun
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$exe  = Join-Path $root "build\KidsMode-Setup.exe"
$repo = "giftofsky/KidsMode"

if ($Tag -notmatch '^v\d+\.\d+(\.\d+)?$') { throw "tag must look like v0.5" }

# 1. A tag is only honest if it points at committed code.
$dirty = (& git -C $root status --porcelain)
if ($dirty) { throw "commit everything first, or the tag will not describe the build:`n$dirty" }

# 2. gh needs a token. Reuse the one Git Credential Manager already holds for github.com; it is
#    passed to the child process only, never written to disk. (gh auth login wants a read:org
#    scope that this token does not have.) gh reports "not logged in" on stderr, which the
#    Stop preference turns into an error, so the probe is wrapped.
$haveLogin = try { [bool](& gh auth status 2>&1) } catch { $false }
if (-not $haveLogin -and -not $env:GH_TOKEN) {
    $raw = ("protocol=https`nhost=github.com`n`n" | git credential fill) | Out-String
    $env:GH_TOKEN = [regex]::Match($raw, "password=(.+)").Groups[1].Value.Trim()
    if (-not $env:GH_TOKEN) { throw "no github credential found" }
}
"gh as: $(gh api user --jq .login)"

if ($DryRun) {
    "dry run: would tag HEAD as $Tag, build the installer, push main + $Tag, then:"
    "  gh release create $Tag build\KidsMode-Setup.exe --verify-tag --title $Tag --notes-file ..."
    return
}

# 3. Tag the commit this build comes from.
if (-not (& git -C $root tag -l $Tag)) { & git -C $root tag -a $Tag -m "Kids Mode $Tag" }

# 4. Build. build-installer.ps1 reads the version from that tag and rewrites the IFW metadata.
& (Join-Path $PSScriptRoot "build-installer.ps1")

# 5. Commit the metadata bump so the repo says the same version as the exe.
$meta = @("installer/config.xml", "installer/packages/com.kidsmode.app/meta/package.xml")
if (& git -C $root status --porcelain -- $meta) {
    & git -C $root add -- $meta
    & git -C $root commit -q -m "Installer: version $($Tag.TrimStart('v'))"
}

# 6. Push before the release: --verify-tag refuses a tag GitHub has never seen.
& git -C $root push origin HEAD 2>&1 | Out-Null
& git -C $root push origin $Tag 2>&1 | Out-Null

# 7. Release. --verify-tag stops GitHub inventing a tag at a newer commit than this binary.
$notes = if ($NotesFile) { @("--notes-file", $NotesFile) } else { @("--generate-notes") }
& gh release create $Tag $exe --repo $repo --verify-tag --title $Tag @notes
"sha256 $( (Get-FileHash $exe -Algorithm SHA256).Hash )  $((Get-Item $exe).Length) bytes"
"link   https://github.com/$repo/releases/tag/$Tag"
