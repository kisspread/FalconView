param([ValidateRange(1,120)][int]$FPS=60,[ValidateSet(960,1280,1920)][int]$Width=1920,[switch]$Native)
$ErrorActionPreference='Stop'
Set-Location (Split-Path $PSScriptRoot)
$height=[int]($Width*9/16)
$raw=Join-Path $PWD 'Saved/Flight.bgra'
$target=Join-Path $PWD "Saved/Peregrine-UE-V4-$height-p$FPS.mp4"
if(Test-Path $raw){throw "Existing capture $raw"}
# Resolve from 1440p to suppress subpixel flicker while retaining feather and foliage detail.
$renderWidth=if($Native -or $Width -lt 1920){$Width}else{2560}
$renderHeight=[int]($renderWidth*9/16)
$size=4L*$renderWidth*$renderHeight*37*$FPS
if((Get-PSDrive -Name $PWD.Drive.Name).Free -lt ($size+1GB)){throw "Insufficient disk space"}
$editor = & "$PSScriptRoot/ResolveEditor.ps1"
& $editor "$PWD/FalconView.uproject" -game -RenderOffscreen -Unattended -NoLiveCoding -NoSplash -NoScreenMessages "-ResX=$renderWidth" "-ResY=$renderHeight" -windowed -ForceRes "-FlightFPS=$FPS" -Cinema -NoSound -stdout
if($LASTEXITCODE -or (Get-Item $raw).Length -ne $size){throw 'Incomplete UE capture'}
& ffmpeg -hide_banner -loglevel error -y -f rawvideo -pix_fmt bgra -s "${renderWidth}x$renderHeight" -framerate $FPS -i $raw -i Content/Falcon/soundtrack.wav -vf "scale=${Width}:${height}:flags=lanczos+accurate_rnd:out_color_matrix=bt709:out_range=limited,format=yuv420p" -colorspace bt709 -color_primaries bt709 -color_trc bt709 -c:v libx264 -preset veryfast -crf 14 -c:a aac -b:a 320k -movflags +faststart $target
if($LASTEXITCODE){throw 'Encoding failed'}
& ffmpeg -v error -xerror -i $target -f null -
if($LASTEXITCODE){throw 'Decode failed'}
& ffprobe -v error -show_entries stream=codec_name,width,height,r_frame_rate,nb_frames,duration,sample_rate,channels $target
Remove-Item -LiteralPath $raw
