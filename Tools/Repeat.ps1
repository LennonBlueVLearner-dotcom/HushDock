# Repeated packaged-process measurements on a private copy of the same Win64 release.
[CmdletBinding()]
param(
    [string]$Work=$env:HUSHDOCK_WORK,
    [string]$Release,
    [ValidateRange(3,50)][int]$Count=7
)
$ErrorActionPreference='Stop'
$Source=Split-Path -Parent $PSScriptRoot
if(!$Release){$Release=Join-Path $Source 'Release'}
if(!$Work){$Work=Join-Path $Source '.work\Unreal'}
$Work=[IO.Path]::GetFullPath($Work)
$File=Join-Path $Release 'HushDock-Windows.zip'
$SHA=(Get-FileHash -LiteralPath $File -Algorithm SHA256).Hash.ToLowerInvariant()
if((Get-Content -LiteralPath "$Release\SHA256SUMS.txt") -notcontains "$SHA  HushDock-Windows.zip"){
    throw 'Mismatch with SHA256SUMS.txt'
}
$Root=Join-Path "$Work\Measurements" ([guid]::NewGuid().ToString('N').Substring(0,10))
if(Test-Path -LiteralPath $Root){throw 'Expected a new directory'}
[IO.Compression.ZipFile]::ExtractToDirectory($File,$Root)
$Binary=Join-Path $Root 'Windows\HushDock.exe'
$Metrics=Join-Path $Root 'Windows\HushDock\Saved\HushDock'
Write-Host "HUSH_REPEAT $Root"
$Timings=@()
foreach($Iteration in (1..$Count)){
    $Log="$Root\Run$Iteration.log"
    $ArgsList=@('-game','-unattended','-NoSplash','-NoAnalytics','-NoCrashDialog','-NoSound','-NoScreenMessages','-benchmark','-fps=60','-windowed','-RenderOffscreen','-NoVSync','-NullRHI','-HushCheck',('-abslog="'+$Log+'"'))
    $Start=[datetime]::UtcNow.AddMilliseconds(-10)
    $Child=Start-Process -FilePath $Binary -ArgumentList $ArgsList -WorkingDirectory "$Root\Windows" -WindowStyle Hidden -Wait -PassThru
    if($Child.ExitCode -ne 0 -or !(Test-Path -LiteralPath $Log)){throw "Failed on trial $Iteration at $Root"}
    $Lines=Get-Content -LiteralPath $Log -Raw
    if($Lines -match ': Error:|HUSH_FAIL|Ensure condition failed' -or $Lines -notmatch 'HUSH_DONE ok=1' -or
       $Lines -notmatch 'HUSH_CHECKS passed=81 failed=0' -or $Lines -notmatch 'HUSH_LEVEL passed=31 failed=0' -or
       [regex]::Matches($Lines,'HUSH_KEY \w+ ok=1').Count -ne 17 -or [regex]::Matches($Lines,'HUSH_BENCH ').Count -ne 10){
        throw "Missing measurements $Log"
    }
    $Data=Get-Item -LiteralPath "$Metrics\timings.csv"
    if($Data.LastWriteTimeUtc -lt $Start){throw "Stale results $Log"}
    foreach($Row in (Import-Csv -LiteralPath $Data.FullName)){
        $Timings+=[pscustomobject]@{trial=$Iteration;operation=$Row.operation;iterations=$Row.iterations;
            p50_us=$Row.p50_us;p95_us=$Row.p95_us;p99_us=$Row.p99_us;checksum=$Row.checksum}
    }
    Write-Host "HUSH_REPEAT_PASS trial=$Iteration"
}
$Timings | Export-Csv -LiteralPath "$Root\repeat.csv" -Encoding utf8
& python -B -X utf8 "$Source\Tools\repeat.py" --csv "$Root\repeat.csv" --sha $SHA --trials $Count
if($LASTEXITCODE){throw 'Could not validate repeated measurements'}
$Root | Set-Content -LiteralPath "$Work\LastMeasurements.txt" -Encoding utf8
