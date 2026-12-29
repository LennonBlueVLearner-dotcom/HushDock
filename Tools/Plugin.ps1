# Build stand-alone installed plugins with UE's BuildPlugin, then load each in a content-only host.
[CmdletBinding()]
param(
    [ValidateSet('PortEcho','ShadeWatch')][string[]]$Name = @('PortEcho','ShadeWatch'),
    [string]$Engine = $env:UE59_ENGINE,
    [string]$Work = $env:HUSHDOCK_WORK,
    [string]$SDK = $env:UE_SDKS_ROOT
)
$ErrorActionPreference='Stop'
$Source=Split-Path -Parent $PSScriptRoot
if(!$Work){ $Work=Join-Path $Source '.work\Unreal' }
$Work=[IO.Path]::GetFullPath($Work)
if(!$Engine){
    $Engine = @("$HOME\Epic Games\UE_5.9\Engine","$env:ProgramFiles\Epic Games\UE_5.9\Engine") |
        Where-Object { Test-Path -LiteralPath "$_\Binaries\Win64\UnrealEditor-Cmd.exe" } |
        Select-Object -First 1
}
if(!$Engine){ throw 'Use -Engine <UE_5.9\Engine>' }
if($SDK){ $env:UE_SDKS_ROOT=$SDK }
New-Item -ItemType Directory -Force -Path "$Work\Temp","$Work\DDC","$Work\PluginBuilds" | Out-Null
$env:TEMP="$Work\Temp"
$env:TMP=$env:TEMP
[Environment]::SetEnvironmentVariable('UE-LocalDataCachePath',"$Work\DDC")
$env:UE_LocalDataCachePath="$Work\DDC"
$Editor="$Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
foreach ($Module in $Name) {
    # BuildPlugin serializes UAT but does not forward -WaitMutex to its three UBT subprocesses.
    # Retry this specific collision only. Never interfere with another editor/build.
    for($Attempt=1; $Attempt -le 6; ++$Attempt){
        # UAT empties its own output folder. Always give it a fresh, unique directory.
        $BuildId=$Module+'-'+[guid]::NewGuid().ToString('N').Substring(0,8)
        $Root=Join-Path "$Work\PluginBuilds" $BuildId
        if(Test-Path -LiteralPath $Root){throw "Build directory exists: $Root"}
        New-Item -ItemType Directory -Path $Root | Out-Null
        $Dest=Join-Path $Root "Plugins\$Module"
        $File="$Source\Plugins\$Module\$Module.uplugin"
        if(!(Test-Path -LiteralPath $File) -or !(Test-Path -LiteralPath "$Source\Plugins\$Module\Config\FilterPlugin.ini")){
            throw "Incomplete source folder for $Module"
        }
        $BuildLog=Join-Path $Root 'BuildPlugin.log'
        & "$Engine\Build\BatchFiles\RunUAT.bat" BuildPlugin -WaitForUATMutex "-Plugin=$File" "-Package=$Dest" -HostPlatforms=Win64 -TargetPlatforms=Win64 -StrictIncludes -nop4 -unattended -utf8output 2>&1 | Tee-Object -FilePath $BuildLog
        if($LASTEXITCODE -eq 0){ break }
        $OutputText=Get-Content -LiteralPath $BuildLog -Raw
        if($Attempt -ge 6 -or $OutputText -notmatch 'A conflicting instance of (Global\\UnrealBuildTool_Mutex_[0-9a-f]{40}) is already running'){
            throw "BuildPlugin failed for $Module. Work dir $Root"
        }
        # Wait only on the UBT lock reported by UAT. Release immediately upon acquiring our own turn.
        Write-Host "UBT occupied. Waiting before build attempt $($Attempt+1)..."
        try {
            $BusyBuild=[Threading.Mutex]::OpenExisting($Matches[1])
            $Acquired=$false
            try {
                try {$Acquired=$BusyBuild.WaitOne([TimeSpan]::FromMinutes(30))}
                catch [Threading.AbandonedMutexException] {$Acquired=$true}
                if(!$Acquired){throw 'UBT busy for more than 30 minutes'}
            } finally {
                if($Acquired){$BusyBuild.ReleaseMutex()}
                $BusyBuild.Dispose()
            }
        } catch [Threading.WaitHandleCannotBeOpenedException] {
            # The other build finished between the log and the wait.
        }
    }
    foreach($FileName in @("$Module.uplugin", "Binaries\Win64\UnrealEditor-$Module.dll", 'README.md')){
        if(!(Test-Path -LiteralPath "$Dest\$FileName")){ throw "Missing $FileName in $Dest" }
    }
    $Descriptor=Get-Content -LiteralPath "$Dest\$Module.uplugin" -Raw | ConvertFrom-Json
    # UE 5.9 BuildPlugin clears bEnabledByDefault. Restore the source's explicit opt-in before
    # testing or archiving so content-only projects trigger a temporary native game target.
    $SourceDescriptor=Get-Content -LiteralPath $File -Raw | ConvertFrom-Json -AsHashtable
    if($SourceDescriptor['EnabledByDefault'] -ne $false){throw "Expected explicit opt-in for $Module"}
    $Descriptor | Add-Member -MemberType NoteProperty -Name EnabledByDefault -Value $false -Force
    $Descriptor | ConvertTo-Json -Depth 20 | Set-Content -LiteralPath "$Dest\$Module.uplugin" -Encoding utf8NoBOM
    if(!$Descriptor.Installed){ throw 'UAT did not mark the package as installed.' }
    # The host deliberately has no C++ module, and no other project plugin.
    $Project="$Root\Probe.uproject"
    @{ FileVersion=3; EngineAssociation='5.9'; Plugins=@(@{ Name=$Module; Enabled=$true }) } |
        ConvertTo-Json -Depth 4 | Set-Content -LiteralPath $Project -Encoding utf8
    New-Item -ItemType Directory -Path "$Root\Content","$Root\Config" | Out-Null
    $ArgsList=@($Project,'-DDC=(Local)',"-LocalDataCachePath=$Work\DDC",'-NoZenAutoLaunch','-NoLiveCoding','-NoP4','-NoEpicPortal','-NoSteam','-NoSplash','-NoAnalytics','-NoCrashDialog','-NoSaveLayout','-NullRHI','-NoSound','-unattended','-nopause','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',"-abslog=$Root\Probe.log","-ExecCmds=Automation RunTests HushDock.$Module",'-TestExit=Automation Test Queue Empty',"-ReportExportPath=$Root\Report")
    & $Editor @ArgsList
    if($LASTEXITCODE -ne 0){ throw "Probe failed: $Root\Probe.log" }
    $Result=Get-Content -LiteralPath "$Root\Report\index.json" -Raw | ConvertFrom-Json
    if($Result.succeeded -lt 2 -or $Result.failed -or $Result.notRun -or $Result.succeededWithWarnings){
        throw "Inspect $Root\Report\index.json"
    }
    $Zip="$Root\$Module-UE5.9-Win64.zip"
    [IO.Compression.ZipFile]::CreateFromDirectory("$Root\Plugins",$Zip,[IO.Compression.CompressionLevel]::Optimal,$false)
    Write-Host "HUSH_PACKAGE module=$Module version=$($Descriptor.EngineVersion) host_pass=$($Result.succeeded) zip=$Zip"
}
