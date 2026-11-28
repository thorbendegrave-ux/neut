Write-Host "Installing Neut Programming Language..." -ForegroundColor Cyan

$installDir = "$env:LOCALAPPDATA\Neut"
New-Item -ItemType Directory -Path $installDir -Force | Out-Null

$user = "thorbendegrave-ux"
$url = "https://" + "://github.com" + $user + "/neut/releases/latest/download/neut.zip"
$zipPath = "$env:TEMP\neut.zip"

try {
    Invoke-WebRequest -Uri $url -OutFile $zipPath -UseBasicParsing
    Expand-Archive -Path $zipPath -DestinationPath $installDir -Force
    Remove-Item $zipPath -Force
} catch {
    Write-Host "Could not download neut.zip. Make sure v1.0.0 is published on GitHub." -ForegroundColor Red
    exit 1
}

$userPath = [Environment]::GetEnvironmentVariable("Path", "User")
if ($userPath -notlike "*$installDir*") {
    [Environment]::SetEnvironmentVariable("Path", "$userPath;$installDir", "User")
}

Write-Host "Neut installed successfully! Restart your terminal and run: neut hello.neut" -ForegroundColor Green