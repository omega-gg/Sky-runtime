# Runs one pacing test and prints its CPU time.
#     powershell -File run.ps1 <exe in bin> <file in media> <log name> [qt version]
param([string] $exe, [string] $file, [string] $name, [string] $qt = "6.12.1")

$root = Split-Path -Parent $PSScriptRoot | Split-Path -Parent

$env:PATH        = "C:\Qt\$qt\mingw_64\bin;$root\deploy;" + $env:PATH
$env:SK_PACE_LOG = "$PSScriptRoot\log\$name.txt"

$start = Get-Date

$p = Start-Process -FilePath "$root\bin\$exe" -WorkingDirectory "$root\bin" -PassThru -Wait `
                   -ArgumentList "..\test\pacing\sky-pacing.sky", ("$PSScriptRoot/media/$file" -replace '\\', '/') `
                   -RedirectStandardOutput "$PSScriptRoot\log\$name.out" `
                   -RedirectStandardError  "$PSScriptRoot\log\$name.err"

"{0} cpu {1:N2} s wall {2:N1} s exit {3}" -f $name, $p.TotalProcessorTime.TotalSeconds, `
                                             ((Get-Date) - $start).TotalSeconds, $p.ExitCode
