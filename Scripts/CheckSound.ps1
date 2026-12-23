param([switch]$Device,[switch]$Controls,[switch]$Film)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot
$dir=Join-Path $root 'Saved/Sound'
New-Item -ItemType Directory -Force $dir | Out-Null
$editor=& "$PSScriptRoot/ResolveEditor.ps1"
$common=@("$root\FalconView.uproject",'-unattended','-NoLiveCoding','-nosplash','-nop4','-NoScreenMessages')
$window=@('-RenderOffscreen','-windowed','-ForceRes','-ResX=1600','-ResY=900','-AudioMixer')
& $editor @common -game -nullrhi -nosound -SoundProof "-AbsLog=$dir\Proof.log" | Out-Null
if($LASTEXITCODE -or !(Select-String -LiteralPath "$dir\Proof.log" -Pattern 'FalconMix proof success=1' -Quiet)){throw 'Acoustics or airspace test failed'}
if($Controls){
    & $editor @common @window "-ExecCmds=Automation RunTests FalconView.Flight.Controls" "-TestExit=Automation Test Queue Empty" "-AbsLog=$dir\Controls.log" | Out-Null
    if($LASTEXITCODE -or !(Select-String -LiteralPath "$dir\Controls.log" -SimpleMatch -Pattern 'Test Completed. Result={Success}' -Quiet)){throw 'PIE input test failed'}
}
if($Device){
    & $editor @common @window -game -PilotDemo -FlightRecord -FlightOnce "-ini:Engine:[Audio]:UnfocusedVolumeMultiplier=1.0" "-AbsLog=$dir\Live.log" | Out-Null
    if($LASTEXITCODE -or !(Select-String -LiteralPath "$dir\Live.log" -Pattern 'FalconMix file=Device.wav .*clips=0' -Quiet) -or (Select-String -LiteralPath "$dir\Live.log" -Pattern 'Error:|Fatal error' -Quiet)){throw 'UE device test failed'}
}
$flags=@(); if($Device){$flags+='--device'}
& python "$PSScriptRoot\CheckSound.py" @flags
if($LASTEXITCODE){throw 'Audio analysis failed'}
if($Film){
    & "$PSScriptRoot\Turn.ps1" -Scene Explore
    & "$PSScriptRoot\Turn.ps1" -Scene Pilot
    & "$PSScriptRoot\Turn.ps1" -Scene Turn
}
