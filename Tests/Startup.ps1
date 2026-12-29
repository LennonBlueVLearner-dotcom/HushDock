# Compare a fresh, content-only project without project plugins to the project's Automation log.
[CmdletBinding()]
param(
    [string]$Work=$env:HUSHDOCK_WORK,
    [string]$Engine=$env:UE59_ENGINE,
    [string]$SDK=$env:UE_SDKS_ROOT
)
$ErrorActionPreference='Stop'
$Source=Split-Path -Parent $PSScriptRoot
if(!$Work){$Work=Join-Path $Source '.work\Unreal'}
$Work=[IO.Path]::GetFullPath($Work)
if(!$Engine){
    $Engine=@("$HOME\Epic Games\UE_5.9\Engine","$env:ProgramFiles\Epic Games\UE_5.9\Engine") |
        Where-Object {Test-Path -LiteralPath "$_\Binaries\Win64\UnrealEditor-Cmd.exe"} | Select-Object -First 1
}
if(!$Engine){throw 'Specify -Engine path to UE_5.9\Engine'}
if($SDK){$env:UE_SDKS_ROOT=$SDK}
$Lab=Join-Path "$Work\Baseline" ([guid]::NewGuid().ToString('N').Substring(0,10))
if(Test-Path -LiteralPath $Lab){throw 'A new folder is required'}
$Editor="$Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
New-Item -ItemType Directory -Force -Path "$Lab\Config","$Lab\Content","$Work\Temp","$Work\DDC" | Out-Null
$env:TEMP="$Work\Temp"
$env:TMP=$env:TEMP
[Environment]::SetEnvironmentVariable('UE-LocalDataCachePath',"$Work\DDC")
$env:UE_LocalDataCachePath="$Work\DDC"
$Proj=Join-Path $Lab 'Control.uproject'
@{FileVersion=3; EngineAssociation='5.9'; Plugins=@()} | ConvertTo-Json | Set-Content -LiteralPath $Proj -Encoding utf8NoBOM
Write-Host "HUSH_CONTROL $Lab"
$Out=foreach($Test in @('Control','Control-en','HushDock')){
    if($Test -ne 'HushDock'){
        $Log=Join-Path $Lab "$Test.log"
        $Launch=@($Proj,'-DDC=(Local)',"-LocalDataCachePath=$Work\DDC",'-NoZenAutoLaunch','-NoLiveCoding','-NoP4','-NoEpicPortal','-NoSteam','-NoSplash','-NoAnalytics','-NoCrashDialog','-NoSaveLayout','-NullRHI','-NoSound','-unattended','-nopause','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',"-abslog=$Log",'-benchmark','-fps=60','-benchmarkseconds=2','-NoMessaging')
        if($Test -eq 'Control-en'){$Launch+='-culture=en'}
        & $Editor @Launch | Out-Null
        if($LASTEXITCODE){throw "Engine failed. See $Log"}
    }else{
        $Log="$Work\Automation.log"
    }
    $Lines=Get-Content -LiteralPath $Log
    $Before=$true
    $Count=0
    $Other=0
    foreach($Line in $Lines){
        if($Line.Contains("LogEngine: Initializing Engine")){$Before=$false}
        if($Line.Contains(': Error:')){
            if($Before -and $Line.EndsWith("LogAutomationTest: Error: Condition failed")){$Count++}
            else{$Other++}
        }
    }
    $Completed=if($Test -eq 'HushDock'){
        $Lines -match 'TestExit: Automation Test Queue Empty' -and $Lines -match 'RequestExitWithStatus\(1, 0,'
    }else{$Lines -match 'LogExit: Exiting\.'}
    if($Before -or !$Completed){throw "Incomplete launch $Test"}
    [pscustomobject]@{project=$Test; condition_failures_before_engine_init=$Count; other_errors=$Other}
}
$Out | Format-Table
$Out | Export-Csv -LiteralPath "$Lab\startup.csv" -Encoding utf8
if(($Out | Where-Object {$_.other_errors -gt 0}) -or $Out[0].condition_failures_before_engine_init -ne $Out[2].condition_failures_before_engine_init){
    throw "Additional failures, inspect $Lab and the Automation log"
}
Copy-Item -LiteralPath "$Lab\startup.csv" -Destination "$Source\Docs\Measured\startup.csv" -Force
