# One process, twelve settled views. Uses the same geometry and DXR quality as the film.
$ErrorActionPreference='Stop'
Push-Location (Split-Path $PSScriptRoot)
try {
    $ue=& "$PSScriptRoot/ResolveEditor.ps1"
    $shots='Saved/Screenshots/WindowsEditor'
    $start=Get-Date
    & $ue "$PWD/FalconView.uproject" -game -RenderOffscreen -unattended -NoLiveCoding -NoSplash -NoScreenMessages -ResX=1920 -ResY=1080 -windowed -ForceRes -Cinema -FlightStudy -NoSound -stdout *> Saved/Study.log
    if($LASTEXITCODE){throw 'UE failed. See Saved/Study.log'}
    foreach($i in 0..11){
        $image=Get-Item -LiteralPath ("$shots/Study{0:D2}.png" -f $i)
        if($image.LastWriteTime -lt $start -or !$image.Length){throw "Missing new view $i"}
    }
    & ffmpeg -v error -y -i "$shots/Study%02d.png" -vf 'scale=640:360:flags=lanczos,tile=3x4:padding=3:color=0x111922' -frames:v 1 -q:v 1 Saved/Study.jpg
    if($LASTEXITCODE){throw 'Cannot assemble preview'}
    Get-Item Saved/Study.jpg
} finally {
    Pop-Location
}
