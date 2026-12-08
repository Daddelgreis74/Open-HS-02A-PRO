$ErrorActionPreference = 'Stop'

$ArmBin = 'C:\Users\dadde\AppData\Local\Programs\arm-gnu-toolchain\bin'
$Gcc     = if (Test-Path "$ArmBin\arm-none-eabi-gcc.exe")     { "$ArmBin\arm-none-eabi-gcc.exe" }     else { 'arm-none-eabi-gcc' }
$Objcopy = if (Test-Path "$ArmBin\arm-none-eabi-objcopy.exe") { "$ArmBin\arm-none-eabi-objcopy.exe" } else { 'arm-none-eabi-objcopy' }
$Size    = if (Test-Path "$ArmBin\arm-none-eabi-size.exe")    { "$ArmBin\arm-none-eabi-size.exe" }    else { 'arm-none-eabi-size' }

$Root = $PSScriptRoot
$BuildDir = Join-Path $Root 'build'
New-Item -ItemType Directory -Force -Path $BuildDir | Out-Null

$CFlags = @(
    '-mcpu=cortex-m4',
    '-mthumb',
    '-mfpu=fpv4-sp-d16',
    '-mfloat-abi=hard',
    '-Os',
    '-Wall',
    '-Wextra',
    '-ffreestanding',
    '-ffunction-sections',
    '-fdata-sections',
    "-I$(Join-Path $Root 'include')"
)

$Sources = @(
    (Join-Path $Root 'src\startup.c'),
    (Join-Path $Root 'src\st7735s.c'),
    (Join-Path $Root 'src\imu.c'),
    (Join-Path $Root 'src\adc.c'),
    (Join-Path $Root 'src\hardware.c'),
    (Join-Path $Root 'src\flash_cfg.c'),
    (Join-Path $Root 'src\ui.c'),
    (Join-Path $Root 'src\main.c')
)

$Objs = @()
foreach ($src in $Sources) {
    $obj = Join-Path $BuildDir (([IO.Path]::GetFileNameWithoutExtension($src)) + '.o')
    & $Gcc @CFlags -c $src -o $obj
    if ($LASTEXITCODE -ne 0) { throw "Compile failed: $src" }
    $Objs += $obj
}

$Elf = Join-Path $BuildDir 'hs02a_custom.elf'
$RawBin = Join-Path $BuildDir 'hs02a_custom.bin'
$PackedBin = Join-Path $BuildDir 'APP_HS_02A_CUSTOM.bin'
$LdScript = Join-Path $Root 'linker\n32g43x_app.ld'

& $Gcc @CFlags -nostdlib '-Wl,--gc-sections' "-T$LdScript" @Objs -o $Elf
if ($LASTEXITCODE -ne 0) { throw 'Link failed' }

& $Objcopy -O binary $Elf $RawBin
if ($LASTEXITCODE -ne 0) { throw 'Objcopy failed' }

& $Size $Elf
node (Join-Path $Root 'tools\pack_firmware.js') $RawBin $PackedBin
if ($LASTEXITCODE -ne 0) { throw 'Packer failed' }

node (Join-Path $Root 'tools\render_screenshots.js')
if ($LASTEXITCODE -ne 0) { throw 'Screenshot renderer failed' }
