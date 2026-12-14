# Runs one animation test and prints its animation times.
#     powershell -File run-animate.ps1 <exe in bin> <file in media> <log name> [qt version] [pause]
param([string] $exe, [string] $file, [string] $name, [string] $qt = "6.12.1",
      [string] $pause = "0")

$root = Split-Path -Parent $PSScriptRoot | Split-Path -Parent

$env:PATH = "C:\Qt\$qt\mingw_64\bin;$root\deploy;" + $env:PATH
$env:SK_PACE_LOG = "$PSScriptRoot\log\$name.txt"

$p = Start-Process -FilePath "$root\bin\$exe" -WorkingDirectory "$root\bin" -PassThru -Wait `
                   -ArgumentList "..\test\pacing\sky-animate.sky", `
                                 ("$PSScriptRoot/media/$file" -replace '\\', '/'), "pause=$pause" `
                   -RedirectStandardOutput "$PSScriptRoot\log\$name.out" `
                   -RedirectStandardError  "$PSScriptRoot\log\$name.err"

$lines = Get-Content "$PSScriptRoot\log\$name.out", "$PSScriptRoot\log\$name.err" |
         Select-String "ANIMATE"

$frames = (Select-String "^U" "$PSScriptRoot\log\$name.txt").Count

"{0} exit {1} video frames {2}" -f $name, $p.ExitCode, $frames
$lines | ForEach-Object { $_.Line -replace '.*ANIMATE ', '  ' } | Select-Object -Skip 2
