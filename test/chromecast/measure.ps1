# Chromecast test with its cost (see Sky/doc/chromecast.md): runs sky-cast.sky, then gives the
# CPU and memory of sky.exe between two times.
#
#   .\measure.ps1 -Video <file> [-Log <file>] [-Options local, ...] [-From 15] [-To 45]
#
# The log goes to the log folder next to this script by default.

param([Parameter(Mandatory)][string]$Video, [string]$Log = "$PSScriptRoot\log\measure.log",
      [string[]]$Options = @(), [int]$From = 15, [int]$To = 45,
      [string]$Qt = "C:\Qt\6.10.1\mingw_64\bin;C:\Qt\Tools\mingw1310_64\bin")

$env:PATH = "$Qt;" + $env:PATH

New-Item -ItemType Directory -Force (Split-Path $Log) | Out-Null

$bin = "$PSScriptRoot\..\..\bin"

$arguments = @("`"$PSScriptRoot\..\sky-cast.sky`"", "`"$Video`"") +
             ($Options | ForEach-Object { "`"$_`"" })

$p = Start-Process -FilePath "$bin\sky.exe" -ArgumentList $arguments -WorkingDirectory $bin `
                   -RedirectStandardOutput $Log -RedirectStandardError "$Log.err" -PassThru

function Test-Running
{
    if ($p.HasExited) { "sky.exe exited, see $Log"; exit 1 }
}

Start-Sleep -Seconds $From

Test-Running

$p.Refresh(); $c0 = $p.TotalProcessorTime.TotalSeconds; $t0 = Get-Date

Start-Sleep -Seconds ($To - $From)

Test-Running

$p.Refresh(); $c1 = $p.TotalProcessorTime.TotalSeconds; $t1 = Get-Date

$cores = [Environment]::ProcessorCount

$used = ($c1 - $c0) / ($t1 - $t0).TotalSeconds

"cpu: {0:N2} cores ({1:N1}% of {2}) | working set {3:N0} MB | private {4:N0} MB" -f $used,
    (100 * $used / $cores), $cores, ($p.WorkingSet64 / 1MB), ($p.PrivateMemorySize64 / 1MB)

Stop-Process -Id $p.Id -Force
