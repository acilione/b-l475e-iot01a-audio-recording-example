<#
.SYNOPSIS
Build, program and record using a named audio profile with optional overrides.
.EXAMPLE
.\tools\try_profile.ps1 -Profile Boost -SampleRate 24000 -Gain 6 -HighPassHz 40
.EXAMPLE
.\tools\try_profile.ps1 -Profile Boost -Gain 2 -ShowSettings
.EXAMPLE
.\tools\try_profile.ps1 -Profile Wideband -BuildOnly
#>
param(
    [ValidateSet('Baseline', 'Wideband', 'Boost', 'HighGain')]
    [string]$Profile = 'Boost',
    [ValidateSet(16000, 24000, 32000)]
    [int]$SampleRate,
    [ValidateRange(1, 32)]
    [int]$Gain,
    [ValidateRange(0, 200)]
    [int]$HighPassHz,
    [switch]$ShowSettings,
    [switch]$BuildOnly,
    [string]$Port = 'COM5',
    [ValidatePattern('^[A-Za-z]:$')]
    [string]$BoardDrive = 'D:'
)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path $PSScriptRoot -Parent
Push-Location $projectRoot
try {
    # Preset values are the single source of defaults for both launch helpers.
    $presets = Get-Content -LiteralPath (Join-Path $projectRoot 'CMakePresets.json') -Raw | ConvertFrom-Json
    $preset = $presets.configurePresets | Where-Object { $_.name -eq $Profile }
    $Profile = $preset.name
    if (-not $PSBoundParameters.ContainsKey('SampleRate')) { $SampleRate = [int]$preset.cacheVariables.AUDIO_RATE }
    if (-not $PSBoundParameters.ContainsKey('Gain')) { $Gain = [int]$preset.cacheVariables.AUDIO_GAIN }
    if (-not $PSBoundParameters.ContainsKey('HighPassHz')) { $HighPassHz = [int]$preset.cacheVariables.AUDIO_HIGHPASS_HZ }
    $gainDb = (20 * [Math]::Log10($Gain)).ToString('F1', [Globalization.CultureInfo]::InvariantCulture)
    $output = "recordings/$Profile-${SampleRate}Hz-g$Gain-hp$HighPassHz"
    $summary = "Profile: $Profile | Sample rate: $SampleRate Hz | Digital gain: ${Gain}x (+$gainDb dB) | High-pass cutoff: $HighPassHz Hz (0 = disabled) | Mono PCM16"
    Write-Host $summary
    Write-Host "Build: build/$Profile | Recordings: $output"
    if ($ShowSettings) { return }
    $python = Join-Path $projectRoot '.venv\Scripts\python.exe'
    if (-not $BuildOnly) {
        if (-not (Test-Path -LiteralPath $python)) {
            throw 'Create the Windows .venv and install tools/requirements.txt first.'
        }
        # Probe before programming so a running receiver cannot silently use old settings.
        & $python -c 'import serial, sys; serial.Serial(sys.argv[1], 1000000, timeout=0.1).close()' $Port
        if ($LASTEXITCODE -ne 0) { throw 'Close the existing receiver/serial monitor before switching profiles.' }
        $volume = Get-Volume -DriveLetter $BoardDrive.Substring(0, 1)
        if ($volume.FileSystemLabel -ne 'DIS_L4IOT') {
            throw "$BoardDrive is not the DIS_L4IOT board programming drive."
        }
    }
    if ($projectRoot -match '^\\\\(?:wsl\.localhost|wsl\$)\\([^\\]+)\\(.*)$') {
        $distribution = $Matches[1]
        $linuxRoot = '/' + $Matches[2].Replace('\', '/')
        & wsl.exe -d $distribution --cd $linuxRoot -- bash tools/build.sh $Profile --rate $SampleRate --gain $Gain --highpass $HighPassHz
        if ($LASTEXITCODE -ne 0) { throw 'Firmware build failed.' }
    } else {
        & cmake --preset $Profile "-DAUDIO_RATE=$SampleRate" "-DAUDIO_GAIN=$Gain" "-DAUDIO_HIGHPASS_HZ=$HighPassHz"
        if ($LASTEXITCODE -ne 0) { throw 'CMake configuration failed.' }
        & cmake --build --preset $Profile
        if ($LASTEXITCODE -ne 0) { throw 'Firmware build failed.' }
    }
    if ($BuildOnly) { return }
    Copy-Item -LiteralPath "build\$Profile\microphone_prototype_1.hex" -Destination "$BoardDrive\microphone_prototype_1.hex"
    Start-Sleep -Seconds 3
    if (Test-Path -LiteralPath "$BoardDrive\FAIL.TXT") {
        throw (Get-Content -LiteralPath "$BoardDrive\FAIL.TXT" -Raw)
    }
    if (-not (Test-Path -LiteralPath "$BoardDrive\DETAILS.TXT")) {
        throw 'Board disconnected after programming; reconnect before starting the receiver.'
    }
    Write-Host 'Firmware copied; no programming error reported.'
    Write-Host $summary
    New-Item -ItemType Directory -Path $output -Force | Out-Null
    Copy-Item -LiteralPath "build/$Profile/audio-settings.json" -Destination "$output/audio-settings.json"
    $stopFile = Join-Path $projectRoot 'build\runtime\receiver.stop'
    New-Item -ItemType Directory -Path (Split-Path $stopFile -Parent) -Force | Out-Null
    if (Test-Path -LiteralPath $stopFile) { Remove-Item -LiteralPath $stopFile }
    & $python -u tools/receive_audio.py --port $Port --output $output --stop-file $stopFile
    if ($LASTEXITCODE -ne 0) { throw 'Receiver exited with an error.' }
} finally {
    Pop-Location
}
