param(
    [Parameter(Position = 0)]
    [string]$Target
)

$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
$VersionFile = Join-Path $Root "osu-relife\VERSION"
$HeaderFile = Join-Path $Root "osu-relife\version.h"
$InstallerFile = Join-Path $Root "installer\installer.iss"
$Utf8NoBom = New-Object System.Text.UTF8Encoding($false)

if (-not (Test-Path $VersionFile)) {
    Write-Error "VERSION file not found at $VersionFile"
    exit 1
}

$Current = (Get-Content -Path $VersionFile -Raw).Trim()
if ($Current -notmatch '^(\d+)\.(\d+)(?:\.(\d+))?$') {
    Write-Error "Invalid current version in VERSION: '$Current'"
    exit 1
}

$Major = [int]$Matches[1]
$Minor = [int]$Matches[2]
$Patch = if ($Matches[3]) { [int]$Matches[3] } else { 0 }

if (-not $Target) {
    Write-Output "Current version: $Major.$Minor.$Patch"
    Write-Output ""
    Write-Output "Usage:"
    Write-Output "  scripts\bump-version.bat patch       # $Major.$Minor.$($Patch + 1)"
    Write-Output "  scripts\bump-version.bat minor       # $Major.$($Minor + 1).0"
    Write-Output "  scripts\bump-version.bat major       # $($Major + 1).0.0"
    Write-Output "  scripts\bump-version.bat X.Y.Z       # set explicit version"
    exit 0
}

switch ($Target.ToLowerInvariant()) {
    "major" {
        $Major++
        $Minor = 0
        $Patch = 0
    }
    "minor" {
        $Minor++
        $Patch = 0
    }
    "patch" {
        $Patch++
    }
    default {
        $Clean = $Target.Trim().TrimStart('v', 'V')
        if ($Clean -notmatch '^(\d+)\.(\d+)(?:\.(\d+))?$') {
            Write-Error "Invalid version argument '$Target'. Expected 'major', 'minor', 'patch', or 'X.Y.Z'."
            exit 1
        }
        $Major = [int]$Matches[1]
        $Minor = [int]$Matches[2]
        $Patch = if ($Matches[3]) { [int]$Matches[3] } else { 0 }
    }
}

$NewVersion = "$Major.$Minor.$Patch"

# 1. Update osu-relife/VERSION
[System.IO.File]::WriteAllText($VersionFile, "$NewVersion`r`n", $Utf8NoBom)

# 2. Update osu-relife/version.h
$HeaderContent = @"
#ifndef _H_VERSION
#define _H_VERSION

#define APP_VERSION_MAJOR $Major
#define APP_VERSION_MINOR $Minor
#define APP_VERSION_PATCH $Patch
#define APP_VERSION "$NewVersion"
#define APP_VERSION_W L"$NewVersion"

#endif
"@
[System.IO.File]::WriteAllText($HeaderFile, $HeaderContent + "`r`n", $Utf8NoBom)

# 3. Update installer/installer.iss
if (Test-Path $InstallerFile) {
    $IssContent = [System.IO.File]::ReadAllText($InstallerFile)
    $IssUpdated = [regex]::Replace($IssContent, '(?m)^AppVersion=.*$', "AppVersion=$NewVersion")
    [System.IO.File]::WriteAllText($InstallerFile, $IssUpdated, $Utf8NoBom)
}

Write-Output "Version updated: $Current -> $NewVersion"
Write-Output "Updated files:"
Write-Output "  - osu-relife\VERSION"
Write-Output "  - osu-relife\version.h"
if (Test-Path $InstallerFile) {
    Write-Output "  - installer\installer.iss"
}
