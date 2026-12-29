# Confirm that the distributable archive starts via the same entry point as a player.
[CmdletBinding()]
param([Parameter(Mandatory=$true)][string]$Work,[string]$Release)
$ErrorActionPreference='Stop'
$Work=[IO.Path]::GetFullPath($Work)
$Source=Split-Path -Parent $PSScriptRoot
if(!$Release){$Release=Join-Path $Work 'Release'}
$Root=[IO.Path]::GetFullPath($Release)
$Zip=Join-Path $Root 'HushDock-Windows.zip'
$SHA=(Get-FileHash -LiteralPath $Zip -Algorithm SHA256).Hash.ToLowerInvariant()
if((Get-Content -LiteralPath "$Root\SHA256SUMS.txt") -notcontains "$SHA  HushDock-Windows.zip"){
    throw 'The Windows zip does not match the local release record.'
}
$ID=[guid]::NewGuid().ToString('N').Substring(0,10)
$Dest=Join-Path $Work "Verify-$ID"
if(Test-Path -LiteralPath $Dest){ throw 'A new validation directory is required.' }
$Archive=[IO.Compression.ZipFile]::OpenRead($Zip)
try {
    foreach($Entry in $Archive.Entries){
        $Name=$Entry.FullName
        if($Name.Contains('..') -or $Name.Contains(':') -or
           (!$Name.StartsWith('Windows/') -and $Name -ne '试玩说明.txt') -or
           $Name.Contains('/Saved/')){
            throw "Unexpected entry $Name"
        }
    }
} finally { $Archive.Dispose() }
[IO.Compression.ZipFile]::ExtractToDirectory($Zip,$Dest)
$Game=Join-Path $Dest 'Windows\HushDock.exe'
if(!(Test-Path -LiteralPath $Game)){ throw 'No packaged bootstrapper' }
foreach($Run in 'Check','Shots'){
    $Log=Join-Path $Dest "Verify$Run.log"
    $ArgList=@('-game','-unattended','-NoSplash','-NoAnalytics','-NoCrashDialog','-NoSound','-NoScreenMessages','-benchmark','-fps=60','-windowed','-RenderOffscreen','-NoVSync','-ForceRes','-ResX=1440','-ResY=810',"-Hush$Run",("-abslog="+'"'+$Log+'"'))
    if($Run -eq 'Check'){$ArgList+='-NullRHI'}else{$ArgList+='-d3d11'}
    $GameProc=Start-Process -FilePath $Game -ArgumentList $ArgList -WorkingDirectory (Split-Path -Parent $Game) -WindowStyle Hidden -Wait -PassThru
    if($GameProc.ExitCode -ne 0 -or !(Test-Path -LiteralPath $Log)){throw "Bootstrapper failed during $Run at $Dest"}
    $LogContent=Get-Content -LiteralPath $Log -Raw
    if($LogContent -notmatch 'HUSH_DONE ok=1' -or $LogContent -match 'HUSH_FAIL|Error:|Ensure condition failed'){
        throw "Inspect $Log"
    }
    if($Run -eq 'Check'){
        if($LogContent -notmatch 'HUSH_CHECKS passed=81 failed=0' -or $LogContent -notmatch 'HUSH_LEVEL passed=31 failed=0' -or
           [regex]::Matches($LogContent,'HUSH_KEY \w+ ok=1').Count -ne 17){ throw "Incomplete game tests. See $Log" }
    }else{
        $Frames=Get-ChildItem -LiteralPath "$Dest\Windows\HushDock\Saved\HushDock\Frames" -File -Filter '*.png'
        if($Frames.Count -ne 13 -or ($Frames | Where-Object { $_.Length -lt 80000 })){throw "Inspect frames at $Dest"}
    }
    Write-Host "HUSH_ARCHIVE_TEST $Run passed at $Dest"
}
[pscustomobject]@{sha256=$SHA; checks=81; levels=31; controls=17; shots=13; resolution='1440x810'; directory=$Dest} |
    ConvertTo-Json | Set-Content -LiteralPath "$Work\ArchiveValidation.json" -Encoding utf8
# Keep the machine-specific path local.
Get-Content -LiteralPath "$Work\ArchiveValidation.json" -Raw | ConvertFrom-Json |
    Select-Object sha256,checks,levels,controls,shots,resolution | ConvertTo-Json |
    Set-Content -LiteralPath "$Source\Docs\Measured\windows-archive.json" -Encoding utf8
