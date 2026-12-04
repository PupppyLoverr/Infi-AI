# Creates a nexiloopOS test VM on Windows from a downloaded ISO and starts it.
# Uses Hyper-V when it is enabled (Windows Pro/Enterprise), otherwise VirtualBox when installed.
#
#   powershell -ExecutionPolicy Bypass -File new-nexiloop-vm.ps1 -Iso "C:\path\to\nexiloopOS-1.0-debian13-amd64.iso"
#
# Hyper-V needs an elevated (Run as administrator) PowerShell.
param(
    [Parameter(Mandatory = $true)][string]$Iso,
    [string]$Name = "nexiloopOS",
    [int]$MemoryGB = 4,
    [int]$Cpus = 2,
    [int]$DiskGB = 32
)
$ErrorActionPreference = "Stop"
if (-not (Test-Path $Iso)) { throw "ISO not found: $Iso" }
$Iso = (Resolve-Path $Iso).Path
$vmDir = Join-Path $env:USERPROFILE "VMs\$Name"
New-Item -ItemType Directory -Force -Path $vmDir | Out-Null

$hyperV = $false
try { $hyperV = (Get-WindowsOptionalFeature -Online -FeatureName Microsoft-Hyper-V-All).State -eq "Enabled" } catch { }
$vbox = Join-Path $env:ProgramFiles "Oracle\VirtualBox\VBoxManage.exe"

if ($hyperV) {
    if (Get-VM -Name $Name -ErrorAction SilentlyContinue) { throw "A Hyper-V VM named $Name exists; remove it or pass -Name" }
    $switch = (Get-VMSwitch | Where-Object Name -eq "Default Switch" | Select-Object -First 1).Name
    New-VM -Name $Name -Generation 2 -MemoryStartupBytes ($MemoryGB * 1GB) `
        -NewVHDPath (Join-Path $vmDir "$Name.vhdx") -NewVHDSizeBytes ($DiskGB * 1GB) -Path $vmDir | Out-Null
    if ($switch) { Connect-VMNetworkAdapter -VMName $Name -SwitchName $switch }
    Set-VMProcessor -VMName $Name -Count $Cpus
    Set-VMMemory -VMName $Name -DynamicMemoryEnabled $false
    # Debian's shim is signed with the Microsoft UEFI CA, not the Windows one.
    Set-VMFirmware -VMName $Name -EnableSecureBoot On -SecureBootTemplate MicrosoftUEFICertificateAuthority
    $dvd = Add-VMDvdDrive -VMName $Name -Path $Iso -Passthru
    Set-VMFirmware -VMName $Name -FirstBootDevice $dvd
    Start-VM -Name $Name
    vmconnect.exe localhost $Name
    Write-Host "Hyper-V VM '$Name' started from $Iso"
}
elseif (Test-Path $vbox) {
    & $vbox createvm --name $Name --ostype Debian_64 --basefolder (Split-Path $vmDir) --register
    & $vbox modifyvm $Name --memory ($MemoryGB * 1024) --cpus $Cpus --firmware efi `
        --graphicscontroller vmsvga --vram 128 --nic1 nat --audio-enabled on --mouse usbtablet
    $vdi = Join-Path $vmDir "$Name.vdi"
    & $vbox createmedium disk --filename $vdi --size ($DiskGB * 1024)
    & $vbox storagectl $Name --name SATA --add sata --controller IntelAhci
    & $vbox storageattach $Name --storagectl SATA --port 0 --device 0 --type hdd --medium $vdi
    & $vbox storageattach $Name --storagectl SATA --port 1 --device 0 --type dvddrive --medium $Iso
    & $vbox startvm $Name
    Write-Host "VirtualBox VM '$Name' started from $Iso"
}
else {
    throw "Neither Hyper-V nor VirtualBox is available. Enable Hyper-V (Windows Pro) or install VirtualBox, then run this again."
}
