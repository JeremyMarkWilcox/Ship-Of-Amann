# The players' zip from the release build:
#   powershell -ExecutionPolicy Bypass -File tools\port\package.ps1 [-Build build\release]
# Makes build\package\ShipOfAmann-v<version>-<build name>.zip: the exe, its .pdb (named stacks in crash reports),
# f3d.o2r, the list of controllers, CHANGES.md, README.txt, the licences, the art mod
# (tools\port\make_release_mod.py makes it) in mods\ and Jeremy's pointer pictures if there are any. Only those: it
# stops if anything else (a ROM, a save, a log, settings, another mod) would go in.
param([string]$Build = "build\release")
$ErrorActionPreference = "Stop"

$repo = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
$buildDir = Join-Path $repo $Build
$fromBuild = @("ship-of-amann.exe", "ship-of-amann.pdb", "f3d.o2r", "gamecontrollerdb.txt")
$fromRepo = @("CHANGES.md", "LICENSE", "THIRD_PARTY.md", "THIRD_PARTY_LICENSES.txt", "tools\port\README.txt")
$allowed = $fromBuild + ($fromRepo | ForEach-Object { Split-Path $_ -Leaf })

foreach ($f in $fromBuild) {
    if (-not (Test-Path (Join-Path $buildDir $f))) {
        throw "$f is missing from $buildDir. Build the release first."
    }
}

# The version, from CMakeLists.txt's project line
$v = [regex]::Match((Get-Content (Join-Path $repo "CMakeLists.txt") -Raw), 'project\(ship-of-amann VERSION ([0-9.]+)')
if (-not $v.Success) { throw "No version on CMakeLists.txt's project line." }
$version = $v.Groups[1].Value

# The art mod: pictures only, and not older than the mods it is made from
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem
$artName = "00_Ship_Of_Amann_Art.o2r"
$art = Join-Path $repo "out\release\$artName"
if (-not (Test-Path $art)) { throw "$art is missing. Make it first: python3 -I tools\port\make_release_mod.py" }
$artZip = [System.IO.Compression.ZipFile]::OpenRead($art)
try {
    $odd = @($artZip.Entries | Where-Object { $_.FullName -notmatch '^(manifest\.json|amann/mod\.json|borg/\d+\.b8)$' })
} finally {
    $artZip.Dispose()
}
if ($odd.Count) { throw "$artName holds more than pictures ($(($odd | ForEach-Object FullName) -join ', '))." }
foreach ($f in @("Lettering_mod.o2r", "Titles_test.o2r")) {
    $from = Join-Path $repo "build\dev44\mods\$f"
    if ((Test-Path $from) -and (Get-Item $from).LastWriteTime -gt (Get-Item $art).LastWriteTime) {
        Write-Warning "$f is newer than the art mod: run python3 -I tools\port\make_release_mod.py again."
    }
}

# The build's name, as the exe has it (cmake/BuildStamp.cmake): the commit, "-dirty" if built with uncommitted changes.
$stampFile = Join-Path $buildDir "generated\amann_build.h"
$stamp = "unknown"
if (Test-Path $stampFile) {
    $m = [regex]::Match((Get-Content $stampFile -Raw), '"([^"]*)"')
    if ($m.Success) { $stamp = $m.Groups[1].Value }
}
$head = (& git -C $repo rev-parse --short HEAD).Trim()
if ($stamp -like "*-dirty") {
    Write-Warning "This exe was built with uncommitted changes ($stamp): its reports can't be matched to a commit exactly."
} elseif ($stamp -ne $head) {
    Write-Warning "This exe was built at $stamp, but the repo is at $head now. Rebuild first for the latest."
}

# The build checked before it goes out (the test audit, item 7): check-everything.bat <its folder>, the full list,
# passed, after the exe was built. A warning, not a stop.
$checkReport = Join-Path $buildDir "logs\check-everything.txt"
$checkCommand = "check-everything.bat $(Split-Path $Build -Leaf)"
if (-not (Test-Path $checkReport)) {
    Write-Warning "This build hasn't been through check everything: run $checkCommand first (docs\CHECK_EVERYTHING.md)."
} else {
    $checkLines = @(Get-Content $checkReport)
    if ((Get-Item $checkReport).LastWriteTime -lt (Get-Item (Join-Path $buildDir $fromBuild[0])).LastWriteTime) {
        Write-Warning "This build's last check everything is older than its exe: run $checkCommand again."
    } elseif (-not ($checkLines -match '^result: PASSED')) {
        Write-Warning "This build's last check everything didn't pass, or didn't finish: $checkReport"
    } elseif ($checkLines[0] -match '\(the .* list\)') {
        Write-Warning "This build's last check everything ran a shorter list ($($checkLines[0])): run $checkCommand for the full one."
    }
}

$name = "ShipOfAmann-v$version-$stamp"
$out = Join-Path $repo "build\package"
$stage = Join-Path $out $name
$zip = Join-Path $out "$name.zip"
if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
if (Test-Path $zip) { Remove-Item $zip -Force }
New-Item -ItemType Directory -Path $stage -Force | Out-Null

foreach ($f in $fromBuild) { Copy-Item (Join-Path $buildDir $f) $stage }
foreach ($f in $fromRepo) { Copy-Item (Join-Path $repo $f) $stage }
New-Item -ItemType Directory -Path (Join-Path $stage "mods") -Force | Out-Null
Copy-Item $art (Join-Path $stage "mods")
# Jeremy's pointer pictures (U46f, assets\cursor\README.md), when he has made them: in cursor\ beside the exe
$cursorNames = @("cursor.png", "cursor-press.png")
foreach ($f in $cursorNames) {
    $from = Join-Path $repo "assets\cursor\$f"
    if (Test-Path $from) {
        New-Item -ItemType Directory -Path (Join-Path $stage "cursor") -Force | Out-Null
        Copy-Item $from (Join-Path $stage "cursor")
    }
}
$allowed += $cursorNames + @("cursor", "mods", $artName)

# Nothing but the list above: never a ROM, a save, a log, settings or another mod.
$extra = Get-ChildItem $stage -Recurse -Force | Where-Object { $allowed -notcontains $_.Name }
if ($extra) {
    throw "Not packaged: unexpected files in $stage ($(($extra | ForEach-Object Name) -join ', '))."
}

# The zip written entry by entry with forward slashes, as the zip format wants: PowerShell 5's Compress-Archive wrote the
# cursor folder's paths with backslashes, which a Mac or Linux unzip keeps as part of the file's name (2026-11-25)
$archive = [System.IO.Compression.ZipFile]::Open($zip, [System.IO.Compression.ZipArchiveMode]::Create)
try {
    $root = (Resolve-Path $stage).Path.TrimEnd('\') + '\'
    foreach ($file in Get-ChildItem $stage -Recurse -File) {
        $entry = $file.FullName.Substring($root.Length).Replace('\', '/')
        [void][System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $file.FullName, $entry,
            [System.IO.Compression.CompressionLevel]::Optimal)
    }
} finally {
    $archive.Dispose()
}
Remove-Item $stage -Recurse -Force
$size = [math]::Round((Get-Item $zip).Length / 1MB, 1)
Write-Host "Made $zip ($size MB)"
