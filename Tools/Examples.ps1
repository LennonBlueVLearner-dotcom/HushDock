# Rebuild the optional assets in a separate Editor project. The game and plugins do not require DockKit.
[CmdletBinding()]
param(
    [ValidateSet('Build','Generate','Probe','All')][string]$Mode='All',
    [string]$Engine=$env:UE59_ENGINE,
    [string]$Work=$env:HUSHDOCK_WORK,
    [string]$SDK=$env:UE_SDKS_ROOT,
    [ValidateRange(1,64)][int]$Cores=3
)
$ErrorActionPreference='Stop'
$Source=Split-Path -Parent $PSScriptRoot
$Kit="$PSScriptRoot\BlueprintKit"
if(!$Work){$Work=Join-Path $Source '.work\Unreal'}
$Work=[IO.Path]::GetFullPath($Work)
$Lab="$Work\KitLab"
$Project="$Lab\DockKit.uproject"
if(!$Engine){
    $Engine=@("$HOME\Epic Games\UE_5.9\Engine","$env:ProgramFiles\Epic Games\UE_5.9\Engine") |
        Where-Object {Test-Path -LiteralPath "$_\Binaries\Win64\UnrealEditor-Cmd.exe"} |
        Select-Object -First 1
}
if(!$Engine){throw 'Use -Engine <UE_5.9\Engine>'}
if($SDK){$env:UE_SDKS_ROOT=$SDK}
New-Item -ItemType Directory -Force -Path "$Lab\Content","$Lab\Config","$Work\DDC","$Work\Temp" | Out-Null
$env:TEMP="$Work\Temp"
$env:TMP=$env:TEMP
[Environment]::SetEnvironmentVariable('UE-LocalDataCachePath',"$Work\DDC")
$env:UE_LocalDataCachePath="$Work\DDC"
$Editor="$Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$Common=@('-DDC=(Local)',"-LocalDataCachePath=$Work\DDC",'-NoZenAutoLaunch','-NoLiveCoding','-NoSplash','-NoAnalytics','-NoCrashDialog','-NoP4','-NoSteam','-NoEpicPortal','-NoSaveLayout','-NullRHI','-nosound','-unattended','-nopause','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False')
$Samples=[ordered]@{PortEcho='BP_PortEchoDoor'; ShadeWatch='BP_ShadeWatchPost'}
if($Mode -in 'Build','All'){
    if($Lab -eq $Kit){throw 'Use a separate workspace'}
    foreach($Pair in @(
        @{src="$Kit\Source"; dest="$Lab\Source"},
        @{src="$Source\Plugins\PortEcho"; dest="$Lab\Plugins\PortEcho"},
        @{src="$Source\Plugins\ShadeWatch"; dest="$Lab\Plugins\ShadeWatch"}
    )){
        & robocopy $Pair.src $Pair.dest /E /XD Binaries Intermediate Saved __pycache__ /R:1 /W:1 /NFL /NDL /NJH /NJS /NP | Out-Null
        if($LASTEXITCODE -ge 8){throw "Copy failed for $($Pair.src)"}
    }
    if(!(Test-Path -LiteralPath $Project) -or (Get-FileHash -LiteralPath $Project).Hash -ne (Get-FileHash -LiteralPath "$Kit\DockKit.uproject").Hash){
        Copy-Item -LiteralPath "$Kit\DockKit.uproject" -Destination $Project -Force
    }
    & "$Engine\Build\BatchFiles\Build.bat" DockKitEditor Win64 Development "-Project=$Project" "-Log=$Work\KitBuild.log" -NoHotReload -WaitMutex -NoUBA -NoUBALocal -NoXGE "-MaxParallelActions=$Cores" -NoPCH -NoSharedPCH -DisableUnity
    if($LASTEXITCODE){throw "Check $Work\KitBuild.log"}
}
if($Mode -in 'Generate','All'){
    $Run=Join-Path "$Work\KitOutput" ([guid]::NewGuid().ToString('N').Substring(0,10))
    $Dest="$Run\Content\HushExamples"
    if(Test-Path -LiteralPath $Run){throw 'Select an empty output directory'}
    New-Item -ItemType Directory -Path $Dest -Force | Out-Null
    $Log="$Work\Kit.log"
    & $Editor $Project @Common -run=DockSamples "-abslog=$Log" "-DockFolder=$Dest"
    $Result=$LASTEXITCODE
    Select-String -LiteralPath $Log -SimpleMatch 'KIT_' | ForEach-Object {$_.Line}
    if($Result -or !(Select-String -LiteralPath $Log -SimpleMatch 'KIT_ASSETS_OK' -Quiet)){throw "Check $Log"}
    foreach($BP in $Samples.Values){
        if(!(Test-Path -LiteralPath "$Dest\$BP.uasset") -or !(Select-String -LiteralPath $Log -SimpleMatch "KIT_COMPILE $BP errors=0 warnings=0" -Quiet)){
            throw "Invalid sample $BP"
        }
    }
    $Run | Set-Content -LiteralPath "$Work\LastKit.txt" -Encoding utf8
    Write-Host "New sample assets for inspection at $Dest"
}
if($Mode -in 'Probe','All'){
    & "$PSScriptRoot\BlueprintKit\Probe.ps1" -Work $Work -Engine $Engine
}
