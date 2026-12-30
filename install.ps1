$ErrorActionPreference = "Stop"

Write-Host "Installing Neut Programming Language..." -ForegroundColor Cyan

$repo = "thorbendegrave-ux/neut"
$installDir = Join-Path $env:LOCALAPPDATA "Neut"

New-Item -ItemType Directory -Path $installDir -Force | Out-Null

# ------------------------------------------------------------
# 1. Download de nieuwste Neut Windows-release
# ------------------------------------------------------------

Write-Host "Finding latest Neut release..." -ForegroundColor Cyan

$release = Invoke-RestMethod `
    -Uri "https://api.github.com/repos/$repo/releases/latest" `
    -Headers @{
        "User-Agent" = "Neut-Installer"
    }

$neutAsset = $release.assets |
    Where-Object {
        $_.name -match "\.zip$" -and
        $_.name -match "win|windows"
    } |
    Select-Object -First 1

if (-not $neutAsset) {
    throw "Geen Windows-ZIP gevonden in release $($release.tag_name). Publiceer bijvoorbeeld neut-windows-x64.zip als Release asset."
}

$zipPath = Join-Path $env:TEMP $neutAsset.name

Write-Host "Downloading $($neutAsset.name)..." -ForegroundColor Cyan

Invoke-WebRequest `
    -Uri $neutAsset.browser_download_url `
    -OutFile $zipPath `
    -UseBasicParsing

if (-not (Test-Path $zipPath)) {
    throw "Neut-ZIP werd niet gedownload."
}

if ((Get-Item $zipPath).Length -lt 1000) {
    throw "De gedownloade Neut-ZIP is verdacht klein."
}

Expand-Archive `
    -Path $zipPath `
    -DestinationPath $installDir `
    -Force

Remove-Item $zipPath -Force

if (-not (Test-Path (Join-Path $installDir "neut.exe"))) {
    throw "neut.exe werd niet gevonden in $installDir. Controleer de inhoud van je release-ZIP."
}

# ------------------------------------------------------------
# 2. Controleer GCC
# ------------------------------------------------------------

$hasGcc =
    $null -ne (Get-Command gcc -ErrorAction SilentlyContinue) -or
    (Test-Path (Join-Path $installDir "mingw64\bin\gcc.exe")) -or
    (Test-Path "C:\msys64\ucrt64\bin\gcc.exe")

if ($hasGcc) {
    Write-Host "GCC found." -ForegroundColor Green
}
else {
    Write-Warning "No GCC compiler was found."
    Write-Warning "Install GCC separately, or add a verified GCC ZIP as a GitHub Release asset."
}

# ------------------------------------------------------------
# 3. Voeg Neut en portable GCC toe aan User PATH
# ------------------------------------------------------------

$userPath = [Environment]::GetEnvironmentVariable("Path", "User")

if ([string]::IsNullOrWhiteSpace($userPath)) {
    $userPath = ""
}

$pathEntries = $userPath -split ";" |
    Where-Object { -not [string]::IsNullOrWhiteSpace($_) }

$pathsToAdd = @(
    $installDir
)

$portableGccPath = Join-Path $installDir "mingw64\bin"

if (Test-Path $portableGccPath) {
    $pathsToAdd += $portableGccPath
}

foreach ($pathToAdd in $pathsToAdd) {
    $alreadyExists = $pathEntries |
        Where-Object { $_.TrimEnd("\") -ieq $pathToAdd.TrimEnd("\") }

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

# ------------------------------------------------------------
# 4. Installeer de VS Code-extensie
# ------------------------------------------------------------

$vscodeExtensionsDir = Join-Path $env:USERPROFILE ".vscode\extensions"

if (Test-Path $vscodeExtensionsDir) {
    Write-Host "Installing Neut VS Code extension..." -ForegroundColor Cyan

    $extDir = Join-Path `
        $vscodeExtensionsDir `
        "neut-language-1.0.0"

    New-Item `
        -ItemType Directory `
        -Path $extDir `
        -Force | Out-Null

    New-Item `
        -ItemType Directory `
        -Path (Join-Path $extDir "syntaxes") `
        -Force | Out-Null

    New-Item `
        -ItemType Directory `
        -Path (Join-Path $extDir "snippets") `
        -Force | Out-Null

    # Pas "vscode-neut" aan als je extensiebestanden ergens anders staan.
    $extensionRoot = "https://raw.githubusercontent.com/$repo/main/vscode-neut"

    $extensionFiles = @{
        "package.json" = "package.json"
        "language-configuration.json" = "language-configuration.json"
        "icon.png" = "icon.png"
        "syntaxes/neut.tmLanguage.json" = "syntaxes/neut.tmLanguage.json"
        "snippets/neut.code-snippets" = "snippets/neut.code-snippets"
    }

    foreach ($file in $extensionFiles.GetEnumerator()) {
        $remotePath = "$extensionRoot/$($file.Key)"
        $localPath = Join-Path $extDir $file.Value
        $localDirectory = Split-Path $localPath -Parent

        New-Item `
            -ItemType Directory `
            -Path $localDirectory `
            -Force | Out-Null

        Write-Host "Downloading $($file.Key)..."

        Invoke-WebRequest `
            -Uri $remotePath `
            -OutFile $localPath `
            -UseBasicParsing
    }
}
else {
    Write-Host "VS Code extensions directory not found; skipping VS Code extension." `
        -ForegroundColor Yellow
}

Write-Host ""
Write-Host "Neut installed successfully!" -ForegroundColor Green
Write-Host "Restart your terminal and run: neut yourfile.neut" -ForegroundColor Yellow
