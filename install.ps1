Write-Host "Installing Neut Programming Language..." -ForegroundColor Cyan

$installDir = "$env:LOCALAPPDATA\Neut"
New-Item -ItemType Directory -Path $installDir -Force | Out-Null

# 1. Download neut.exe + ingebouwde Raylib 3D SDK
$zipUrl = "https://github.com"
$zipPath = "$installDir\neut.zip"
Invoke-WebRequest -Uri $zipUrl -OutFile $zipPath -UseBasicParsing
Expand-Archive -Path $zipPath -DestinationPath $installDir -Force
Remove-Item $zipPath -Force

# 2. Voeg Neut toe aan Windows PATH
$userPath = [Environment]::GetEnvironmentVariable("Path", "User")
if ($userPath -notlike "*$installDir*") {
    [Environment]::SetEnvironmentVariable("Path", "$userPath;$installDir", "User")
}

# 3. Installeer automatisch de VS Code extensie (met syntax kleuren, snippets & icon)
if (Test-Path "$env:USERPROFILE\.vscode\extensions") {
    Write-Host "Installing Neut VS Code extension..." -ForegroundColor Cyan
    $extDir = "$env:USERPROFILE\.vscode\extensions\neut-language-1.0.0"
    New-Item -ItemType Directory -Path "$extDir\syntaxes", "$extDir\snippets" -Force | Out-Null
    $baseUrl = "https://githubusercontent.com"
    Invoke-WebRequest "$baseUrl/package.json" -OutFile "$extDir\package.json" -UseBasicParsing
    Invoke-WebRequest "$baseUrl/language-configuration.json" -OutFile "$extDir\language-configuration.json" -UseBasicParsing
    Invoke-WebRequest "$baseUrl/icon.png" -OutFile "$extDir\icon.png" -UseBasicParsing
    Invoke-WebRequest "$baseUrl/syntaxes/neut.tmLanguage.json" -OutFile "$extDir\syntaxes\neut.tmLanguage.json" -UseBasicParsing
    Invoke-WebRequest "$baseUrl/snippets/neut.code-snippets" -OutFile "$extDir\snippets\neut.code-snippets" -UseBasicParsing
}

Write-Host "Neut + 3D Engine + VS Code Extension installed successfully!" -ForegroundColor Green
Write-Host "Restart your terminal/VS Code and run: neut yourfile.neut" -ForegroundColor Yellow