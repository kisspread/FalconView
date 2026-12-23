$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot
$dir=Join-Path $root 'Saved/Sound'
New-Item -ItemType Directory -Force $dir | Out-Null
$editor=& "$PSScriptRoot/ResolveEditor.ps1"
& $editor "$root\FalconView.uproject" -run=DreamSFXGraphAssets "-SourceDir=$root\DSFX" "-RenderDir=$dir\Preview" "-Report=$dir\Graphs.json" "-AbsLog=$dir\Graphs.log" -unattended -nullrhi -nosound -nop4 -nosplash -NoLiveCoding
if ($LASTEXITCODE) {
    Select-String -Path "$dir\Graphs.log" -Pattern 'Error:|Fatal error|failed to load' | Select-Object -First 15
    throw "DreamSFX asset build failed ($LASTEXITCODE)"
}
Get-ChildItem "$dir\Preview" -Filter *.wav -Recurse | Select-Object Name,Length
