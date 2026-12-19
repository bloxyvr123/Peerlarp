param([string]$Python='python',[switch]$PackageOnly,[string]$Sdk=$env:XEDK,[string]$XexTool=$env:XEXTOOL)
$ErrorActionPreference='Stop'
$buildArgs=@((Join-Path $PSScriptRoot 'tools/build.py'))
if ($PackageOnly) {$buildArgs+='--package-only'}
else {$buildArgs+=@('--sdk',$Sdk,'--xextool',$XexTool)}
& $Python @buildArgs
if ($LASTEXITCODE -ne 0) {throw 'Release build failed.'}
