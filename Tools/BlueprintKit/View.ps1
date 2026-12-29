# Obtain a real frame from each standalone sample map. Use a disposable probe or extracted starter.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Work,
    [Parameter(Mandatory)][string]$Root,
    [string]$Engine=$env:UE59_ENGINE,
    [ValidateSet('PE_Open','PE_Closed','PE_Leak','PE_Sealed','SW_Lit','SW_Cover','SW_Crouch','SW_Wall','SW_Dark','SW_Turn')]
    [string[]]$Levels=@('PE_Open','PE_Sealed','SW_Cover','SW_Crouch'),
    [switch]$Export
)
$ErrorActionPreference='Stop'
if(!$Engine){
    $Engine = @("$HOME\Epic Games\UE_5.9\Engine","$env:ProgramFiles\Epic Games\UE_5.9\Engine") |
        Where-Object {Test-Path -LiteralPath "$_\Binaries\Win64\UnrealEditor-Cmd.exe"} | Select-Object -First 1
}
$Work=[IO.Path]::GetFullPath($Work)
$Root=[IO.Path]::GetFullPath($Root)
$Dest=Join-Path "$Work\KitFrames" ([guid]::NewGuid().ToString('N').Substring(0,10))
New-Item -ItemType Directory -Force -Path $Dest,"$Work\Temp","$Work\DDC" | Out-Null
$env:TEMP="$Work\Temp"
$env:TMP=$env:TEMP
[Environment]::SetEnvironmentVariable('UE-LocalDataCachePath',"$Work\DDC")
$env:UE_LocalDataCachePath="$Work\DDC"
$Editor="$Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$Common=@('-DDC=(Local)',"-LocalDataCachePath=$Work\DDC",'-NoZenAutoLaunch','-NoLiveCoding','-NoSplash','-NoAnalytics','-NoCrashDialog','-NoP4','-NoSteam','-NoEpicPortal','-NoSaveLayout','-NoScreenMessages','-NoVSync','-nosound','-unattended','-nopause','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False','-ini:Engine:[DevOptions.Shaders]:bAllowAsynchronousShaderCompiling=False','-ini:Engine:[DevOptions.Shaders]:NumUnusedShaderCompilingThreads=19','-ini:Engine:[DevOptions.Shaders]:PercentageUnusedShaderCompilingThreads=79')
Write-Host "Kit frames $Dest"
foreach($Level in $Levels){
    $Module=if($Level.StartsWith('PE_')){'PortEcho'}else{'ShadeWatch'}
    $Project="$Root\$Module\Try$Module.uproject"
    $Log="$Dest\$Level.log"
    $Png="$Dest\$Level.png"
    if(!(Test-Path -LiteralPath $Project)){throw "Missing $Project"}
    $Cmd='-ExecCmds=r.HighResScreenshotDelay 90,HighResShot 1280x720'
    & $Editor $Project "/Game/HushExamples/Maps/$Level" -game @Common -RenderOffscreen -d3d11 -windowed -ForceRes -ResX=1280 -ResY=720 -benchmark -fps=60 -benchmarkseconds=3 "-abslog=$Log" $Cmd | Out-Null
    $Code=$LASTEXITCODE
    $Record=Select-String -LiteralPath $Log -Pattern 'High resolution screenshot saved as (.+\.png)' | Select-Object -Last 1
    if($Record){
        $Actual=[IO.Path]::GetFullPath($Record.Matches[0].Groups[1].Value)
        $Expected=[IO.Path]::GetFullPath("$Root\$Module\Saved\Screenshots\")
        if(!$Actual.StartsWith($Expected,[StringComparison]::OrdinalIgnoreCase)){throw 'Unexpected screenshot directory'}
        Copy-Item -LiteralPath $Actual -Destination $Png
    }
    if($Code -or !(Test-Path -LiteralPath $Png) -or (Get-Item -LiteralPath $Png).Length -lt 5000){
        throw "Missing output for $Level. Inspect $Log"
    }
    if(Select-String -LiteralPath $Log -Pattern ': Error:|Ensure condition failed|LogScript: Warning:|LogBlueprint: Warning:' -Quiet){throw "Inspect $Log"}
    Write-Host "HUSH_KIT_FRAME $Png"
}
if($Export){
    $Target=Join-Path (Split-Path -Parent (Split-Path -Parent $PSScriptRoot)) 'Examples\Frames'
    New-Item -ItemType Directory -Path $Target -Force | Out-Null
    Get-ChildItem -LiteralPath $Dest -File -Filter '*.png' | Copy-Item -Destination $Target -Force
}
$Dest | Set-Content -LiteralPath "$Work\LastKitFrames.txt" -Encoding utf8
