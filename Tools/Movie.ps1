[CmdletBinding()]
param(
    [string]$Work = $env:HUSHDOCK_WORK,
    [string]$FFmpeg,
    [switch]$Packaged,
    [string]$Output
)
$ErrorActionPreference='Stop'
$Source=Split-Path -Parent $PSScriptRoot
if(!$Work){ $Work=Join-Path $Source '.work\Unreal' }
if(!$Output){ $Output=Join-Path $Source 'Docs\HushDock.mp4' }
if(!$FFmpeg){ $FFmpeg=(Get-Command ffmpeg -ErrorAction SilentlyContinue).Source }
if(!$FFmpeg){ throw 'Install FFmpeg or supply -FFmpeg <path to ffmpeg.exe>' }
$Base=if($Packaged){'Pack\Windows\HushDock'}else{'Lab'}
$Movie=Join-Path $Work "$Base\Saved\HushDock\Movie"
$LogName=if($Packaged){'PackMovie.log'}else{'Movie.log'}
$Log=Join-Path $Work $LogName
if(!(Select-String -SimpleMatch 'HUSH_DONE ok=1' -LiteralPath $Log -Quiet)){throw "Check $Log"}
if((Get-ChildItem -LiteralPath $Movie -File -Filter 'dock_*.png').Count -ne 600){throw 'Expected 600 frames'}
for($i=0; $i -lt 600; $i++){
    $frame=Join-Path $Movie ('dock_{0:00000}.png' -f $i)
    if(!(Test-Path -LiteralPath $frame) -or (Get-Item -LiteralPath $frame).Length -lt 80000){throw "Invalid frame $i"}
}
& $FFmpeg -nostdin -hide_banner -loglevel error -y -framerate 30 -threads 2 -i "$Movie\dock_%05d.png" -an -c:v libx264 -threads 3 -crf 16 -preset fast -pix_fmt yuv420p -movflags +faststart -metadata title='HushDock | UE 5.9' $Output
if($LASTEXITCODE -ne 0){throw 'Encoding failed'}
& $FFmpeg -nostdin -hide_banner -nostats -xerror -threads 3 -i $Output -f null -
if($LASTEXITCODE -ne 0){throw 'Video did not decode cleanly'}
Get-Item -LiteralPath $Output | Select-Object FullName,Length
