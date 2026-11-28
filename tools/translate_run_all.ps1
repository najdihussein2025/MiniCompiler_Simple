# translate_run_all.ps1 - runs every example of the GUI's sample list through
#   minicc --translate-run <file> --from X --to Y
# in all 12 directions (4 source languages x 3 targets) and reports which ones print the same
# output as the original program. The e... samples are left out: they are meant to fail.
#
#   powershell -ExecutionPolicy Bypass -File .\tools\translate_run_all.ps1
#   ... -Build build-run          use another build folder (default: build)
#   ... -Report report.md         also write the table as Markdown
#   ... -Verbose                  print minicc's whole output for every mismatch
#
# Needs g++, javac/java, dotnet and python; a direction whose toolchain is missing is reported
# as "not run". Exit code 0 when every direction matched.

param(
    [string]$Build = "build",
    [string]$Report = "",
    [switch]$Verbose
)

$ErrorActionPreference = "Stop"
$root = Split-Path $PSScriptRoot -Parent
. (Join-Path $root "tools\env.ps1")   # Qt's bin folder on the PATH, for Qt6Core.dll
$minicc = Join-Path (Join-Path $root $Build) "minicc.exe"
if (-not (Test-Path $minicc)) { throw "minicc not found at $minicc. Build first: .\run.ps1 -BuildOnly" }

$samples = Join-Path $root "tests\samples"
$languages = [ordered]@{
    cpp  = @{ Name = "C++";    Dir = $samples;                         Ext = "cpp"  }
    java = @{ Name = "Java";   Dir = (Join-Path $samples "java");      Ext = "java" }
    cs   = @{ Name = "C#";     Dir = (Join-Path $samples "csharp");    Ext = "cs"   }
    py   = @{ Name = "Python"; Dir = (Join-Path $samples "python");    Ext = "py"   }
}

$rows = @()
$total = 0; $matched = 0
$started = Get-Date
foreach ($from in $languages.Keys) {
    $files = Get-ChildItem $languages[$from].Dir -Filter "*.$($languages[$from].Ext)" |
             Where-Object { $_.Name -match '^\d' } | Sort-Object Name
    foreach ($to in $languages.Keys) {
        if ($to -eq $from) { continue }
        $direction = "$($languages[$from].Name) -> $($languages[$to].Name)"
        $results = @()
        foreach ($file in $files) {
            # minicc picks <name>.stdin next to the sample by itself.
            # Windows PowerShell turns a native program's stderr (minicc prints the compiler's
            # warnings there) into errors: relax that for the call.
            $ErrorActionPreference = "Continue"
            $output = & $minicc --translate-run $file.FullName --from $from --to $to 2>&1 | Out-String
            $code = $LASTEXITCODE
            $ErrorActionPreference = "Stop"
            $verdict = switch ($code) { 0 { "match" } 1 { "DIFFER" } 2 { "translation failed" } default { "not run" } }
            $total++
            if ($code -eq 0) { $matched++ }
            $results += [pscustomobject]@{ File = $file.Name; Verdict = $verdict }
            if ($code -ne 0) {
                Write-Host ("  {0,-22} {1,-20} {2}" -f $direction, $file.Name, $verdict) -ForegroundColor Yellow
                if ($Verbose) { Write-Host $output }
            }
        }
        $ok = @($results | Where-Object Verdict -eq "match").Count
        $bad = @($results | Where-Object Verdict -ne "match" | ForEach-Object { "$($_.File) ($($_.Verdict))" })
        $colour = if ($ok -eq $results.Count) { "Green" } else { "Red" }
        Write-Host ("{0,-18} {1,2}/{2,-2} match" -f $direction, $ok, $results.Count) -ForegroundColor $colour
        $rows += [pscustomobject]@{ Direction = $direction; Matched = $ok; Total = $results.Count;
                                    Problems = ($bad -join ", ") }
    }
}

$seconds = [int]((Get-Date) - $started).TotalSeconds
Write-Host ""
Write-Host ("{0} of {1} runs matched in all 12 directions ({2} s)." -f $matched, $total, $seconds) `
    -ForegroundColor $(if ($matched -eq $total) { "Green" } else { "Red" })

if ($Report) {
    $lines = @("| Direction | Match | Problems |", "|---|---|---|")
    foreach ($row in $rows) {
        $problems = if ($row.Problems) { $row.Problems } else { "-" }
        $lines += "| $($row.Direction) | $($row.Matched)/$($row.Total) | $problems |"
    }
    $lines += ""
    $lines += "$matched of $total runs matched."
    Set-Content -Path $Report -Value $lines -Encoding utf8
    Write-Host "Report written to $Report"
}
exit $(if ($matched -eq $total) { 0 } else { 1 })
