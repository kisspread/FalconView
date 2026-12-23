$engineRoot = & "$PSScriptRoot\ResolveEngine.cmd" print
if ($LASTEXITCODE -ne 0 -or !$engineRoot) { throw 'Unable to find Unreal Engine.' }
$editorPath = Join-Path $engineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
if (!(Test-Path -LiteralPath $editorPath -PathType Leaf)) { throw "Missing $editorPath" }
$editorPath
