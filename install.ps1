$ErrorActionPreference = "Stop"

Write-Host "Installing Neut Programming Language..." -ForegroundColor Cyan

$installDir = "$env:LOCALAPPDATA\Neut"
New-Item -ItemType Directory -Path $installDir -Force | Out-Null

# Bouw de volledige GitHub URL's zonder dat ze worden vervormd
$p = [char]46
$repo = "thorbendegrave-ux/neut"
$ghHost = "https://github" + $p + "com"
$rawHost = "https://raw" + $p + "githubusercontent" + $p + "com"

# 1. Download neut.exe + ingebouwde Raylib 3D SDK
$zipUrl = "$ghHost/$repo/releases/latest/download/neut.zip"
$zipPath = "$installDir\neut.zip"

Invoke-WebRequest -Uri $zipUrl -OutFile $zipPath -UseBasicParsing
Expand-Archive -Path $zipPath -DestinationPath $installDir -Force
Remove-Item $zipPath -Force

# 2. Installeer automatisch een lichtgewicht GCC-compiler als die nog niet op de pc staat
$hasGcc = (Get-Command gcc -ErrorAction SilentlyContinue) -or (Test-Path "$installDir\mingw64\bin\gcc.exe") -or (Test-Path "C:\msys64\ucrt64\bin\gcc.exe")
if (-not $hasGcc) {
    Write-Host "No C compiler found. Downloading portable GCC compiler (one-time setup)..." -ForegroundColor Yellow
    $gccUrl = "$ghHost/$repo/releases/latest/download/neut-mingw64.zip"
    $gccZip = "$env:TEMP\neut-mingw64.zip"
    Invoke-WebRequest -Uri $gccUrl -OutFile $gccZip -UseBasicParsing
    Expand-Archive -Path $gccZip -DestinationPath $installDir -Force
    Remove-Item $gccZip -Force
    Write-Host "Portable GCC installed in $installDir\mingw64!" -ForegroundColor Green
}

# 3. Voeg Neut (en eventuele portable GCC) toe aan Windows PATH
$userPath = [Environment]::GetEnvironmentVariable("Path", "User")
if ($userPath -notlike "*$installDir*") {
    $userPath = "$userPath;$installDir"
}
if ((Test-Path "$installDir\mingw64\bin") -and ($userPath -notlike "*$installDir\mingw64\bin*")) {
    $userPath = "$userPath;$installDir\mingw64\bin"
}
[Environment]::SetEnvironmentVariable("Path", $userPath, "User")

# 4. Installeer automatisch de VS Code extensie vanuit de map 'vscode-neut'
if (Test-Path "$env:USERPROFILE\.vscode\extensions") {
    Write-Host "Installing Neut VS Code extension..." -ForegroundColor Cyan
    $extDir = "$env:USERPROFILE\.vscode\extensions\neut-language-1.0.0"
    New-Item -ItemType Directory -Path "$extDir\syntaxes", "$extDir\snippets" -Force | Out-Null
    
    $baseUrl = "$rawHost/$repo/main/vscode-neut"
    
    Invoke-WebRequest "$baseUrl/package.json" -OutFile "$extDir\package.json" -UseBasicParsing
    Invoke-WebRequest "$baseUrl/language-configuration.json" -OutFile "$extDir\language-configuration.json" -UseBasicParsing
    Invoke-WebRequest "$baseUrl/icon.png" -OutFile "$extDir\icon.png" -UseBasicParsing
    Invoke-WebRequest "$baseUrl/syntaxes/neut.tmLanguage.json" -OutFile "$extDir\syntaxes\neut.tmLanguage.json" -UseBasicParsing
    Invoke-WebRequest "$baseUrl/snippets/neut.code-snippets" -OutFile "$extDir\snippets\neut.code-snippets" -UseBasicParsing
}

Write-Host "Neut + Compiler + 3D Engines + VS Code Extension installed successfully!" -ForegroundColor Green
Write-Host "Restart your terminal/VS Code and run: neut yourfile.neut" -ForegroundColor Yellow