[CmdletBinding()]
param(
    [ValidateSet('Build', 'Rebuild', 'Clean', 'Upload')]
    [string]$Action = 'Build',
    [string]$Cli = '',
    [string]$Fqbn = 'esp32:esp32:esp32da:PartitionScheme=huge_app',
    [string]$Port = '',
    [ValidateSet('Debug', 'Release')]
    [string]$Configuration = 'Debug'
)

$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$buildPath = Join-Path $root "build\visual-studio\$Configuration"

try
{
    Write-Host "[SmartArduino] $Action | Board: $Fqbn | Configuration: $Configuration"
    Write-Host "[SmartArduino] Output: $buildPath"

    if ($Action -eq 'Clean')
    {
        if (Test-Path -LiteralPath $buildPath)
        {
            Remove-Item -LiteralPath $buildPath -Recurse -Force
        }

        exit 0
    }

    if ($Action -eq 'Upload' -and [string]::IsNullOrWhiteSpace($Port))
    {
        throw 'Upload requires -Port (for example COM3). Set ArduinoPort in visual-studio.local.props when using MSBuild.'
    }

    if ([string]::IsNullOrWhiteSpace($Cli))
    {
        $command = Get-Command arduino-cli.exe -ErrorAction SilentlyContinue
        if ($command)
        {
            $Cli = $command.Source
        }
        else
        {
            $candidates = @(
                "$env:LOCALAPPDATA\Programs\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe",
                "$env:ProgramFiles\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe",
                "${env:ProgramFiles(x86)}\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe"
            )
            $Cli = $candidates | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
        }
    }

    if ([string]::IsNullOrWhiteSpace($Cli))
    {
        throw 'Arduino CLI not found. Install it on PATH or set ArduinoCli in visual-studio.local.props.'
    }

    Write-Host "[SmartArduino] CLI: $Cli"
    Write-Host '[SmartArduino] Compiling (library discovery can take several minutes on a first build)...'

    # Always compile before upload, so a failed build cannot flash stale firmware.
    # Verbose output keeps library discovery and compiler activity visible in Visual Studio.
    $cliArguments = @('compile', '--verbose', '--fqbn', $Fqbn, '--build-path', $buildPath)
    if ($Action -eq 'Rebuild')
    {
        $cliArguments += '--clean'
    }

    $cliArguments += $root
    & $Cli @cliArguments
    if ($LASTEXITCODE -ne 0)
    {
        exit $LASTEXITCODE
    }

    if ($Action -eq 'Upload')
    {
        & $Cli upload --fqbn $Fqbn --port $Port --input-dir $buildPath $root
        exit $LASTEXITCODE
    }
}
catch
{
    Write-Error $_ -ErrorAction Continue
    exit 1
}

exit 0
