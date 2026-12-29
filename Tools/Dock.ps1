[CmdletBinding()]
param(
    [ValidateSet("Build","BuildGame","Play","Test","Shots","Mobile","Movie","MakeAssets","Cook","Run","PackTest","PackShots","PackMovie","Audio","PackAudio","Automation")]
    [string]$Mode = 'Play',
    [string]$Engine = $env:UE59_ENGINE,
    [string]$Work = $env:HUSHDOCK_WORK,
    [string]$SDK = $env:UE_SDKS_ROOT,
    [int]$Width = 1600, [int]$Height = 900,
    [int]$Cores = 3,
    [string[]]$Options = @()
)
$ErrorActionPreference='Stop'
$Source = Split-Path -Parent $PSScriptRoot
if(!$Work){ $Work = Join-Path $Source '.work\Unreal' }
$Work = [IO.Path]::GetFullPath($Work)
$Lab = Join-Path $Work 'Lab'
if($Source -eq $Lab){ throw 'Select a separate work directory.' }
$Packed=$Mode.StartsWith('Pack') -or $Mode -eq 'Run'
if(!$Packed){
    if(!$Engine){
        $Engine = @("$HOME\Epic Games\UE_5.9\Engine","$env:ProgramFiles\Epic Games\UE_5.9\Engine") |
            Where-Object { Test-Path -LiteralPath "$_\Binaries\Win64\UnrealEditor-Cmd.exe" } |
            Select-Object -First 1
    }
    if(!$Engine){ throw 'Use -Engine <UE_5.9\Engine>' }
    if($SDK){ $env:UE_SDKS_ROOT=$SDK }
    $Project="$Lab\HushDock.uproject"
    New-Item -ItemType Directory -Force -Path $Lab,"$Work\Temp","$Work\DDC" | Out-Null
    foreach($folder in 'Config','Content','Source','Plugins','Tools'){
        & robocopy "$Source\$folder" "$Lab\$folder" /E /XD Binaries Intermediate Saved __pycache__ BlueprintKit /R:1 /W:1 /NFL /NDL /NJH /NJS /NP | Out-Null
        if($LASTEXITCODE -ge 8){ throw "Could not sync $folder" }
    }
    if(!(Test-Path -LiteralPath $Project) -or (Get-FileHash -LiteralPath $Project).Hash -ne (Get-FileHash -LiteralPath "$Source\HushDock.uproject").Hash){
        Copy-Item -LiteralPath "$Source\HushDock.uproject" -Destination $Project -Force
    }
    $env:TEMP="$Work\Temp"
    $env:TMP=$env:TEMP
    [Environment]::SetEnvironmentVariable("UE-LocalDataCachePath","$Work\DDC")
    $env:UE_LocalDataCachePath="$Work\DDC"
    # Run UBT directly so -WaitMutex applies to the build process even with multiple targets.
    # Keep the installed engine's Live Coding ABI. -NoLiveCoding is only an editor launch option here.
    if($Mode -in 'Build','BuildGame','Cook'){
        $Targets = switch($Mode){ Build {'HushDockEditor'} BuildGame {'HushDock'} Cook {'HushDockEditor';'HushDock'} }
        $BuildOptions=if($Mode -ne 'Cook'){$Options}else{@()}
        foreach($Target in $Targets){
            & "$Engine\Build\BatchFiles\Build.bat" $Target Win64 Development "-Project=$Project" "-Log=$Work\UBT-$Target.log" -WaitMutex -NoHotReload -NoUBA -NoUBALocal -NoXGE "-MaxParallelActions=$Cores" @BuildOptions
            if($LASTEXITCODE -ne 0){throw "Failed to build $Target"}
        }
        if($Mode -ne 'Cook'){ exit 0 }
    }
    if($Mode -eq 'Cook'){
        & "$Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun -WaitForUATMutex "-project=$Project" -platform=Win64 -clientconfig=Development -skipbuild -nocompileeditor -cook -stage -pak -package -map=/Engine/Maps/Entry -archive "-archivedirectory=$Work\Pack" -nop4 -unattended -utf8output -nodebuginfo '-additionalcookeroptions=-NoZenAutoLaunch -SkipZenStore -DDC=(Local) -ini:Engine:[DevOptions.Shaders]:NumUnusedShaderCompilingThreads=19 -ini:Engine:[DevOptions.Shaders]:PercentageUnusedShaderCompilingThreads=79' @Options
        exit $LASTEXITCODE
    }
    $Exe="$Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
    $ArgList=@($Project,'-DDC=(Local)',"-LocalDataCachePath=$Work\DDC",'-NoZenAutoLaunch','-NoLiveCoding','-NoP4','-NoAssetRegistryCache','-NoSaveLayout','-NoEpicPortal','-NoSteam','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False','-ini:Engine:[DevOptions.Shaders]:NumUnusedShaderCompilingThreads=17','-ini:Engine:[DevOptions.Shaders]:PercentageUnusedShaderCompilingThreads=70')
}else{
    $Exe="$Work\Pack\Windows\HushDock\Binaries\Win64\HushDock.exe"
    $ArgList=@()
}
$Log="$Work\$Mode.log"
$ArgList+=@('-NoSplash','-NoAnalytics','-NoCrashDialog',"-abslog=$Log")+$Options
if($Mode -eq "MakeAssets"){
    & $Exe @ArgList -d3d11 -NoSound -run=pythonscript "-script=$Lab\Tools\assets.py" -AllowCommandletRendering -RenderOffscreen -unattended
    if($LASTEXITCODE -ne 0 -or !(Select-String -LiteralPath $Log -SimpleMatch 'HUSH_ASSETS_OK' -Quiet)){throw "Check $Log"}
    Get-ChildItem -LiteralPath "$Lab\Content\HushDock" -Filter 'M_HD_*.uasset' -File |
        Copy-Item -Destination "$Source\Content\HushDock" -Force
    exit 0
}
if($Mode -eq 'Automation'){
    & $Exe @ArgList -NullRHI -nosound -unattended -nopause '-ExecCmds=Automation RunTests HushDock' '-TestExit=Automation Test Queue Empty' "-ReportExportPath=$Work\Automation"
    if($LASTEXITCODE -ne 0){ throw "Unreal test runner failed. Review $Log" }
    $Report=Get-Content -Raw -LiteralPath "$Work\Automation\index.json" | ConvertFrom-Json
    if($Report.succeeded -lt 4 -or $Report.failed -or $Report.notRun -or $Report.succeededWithWarnings){
        throw "Missing or unsuccessful editor tests. Review $Work\Automation\index.json"
    }
    $Report.tests | Select-Object fullTestPath,state,errors,warnings | Format-Table
    exit 0
}
$ArgList+=@('-game','-windowed','-ForceRes',"-ResX=$Width","-ResY=$Height",'-NoScreenMessages','-NoVSync')
if($Mode -in "Play","Run"){
    & $Exe @ArgList -d3d11 '-ExecCmds=t.MaxFPS 90'
    exit $LASTEXITCODE
}
$ArgList+=@('-unattended','-RenderOffscreen')
if($Mode -like '*Audio'){$ArgList+=@('-d3d11','-HushAudio','-AudioMixer','-DeterministicAudio','-UseFixedTimeStep','-fps=60')}
else{
    $ArgList+=@('-benchmark','-fps=60','-NoSound')
    if($Mode -like '*Test'){$ArgList+=@('-NullRHI','-HushCheck')}
    elseif($Mode -like '*Movie'){$ArgList+=@('-d3d11','-HushMovie')}
    else{$ArgList+=@('-d3d11','-HushShots')}
    if($Mode -eq 'Mobile'){$ArgList+='-FeatureLevelES31'}
}
$StartTime=[datetime]::UtcNow.AddSeconds(-1)
if($Packed){
    # PowerShell may otherwise return while a GUI-subsystem executable is starting.
    $CmdArgs=foreach($Token in $ArgList){
        if($Token -match '\s'){'"'+$Token+'"'}else{$Token}
    }
    $Proc=Start-Process -FilePath $Exe -ArgumentList $CmdArgs -WorkingDirectory (Split-Path -Parent $Exe) -WindowStyle Hidden -PassThru -Wait
    $Code=$Proc.ExitCode
}else{
    & $Exe @ArgList
    $Code=$LASTEXITCODE
}
if(!(Test-Path -LiteralPath $Log) -or (Get-Item -LiteralPath $Log).LastWriteTimeUtc -lt $StartTime){
    throw "No fresh log for $Mode. Process exit code $Code. Expected $Log"
}
Select-String -LiteralPath $Log -SimpleMatch 'HUSH_' | ForEach-Object { $_.Line }
if($Code -ne 0 -or !(Select-String -LiteralPath $Log -SimpleMatch 'HUSH_DONE ok=1' -Quiet)){throw "Failed ($Code). Review $Log"}
