# make_disk.ps1
# Combines boot sector + kernel binary into a floppy disk image.
# Usage: powershell -File make_disk.ps1 <boot.bin> <entry.bin> <output.img>

param(
    [Parameter(Mandatory=$true)][string]$BootBin,
    [Parameter(Mandatory=$true)][string]$EntryBin,
    [Parameter(Mandatory=$true)][string]$OutputImg
)

$boot = Get-Content $BootBin -Encoding Byte
$entry = Get-Content $EntryBin -Encoding Byte

# Pad entry to 512-byte sector boundary
$sectors = [math]::Ceiling($entry.Length / 512)
$padded = [byte[]]::new($sectors * 512)
for ($i = 0; $i -lt $entry.Length; $i++) { $padded[$i] = $entry[$i] }

# Build image: boot sector (1 sector) + kernel ($sectors sectors)
$imgSize = 512 + $padded.Length
$img = [byte[]]::new($imgSize)
for ($i = 0; $i -lt $boot.Length; $i++) { $img[$i] = $boot[$i] }
for ($i = 0; $i -lt $padded.Length; $i++) { $img[512 + $i] = $padded[$i] }

[System.IO.File]::WriteAllBytes($OutputImg, $img)
Write-Host "Disk image: $OutputImg ($imgSize bytes, $($sectors + 1) sectors)"
