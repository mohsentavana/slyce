<#
    SLYCE / build.ps1
    Installs the toolchain if missing, compiles, and optionally flashes.
    All build scratch goes next to the project, never to C:\.

    .\build.ps1                 build + flash + open the console
    .\build.ps1 -BuildOnly
    .\build.ps1 -Merged         also produce release\slyce-1.0-merged.bin
#>
param(
    [string] $Port = "COM7",
    [switch] $BuildOnly,
    [switch] $Monitor,
    [switch] $Merged,
    [switch] $Clean
)

$ErrorActionPreference = "Stop"
$root  = Split-Path -Parent $MyInvocation.MyCommand.Path
$repo  = Split-Path -Parent $root
$tools = Join-Path $repo "tools"
$cli   = Join-Path $tools "arduino-cli.exe"
$dist  = Join-Path $root "dist"
$work  = Join-Path $repo ".tmp"
$fqbn  = "esp32:esp32:esp32:PartitionScheme=default,FlashFreq=80,FlashMode=dio,CPUFreq=240,UploadSpeed=921600"
$core  = "esp32:esp32@2.0.17"

function Step($m) { Write-Host "==> $m" -ForegroundColor Cyan }

New-Item -ItemType Directory -Force $tools | Out-Null
New-Item -ItemType Directory -Force $work  | Out-Null
$env:TEMP = $work
$env:TMP  = $work

if (-not (Test-Path $cli)) {
    Step "downloading arduino-cli"
    Invoke-WebRequest "https://downloads.arduino.cc/arduino-cli/arduino-cli_latest_Windows_64bit.zip" -OutFile (Join-Path $tools "acli.zip")
    Expand-Archive (Join-Path $tools "acli.zip") -DestinationPath $tools -Force
}

$cfg = & $cli config dump 2>$null | Out-String
if ($cfg -notmatch "package_esp32_index") {
    Step "configuring arduino-cli"
    & $cli config init --overwrite | Out-Null
    & $cli config set board_manager.additional_urls https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json | Out-Null
    & $cli config set directories.data      (Join-Path $repo ".arduino15") | Out-Null
    & $cli config set directories.downloads (Join-Path $repo ".arduino15\staging") | Out-Null
    & $cli config set directories.user      (Join-Path $repo ".arduino-user") | Out-Null
}

if (((& $cli core list 2>$null) -join "`n") -notmatch "2\.0\.17") {
    Step "installing $core (one time, ~700 MB)"
    & $cli core update-index
    & $cli core install $core
}

if (((& $cli lib list 2>$null) -join "`n") -notmatch "U8g2") {
    Step "installing U8g2"
    & $cli lib install "U8g2"
}

if ($Clean -and (Test-Path $dist)) { Remove-Item -Recurse -Force $dist }

Step "compiling"
& $cli compile --fqbn $fqbn --build-path (Join-Path $work "build") --output-dir $dist $root
if ($LASTEXITCODE -ne 0) { throw "compile failed" }

$bin = Join-Path $dist "wifi-audit.ino.bin"
Write-Host ("    {0} ({1:N1} KB of 1280 KB)" -f $bin, ((Get-Item $bin).Length / 1KB))

if ($Merged) {
    Step "building a single flash image"
    New-Item -ItemType Directory -Force (Join-Path $root "release") | Out-Null
    $boot  = Join-Path $dist "wifi-audit.ino.bootloader.bin"
    $part  = Join-Path $dist "wifi-audit.ino.partitions.bin"
    $app0  = Join-Path $repo ".arduino15\packages\esp32\hardware\esp32\2.0.17\tools\partitions\boot_app0.bin"
    $out   = Join-Path $root "release\slyce-1.0-merged.bin"
    python -m esptool --chip esp32 merge-bin -o $out --flash-mode dio --flash-freq 80m --flash-size 4MB `
        0x1000 $boot 0x8000 $part 0xe000 $app0 0x10000 $bin
    if ($LASTEXITCODE -ne 0) { throw "merge failed" }
    Write-Host ("    {0} ({1:N0} KB)" -f $out, ((Get-Item $out).Length / 1KB))
}

if ($BuildOnly) { Step "done"; exit 0 }

Step "flashing $Port"
& $cli upload -p $Port --fqbn $fqbn --input-dir $dist
if ($LASTEXITCODE -ne 0) { throw "upload failed" }

Step "done"
if ($Monitor) { & $cli monitor -p $Port -c baudrate=115200 }


