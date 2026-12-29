# Prove the examples without a HushDock or DockKit module in the host. PowerShell 7.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Work,
    [Parameter(Mandatory)][string]$Engine,
    [ValidateSet("PortEcho","ShadeWatch")][string[]]$Modules=@('PortEcho','ShadeWatch'),
    [switch]$Preview,
    [switch]$Distributed
)
$ErrorActionPreference='Stop'
$Source=Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$Work=[IO.Path]::GetFullPath($Work)
$Names=@{PortEcho='BP_PortEchoDoor'; ShadeWatch='BP_ShadeWatchPost'}
$Levels=@{PortEcho=@('PE_Open','PE_Closed','PE_Leak','PE_Sealed'); ShadeWatch=@('SW_Lit','SW_Dark','SW_Cover','SW_Crouch','SW_Wall','SW_Turn')}
$Editor="$Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$Common=@('-DDC=(Local)',"-LocalDataCachePath=$Work\DDC",'-NoZenAutoLaunch','-NoLiveCoding','-NoSplash','-NoAnalytics','-NoCrashDialog','-NoP4','-NoSteam','-NoEpicPortal','-NoSaveLayout','-NullRHI','-nosound','-unattended','-nopause','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False')
$Root=Join-Path "$Work\KitTests" ([guid]::NewGuid().ToString('N').Substring(0,10))
if(Test-Path -LiteralPath $Root){throw 'Expected new probe directory'}
New-Item -ItemType Directory -Force -Path $Root,"$Work\Temp","$Work\DDC" | Out-Null
$env:TEMP="$Work\Temp"
$env:TMP=$env:TEMP
[Environment]::SetEnvironmentVariable('UE-LocalDataCachePath',"$Work\DDC")
$env:UE_LocalDataCachePath="$Work\DDC"
if($Distributed){$Package="$Source\Examples"}
else{$Package=(Get-Content -LiteralPath "$Work\LastKit.txt" -Raw).Trim()}
Write-Host "HUSH_KIT_PROBE $Root"
if(!$Preview){
    & python -X utf8 "$Source\Tools\release.py" --work $Work --out "$Root\Installed" --kind installed
    if($LASTEXITCODE){throw 'Supply both current installed plugin builds (Tools\Plugin.ps1).'}
}
foreach($Module in $Modules){
    $HostRoot="$Root\$Module"
    $Content="$HostRoot\Content\HushExamples"
    New-Item -ItemType Directory -Force -Path "$HostRoot\Config","$HostRoot\Plugins","$Content\Maps" | Out-Null
    if($Preview){
        $P="$Work\KitLab\Plugins\$Module"
        Copy-Item -LiteralPath "$P\$Module.uplugin" -Destination (New-Item -ItemType Directory -Path "$HostRoot\Plugins\$Module").FullName
        Copy-Item -LiteralPath "$P\Binaries" -Destination "$HostRoot\Plugins\$Module" -Recurse
    }else{
        $Zip="$Root\Installed\$Module-UE5.9-Win64.zip"
        [IO.Compression.ZipFile]::ExtractToDirectory($Zip,"$HostRoot\Plugins")
    }
    $Sample=$Names[$Module]
    $env:HUSH_SAMPLE=$Sample
    $Project="$HostRoot\Try$Module.uproject"
    $ProjectCfg=@{FileVersion=3; EngineAssociation='5.9'; Plugins=@(@{Name=$Module; Enabled=$true})}
    Copy-Item -LiteralPath "$Package\Content\HushExamples\$Sample.uasset" -Destination $Content
    Copy-Item -LiteralPath "$Source\Config\DefaultInput.ini" -Destination "$HostRoot\Config"
    $Begin=$Levels[$Module][0]
    $Prefix=$Begin.Substring(0,2)
    @('[/Script/EngineSettings.GameMapsSettings]',"GameDefaultMap=/Game/HushExamples/Maps/$Begin","EditorStartupMap=/Game/HushExamples/Maps/$Begin") |
        Set-Content -LiteralPath "$HostRoot\Config\DefaultEngine.ini" -Encoding utf8
    if($Distributed){
        Copy-Item -LiteralPath "$Package\Content\HushExamples\Maps\$Prefix" -Destination "$Content\Maps" -Recurse
        foreach($Level in $Levels[$Module]){
            Copy-Item -LiteralPath "$Package\Content\HushExamples\Maps\$Level.umap" -Destination "$Content\Maps"
        }
    }else{
        $EditCfg=$ProjectCfg.Clone()
        $EditCfg.Plugins+=@(@{Name='PythonScriptPlugin'; Enabled=$true; TargetAllowList=@('Editor')})
        $EditCfg | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $Project -Encoding utf8
        New-Item -ItemType File -Path "$HostRoot\KitProbe.empty" | Out-Null
        Copy-Item -LiteralPath "$PSScriptRoot\test_map.py" -Destination $HostRoot
        $Log="$HostRoot\MakeMaps.log"
        & $Editor $Project @Common -run=pythonscript "-script=$HostRoot\test_map.py" "-abslog=$Log" | Out-Null
        if($LASTEXITCODE -or !(Select-String -LiteralPath $Log -Pattern "KIT_MAPS_DONE $Sample" -SimpleMatch -Quiet)){
            Select-String -LiteralPath $Log -Pattern 'LogPython: Error|: Error:|KIT_MAP_OK' | Select-Object -Last 12 | ForEach-Object {$_.Line}
            throw "Map authoring failed. Check $Log"
        }
    }
    # Each -game process sees just a content-only project and the one plugin.
    $ProjectCfg | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $Project -Encoding utf8
    if((Get-ChildItem -LiteralPath "$HostRoot\Plugins" -Directory).Count -ne 1){throw 'Unexpected plugin in blank host'}
    foreach($Level in $Levels[$Module]){
        if(!(Test-Path -LiteralPath "$Content\Maps\$Level.umap")){throw "No map $Level"}
        $Log="$HostRoot\$Level.log"
        & $Editor $Project "/Game/HushExamples/Maps/$Level" -game @Common -RenderOffscreen -benchmark -fps=60 -benchmarkseconds=6 "-abslog=$Log" | Out-Null
        if($LASTEXITCODE -or !(Test-Path -LiteralPath $Log)){throw "Runtime failed. Check $Log"}
        Select-String -LiteralPath $Log -Pattern 'LogBlueprintUserMessages:' | ForEach-Object {Write-Host "$Level  $($_.Line)"}
        & python -X utf8 "$PSScriptRoot\assert_probe.py" --root $HostRoot --level $Level
        if($LASTEXITCODE){throw "Sample validation failed. Check $Log"}
    }
    & python -X utf8 "$PSScriptRoot\assert_probe.py" --root $HostRoot --report
    if($LASTEXITCODE){throw "Incomplete sample report at $HostRoot"}
}
if(!$Preview -and !$Distributed){
    # Only install assets after a complete set of standalone runs succeeds.
    $Target="$Source\Examples\Content\HushExamples"
    New-Item -ItemType Directory -Force -Path "$Target\Maps","$Source\Examples\Reports" | Out-Null
    foreach($Module in $Modules){
        $HostRoot="$Root\$Module"
        $BP=$Names[$Module]
        Copy-Item -LiteralPath "$HostRoot\Content\HushExamples\$BP.uasset" -Destination $Target -Force
        $Prefix=$Levels[$Module][0].Substring(0,2)
        New-Item -ItemType Directory -Force -Path "$Target\Maps\$Prefix" | Out-Null
        Get-ChildItem -LiteralPath "$HostRoot\Content\HushExamples\Maps\$Prefix" -Filter '*.uasset' -File |
            Copy-Item -Destination "$Target\Maps\$Prefix" -Force
        foreach($Level in $Levels[$Module]){
            Copy-Item -LiteralPath "$HostRoot\Content\HushExamples\Maps\$Level.umap" -Destination "$Target\Maps" -Force
        }
        Copy-Item -LiteralPath "$HostRoot\$Module.csv" -Destination "$Source\Examples\Reports" -Force
    }
}
$Root | Set-Content -LiteralPath "$Work\LastKitTests.txt" -Encoding utf8
Write-Host "HUSH_SAMPLES_OK $Root"
