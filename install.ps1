Write-Host "Installing Neut Programming Language..." -ForegroundColor Cyan

$installDir = "$env:LOCALAPPDATA\Neut"
New-Item -ItemType Directory -Path $installDir -Force | Out-Null

# Download the latest release of neut.exe from GitHub
$repo = "thorbendegrave-ux/neut"
$url = "https://github.com"

try {
    Invoke-WebRequest -Uri $url -OutFile "$installDir\neut.exe" -UseBasicParsing
} catch {
    Write-Host "Could not download neut.exe. Make sure a Release is published on GitHub." -ForegroundColor Red
    exit 1
}

# Add Neut to the User PATH permanently
$userPath = [Environment]::GetEnvironmentVariable("Path", "User")
if ($userPath -notlike "*$installDir*") {
    [Environment]::SetEnvironmentVariable("Path", "$userPath;$installDir", "User")
}

Write-Host "Neut installed successfully! Restart your terminal and run: neut hello.neut" -ForegroundColor Green
