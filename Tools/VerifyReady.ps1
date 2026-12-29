# Unpack each ready project into a new folder, build it through UAT, then run each cooked map.
[CmdletBinding()]
param(
    [ValidateSet('PortEcho','ShadeWatch')][string[]]$Modules=@('PortEcho','ShadeWatch'),
    [string]$Engine=$env:UE59_ENGINE,
    [string]$Work=$env:HUSHDOCK_WORK,
    [string]$SDK=$env:UE_SDKS_ROOT,
    [string]$Release,
    [switch]$EditorOnly
)
$ErrorActionPreference='Stop'
$Source=Split-Path -Parent $PSScriptRoot
if(!$Release){$Release=Join-Path $Source 'Release'}
if(!$Work){$Work=Join-Path $Source '.work\Unreal'}
$Work=[IO.Path]::GetFullPath($Work)
if(!$Engine){
    $Engine = @("$HOME\Epic Games\UE_5.9\Engine","$env:ProgramFiles\Epic Games\UE_5.9\Engine") |
        Where-Object {Test-Path -LiteralPath "$_\Binaries\Win64\UnrealEditor-Cmd.exe"} | Select-Object -First 1
}
if(!$Engine){throw 'Point -Engine at UE_5.9\Engine'}
if($SDK){$env:UE_SDKS_ROOT=$SDK}
$Root=Join-Path "$Work\StarterTests" ([guid]::NewGuid().ToString('N').Substring(0,10))
if(Test-Path -LiteralPath $Root){throw 'A new work folder is required'}
New-Item -ItemType Directory -Force -Path $Root,"$Work\Temp","$Work\DDC" | Out-Null
$env:TEMP="$Work\Temp"
$env:TMP=$env:TEMP
[Environment]::SetEnvironmentVariable('UE-LocalDataCachePath',"$Work\DDC")
$env:UE_LocalDataCachePath="$Work\DDC"
$Editor="$Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
Write-Host "HUSH_STARTER_TEST $Root"
foreach($Module in $Modules){
    $FileName="$Module-Ready-UE5.9-Win64.zip"
    $Archive=Join-Path $Release $FileName
    $Hash=(Get-FileHash -LiteralPath $Archive -Algorithm SHA256).Hash.ToLowerInvariant()
    if((Get-Content -LiteralPath "$Release\SHA256SUMS.txt") -notcontains "$Hash  $FileName"){
        throw "SHA-256 mismatch for $FileName"
    }
    $Zip=[IO.Compression.ZipFile]::OpenRead($Archive)
    try {
        foreach($Entry in $Zip.Entries){
            $Key=$Entry.FullName
            if(!$Key.StartsWith("$Module/") -or $Key -match '\.\.|:|\\|/Saved/'){throw "Unexpected zip member $Key"}
        }
    } finally { $Zip.Dispose() }
    [IO.Compression.ZipFile]::ExtractToDirectory($Archive,$Root)
    $HostRoot="$Root\$Module"
    $Project="$HostRoot\Try$Module.uproject"
    $Cfg=Get-Content -LiteralPath $Project -Raw | ConvertFrom-Json
    if($Cfg.Modules -or $Cfg.Plugins.Count -ne 1 -or $Cfg.Plugins[0].Name -ne $Module -or !$Cfg.Plugins[0].Enabled){
        throw "Expected one enabled project plugin and no C++ module"
    }
    if((Get-ChildItem -LiteralPath "$HostRoot\Plugins" -Directory).Count -ne 1){throw 'Unexpected second plugin'}
    $Rows=Import-Csv -LiteralPath "$HostRoot\Reports\$Module.csv"
    $Maps=foreach($R in $Rows){
        $Level=$R.level
        if($Level -notmatch '^(PE|SW)_[a-zA-Z]+$'){throw "Invalid map name $Level"}
        if((Get-FileHash -LiteralPath "$HostRoot\Content\HushExamples\Maps\$Level.umap").Hash -ne $R.level_sha256){throw "Hash mismatch $Level"}
        "/Game/HushExamples/Maps/$Level"
    }
    if(!$EditorOnly){
        # A content-only project with a native project plugin generates temporary Game and Editor targets.
        # The cook step needs the new editor receipt. Do not pass -nocompileeditor here.
        $MapsArg='-map='+($Maps -join '+')
        $CookArgs='-additionalcookeroptions=-SkipZenStore -NoZenAutoLaunch -DDC=(Local) -ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False -ini:Engine:[DevOptions.Shaders]:NumUnusedShaderCompilingThreads=19 -ini:Engine:[DevOptions.Shaders]:PercentageUnusedShaderCompilingThreads=79'
        $Log="$Root\Cook-$Module.log"
        & "$Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun -WaitForUATMutex "-project=$Project" -platform=Win64 -clientconfig=Development -build -cook -stage -pak -package $MapsArg -archive "-archivedirectory=$Root\Build-$Module" -nop4 -unattended -utf8output -nodebuginfo '-ubtargs=-WaitMutex -NoUBA -NoXGE -MaxParallelActions=3' $CookArgs 2>&1 |
             Tee-Object -FilePath $Log | Out-Null
        if($LASTEXITCODE){
            Select-String -LiteralPath $Log -Pattern 'error |Error:|Result:|Exception:' | Select-Object -Last 9 | ForEach-Object {$_.Line}
            throw "Starter package failed. Inspect $Log"
        }
        $Game="$Root\Build-$Module\Windows\Try$Module.exe"
        if(!(Test-Path -LiteralPath $Game)){throw "Missing bootstrapper $Game"}
    }
    foreach($Map in $Maps){
        $Level=$Map.Split('/')[-1]
        $Log="$HostRoot\$Level.log"
        $Common=@($Map,'-game','-NullRHI','-nosound','-unattended','-NoSplash','-NoAnalytics','-NoCrashDialog','-NoVSync','-RenderOffscreen','-benchmark','-fps=60','-benchmarkseconds=6')
        if($EditorOnly){
            & $Editor $Project @Common '-DDC=(Local)' "-LocalDataCachePath=$Work\DDC" -NoZenAutoLaunch -NoLiveCoding -NoP4 -NoSteam -NoEpicPortal -NoSaveLayout '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False' "-abslog=$Log" | Out-Null
            $Code=$LASTEXITCODE
        }else{
            $Common+=('-abslog="'+$Log+'"')
            $GameProc=Start-Process -FilePath $Game -ArgumentList $Common -WindowStyle Hidden -WorkingDirectory (Split-Path -Parent $Game) -Wait -PassThru
            $Code=$GameProc.ExitCode
        }
        if($Code -or !(Test-Path -LiteralPath $Log)){throw "Launch failed $Level ($Code). Inspect $Log"}
        Select-String -LiteralPath $Log -Pattern 'LogBlueprintUserMessages:' | ForEach-Object {Write-Host "$Level $($_.Line)"}
        & python -B -X utf8 "$PSScriptRoot\BlueprintKit\assert_probe.py" --root $HostRoot --level $Level
        if($LASTEXITCODE){throw "Check $Log"}
    }
    & python -B -X utf8 "$PSScriptRoot\BlueprintKit\assert_probe.py" --root $HostRoot --report
    if($LASTEXITCODE){throw "Check reports $HostRoot"}
    $Export=Join-Path $Source 'Examples\Reports'
    $Tag=if($EditorOnly){'Editor'}else{'Win64'}
    Copy-Item -LiteralPath "$HostRoot\$Module.csv" -Destination "$Export\$Module-$Tag.csv" -Force
    $Entry=[ordered]@{archive=$FileName; sha256=$Hash; module=$Module; mode=$Tag; maps=$Maps.Count}
    $Entry | ConvertTo-Json | Set-Content -LiteralPath "$Export\$Module-$Tag.json" -Encoding utf8
    $HostRoot | Set-Content -LiteralPath "$Work\LastStarter-$Module-$Tag.txt" -Encoding utf8
    Write-Host "HUSH_STARTER_PASS $Module ($Tag) $($Maps.Count) maps"
}
