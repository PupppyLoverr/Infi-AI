# Installs the NexiOS image next to this script into the local Android SDK and starts it.
# Needs an Intel or AMD Windows PC with Android Studio.
#
#   powershell -ExecutionPolicy Bypass -File run-nexios.ps1          start NexiOS, keeping your data
#   powershell -ExecutionPolicy Bypass -File run-nexios.ps1 -Wipe    start from a factory reset
param([switch]$Wipe)
$ErrorActionPreference = 'Stop'
$sdk = if ($env:ANDROID_HOME) { $env:ANDROID_HOME } else { "$env:LOCALAPPDATA\Android\Sdk" }
$emulator = "$sdk\emulator\emulator.exe"
if (-not (Test-Path $emulator)) { throw 'Android emulator not found. Install Android Studio, or set ANDROID_HOME.' }
if ($env:PROCESSOR_ARCHITECTURE -ne 'AMD64') { throw 'This image needs an Intel or AMD computer.' }

$source = "$PSScriptRoot\image"
$image = "$sdk\system-images\nexios\default\x86_64"
$sums = "$image\SHA256SUMS"
if (-not (Test-Path $sums) -or (Get-FileHash $sums).Hash -ne (Get-FileHash "$source\SHA256SUMS").Hash) {
    Write-Host 'Checking and installing the NexiOS image...'
    foreach ($line in Get-Content "$source\SHA256SUMS") {
        $hash, $name = $line -split '\s+\*?', 2
        if ((Get-FileHash "$source\$name").Hash -ne $hash) { throw "Damaged file: $name. Unzip it again." }
    }
    New-Item -ItemType Directory -Force $image | Out-Null
    Copy-Item "$source\*" $image -Recurse -Force
}

$avd = if ($env:ANDROID_AVD_HOME) { $env:ANDROID_AVD_HOME } else { "$env:USERPROFILE\.android\avd" }
if (-not (Test-Path "$avd\NexiOS.avd")) {
    New-Item -ItemType Directory -Force "$avd\NexiOS.avd" | Out-Null
    Copy-Item "$PSScriptRoot\config.ini" "$avd\NexiOS.avd\config.ini"
    [IO.File]::WriteAllText("$avd\NexiOS.ini", "avd.ini.encoding=UTF-8`npath=$avd\NexiOS.avd`ntarget=android-36`n")
}
$options = @('-avd', 'NexiOS', '-no-snapshot', '-no-boot-anim', '-gpu', 'auto')
if ($Wipe) { $options += '-wipe-data' }
& $emulator @options
