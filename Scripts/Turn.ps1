param([ValidateSet('Turn','Pilot','Explore')][string]$Scene='Turn')
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot
$dir=Join-Path $root 'Saved/Sound'
if(!(Test-Path "$dir\$Scene.wav")){throw 'Run Scripts/CheckSound.ps1 first.'}
$count=(Import-Csv "$dir\$Scene.csv").Count
$demo=if($Scene -eq 'Turn'){'-BoundaryDemo'}elseif($Scene -eq 'Explore'){'-ExploreDemo'}else{'-PilotDemo'}
$editor=& "$PSScriptRoot/ResolveEditor.ps1"
& $editor "$root\FalconView.uproject" -game -RenderOffscreen -windowed -ForceRes -ResX=1280 -ResY=720 -nosound -unattended -NoLiveCoding -nop4 -nosplash -NoScreenMessages -SoundFilm "-FlightFrames=$count" $demo "-AbsLog=$dir\$Scene.log" | Out-Null
if ($LASTEXITCODE -or !(Select-String -Path "$dir\$Scene.log" -SimpleMatch "FalconFilm frames=$count code=0 failed=0" -Quiet)) {throw 'Incomplete game capture'}
if ($Scene -eq 'Turn' -and !(Select-String -Path "$dir\$Scene.log" -Pattern 'FalconBox face=0 hits=1 ' -Quiet)){throw 'No reversal'}
if ($Scene -eq 'Explore' -and (Select-String -Path "$dir\$Scene.log" -Pattern 'FalconBox face=' -Quiet)){throw 'Unexpected wall contact'}
& ffmpeg -v error -xerror -i "$dir\$Scene.mp4" -f null -
if($LASTEXITCODE){throw 'Decoding failed'}
$streams=(& ffprobe -v error -show_streams -of json "$dir\$Scene.mp4" | ConvertFrom-Json).streams
if ($streams.Count -ne 2 -or $streams[0].nb_frames -ne $count -or [Math]::Abs([double]$streams[1].duration-$count/60.0) -gt .002){throw 'Unexpected timing'}
Select-String -Path "$dir\$Scene.log" -Pattern 'FalconBox|Peregrine complete|FalconFilm frames'
