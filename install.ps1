$ErrorActionPreference = "Stop"

Write-Host "Installing Neut Programming Language..." -ForegroundColor Cyan

# ------------------------------------------------------------
# Configuratie
# ------------------------------------------------------------

$repo = "thorbendegrave-ux/neut"
$installDir = Join-Path $env:LOCALAPPDATA "Neut"
$gccAssetName = "neut-mingw64.zip"

# Pas dit aan als je VS Code-bestanden ergens anders staan.
$extensionRoot = "https://raw.githubusercontent.com/$repo/main/vscode-neut"

# ------------------------------------------------------------
# Mappen aanmaken
# ------------------------------------------------------------

New-Item `
    -ItemType Directory `
    -Path $installDir `
    -Force | Out-Null

# ------------------------------------------------------------
# GitHub Release ophalen
# ------------------------------------------------------------

Write-Host "Finding latest Neut release..." -ForegroundColor Cyan

$release = Invoke-RestMethod `
    -Uri "https://api.github.com/repos/$repo/releases/latest" `
    -Headers @{
        "User-Agent" = "Neut-Installer"
    }

if (-not $release) {
    throw "De nieuwste GitHub Release kon niet worden opgehaald."
}

Write-Host "Latest release: $($release.tag_name)" -ForegroundColor Green

# ------------------------------------------------------------
# 1. Neut downloaden
# ------------------------------------------------------------

Write-Host "Finding Windows Neut package..." -ForegroundColor Cyan

$neutAsset = $release.assets |
    Where-Object {
        $_.name -match "\.zip$" -and
        $_.name -match "win|windows" -and
        $_.name -ne $gccAssetName
    } |
    Select-Object -First 1

if (-not $neutAsset) {
    throw @"
Geen Windows-ZIP gevonden in GitHub Release $($release.tag_name).

Publiceer bijvoorbeeld deze asset:
  neut-windows-x64.zip
"@
}

$neutZip = Join-Path $env:TEMP $neutAsset.name

Write-Host "Downloading $($neutAsset.name)..." -ForegroundColor Cyan

Invoke-WebRequest `
    -Uri $neutAsset.browser_download_url `
    -OutFile $neutZip `
    -UseBasicParsing

if (-not (Test-Path $neutZip)) {
    throw "De Neut-ZIP werd niet gedownload."
}

if ((Get-Item $neutZip).Length -lt 1000) {
    throw "De Neut-ZIP is verdacht klein."
}

Write-Host "Extracting Neut..." -ForegroundColor Cyan

Expand-Archive `
    -Path $neutZip `
    -DestinationPath $installDir `
    -Force

Remove-Item $neutZip -Force

$neutExe = Join-Path $installDir "neut.exe"

if (-not (Test-Path $neutExe)) {
    throw @"
neut.exe werd niet gevonden in:

$installDir

Zorg ervoor dat je release-ZIP deze structuur heeft:

neut-windows-x64.zip
└── neut.exe
"@
}

Write-Host "Neut installed in $installDir" -ForegroundColor Green

# ------------------------------------------------------------
# 2. GCC controleren en automatisch installeren
# ------------------------------------------------------------

$systemGcc = Get-Command gcc -ErrorAction SilentlyContinue

$portableGcc = Join-Path $installDir "mingw64\bin\gcc.exe"
$msysGcc = "C:\msys64\ucrt64\bin\gcc.exe"

$hasGcc =
    ($null -ne $systemGcc) -or
    (Test-Path $portableGcc) -or
    (Test-Path $msysGcc)

if ($hasGcc) {
    Write-Host "GCC already installed." -ForegroundColor Green
}
else {
    Write-Host "No GCC compiler found. Downloading portable GCC..." `
        -ForegroundColor Yellow

    $gccAsset = $release.assets |
        Where-Object {
            $_.name -eq $gccAssetName
        } |
        Select-Object -First 1

    if (-not $gccAsset) {
        throw @"
De GCC-asset ontbreekt in GitHub Release $($release.tag_name).

Publiceer deze asset exact met deze naam:

$gccAssetName

De ZIP moet na uitpakken dit bestand bevatten:

mingw64\bin\gcc.exe
"@
    }

    $gccZip = Join-Path $env:TEMP $gccAssetName

    Write-Host "Downloading $gccAssetName..." -ForegroundColor Cyan

    Invoke-WebRequest `
        -Uri $gccAsset.browser_download_url `
        -OutFile $gccZip `
        -UseBasicParsing

    if (-not (Test-Path $gccZip)) {
        throw "De GCC-ZIP werd niet gedownload."
    }

    if ((Get-Item $gccZip).Length -lt 100000) {
        throw "De GCC-ZIP is verdacht klein."
    }

    Write-Host "Extracting portable GCC..." -ForegroundColor Cyan

    Expand-Archive `
        -Path $gccZip `
        -DestinationPath $installDir `
        -Force

    Remove-Item $gccZip -Force

    if (-not (Test-Path $portableGcc)) {
        throw @"
gcc.exe werd niet gevonden na het uitpakken.

Verwachte locatie:

$portableGcc

Zorg ervoor dat je GCC-ZIP deze structuur heeft:

neut-mingw64.zip
└── mingw64
    └── bin
        └── gcc.exe
"@
    }

    Write-Host "Portable GCC installed in $installDir\mingw64" `
        -ForegroundColor Green
}

# ------------------------------------------------------------
# 3. Neut en GCC toevoegen aan User PATH
# ------------------------------------------------------------

Write-Host "Updating user PATH..." -ForegroundColor Cyan

$userPath = [Environment]::GetEnvironmentVariable("Path", "User")

if ([string]::IsNullOrWhiteSpace($userPath)) {
    $pathEntries = @()
}
else {
    $pathEntries = $userPath -split ";" |
        Where-Object {
            -not [string]::IsNullOrWhiteSpace($_)
        }
}

$pathsToAdd = @(
    $installDir
)

$portableGccDir = Join-Path $installDir "mingw64\bin"

if (Test-Path $portableGccDir) {
    $pathsToAdd += $portableGccDir
}

foreach ($pathToAdd in $pathsToAdd) {
    $normalizedPathToAdd = $pathToAdd.TrimEnd("\").ToLowerInvariant()

    $alreadyExists = $pathEntries |
        Where-Object {
            $_.Trim().TrimEnd("\").ToLowerInvariant() -eq $normalizedPathToAdd
        }

    if (-not $alreadyExists) {
        $pathEntries += $pathToAdd
    }
}

$newUserPath = $pathEntries -join ";"

[Environment]::SetEnvironmentVariable(
    "Path",
    $newUserPath,
    "User"
)

# Update ook de huidige PowerShell-sessie.
$currentMachinePath = [Environment]::GetEnvironmentVariable("Path", "Machine")

if ([string]::IsNullOrWhiteSpace($currentMachinePath)) {
    $env:Path = $newUserPath
}
else {
    $env:Path = "$newUserPath;$currentMachinePath"
}

Write-Host "User PATH updated." -ForegroundColor Green

# ------------------------------------------------------------
# 4. VS Code-extensie installeren
# ------------------------------------------------------------

$vscodeExtensionsDir = Join-Path `
    $env:USERPROFILE `
    ".vscode\extensions"

if (Test-Path $vscodeExtensionsDir) {
    Write-Host "Installing Neut VS Code extension..." `
        -ForegroundColor Cyan

    $extensionDir = Join-Path `
        $vscodeExtensionsDir `
        "neut-language-1.0.0"

    $syntaxDir = Join-Path $extensionDir "syntaxes"
    $snippetDir = Join-Path $extensionDir "snippets"

    New-Item `
        -ItemType Directory `
        -Path $extensionDir `
        -Force | Out-Null

    New-Item `
        -ItemType Directory `
        -Path $syntaxDir `
        -Force | Out-Null

    New-Item `
        -ItemType Directory `
        -Path $snippetDir `
        -Force | Out-Null

    $extensionFiles = @(
        @{
            Remote = "package.json"
            Local = "package.json"
        },
        @{
            Remote = "language-configuration.json"
            Local = "language-configuration.json"
        },
        @{
            Remote = "icon.png"
            Local = "icon.png"
        },
        @{
            Remote = "syntaxes/neut.tmLanguage.json"
            Local = "syntaxes/neut.tmLanguage.json"
        },
        @{
            Remote = "snippets/neut.code-snippets"
            Local = "snippets/neut.code-snippets"
        }
    )

    foreach ($file in $extensionFiles) {
        $remoteUrl = "$extensionRoot/$($file.Remote)"
        $localPath = Join-Path $extensionDir $file.Local
        $localDirectory = Split-Path $localPath -Parent

        New-Item `
            -ItemType Directory `
            -Path $localDirectory `
            -Force | Out-Null

        Write-Host "Downloading $($file.Remote)..." `
            -ForegroundColor DarkCyan

        Invoke-WebRequest `
            -Uri $remoteUrl `
            -OutFile $localPath `
            -UseBasicParsing
    }

    if (-not (Test-Path (Join-Path $extensionDir "package.json"))) {
        throw "VS Code package.json werd niet geïnstalleerd."
    }

    Write-Host "VS Code extension installed." -ForegroundColor Green
}
else {
    Write-Host "VS Code not found. Skipping extension installation." `
        -ForegroundColor Yellow
}

# ------------------------------------------------------------
# Klaar
# ------------------------------------------------------------

Write-Host ""
Write-Host "Neut, GCC and VS Code extension installed successfully!" `
    -ForegroundColor Green

Write-Host ""
Write-Host "Open a new terminal and test with:" `
    -ForegroundColor Yellow

Write-Host "  neut --version" -ForegroundColor White
Write-Host "  gcc --version" -ForegroundColor White
