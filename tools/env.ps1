# env.ps1 — finds Qt, the MinGW compiler, CMake and Ninja on this PC and puts them on the PATH
# of the current PowerShell session. Used by setup.ps1, run.ps1 and the VS Code tasks.
# Usage:  . .\tools\env.ps1      (note the dot: it changes the current session)

function Find-QtKit {
    # Newest "6.x.y\mingw_64" folder under the usual Qt install roots.
    $roots = @("C:\Qt", "$env:USERPROFILE\Qt", "D:\Qt") | Where-Object { Test-Path $_ }
    $kits = foreach ($root in $roots) {
        Get-ChildItem $root -Directory -ErrorAction SilentlyContinue |
            Where-Object { $_.Name -match '^6\.\d+\.\d+$' } |
            ForEach-Object { Join-Path $_.FullName "mingw_64" } |
            Where-Object { Test-Path (Join-Path $_ "bin\qmake.exe") }
    }
    $kits | Sort-Object { [version](Split-Path (Split-Path $_ -Parent) -Leaf) } -Descending |
        Select-Object -First 1
}

function Find-MinGW {
    $roots = @("C:\Qt\Tools", "$env:USERPROFILE\Qt\Tools", "D:\Qt\Tools") | Where-Object { Test-Path $_ }
    $found = foreach ($root in $roots) {
        Get-ChildItem $root -Directory -Filter "mingw*_64" -ErrorAction SilentlyContinue |
            Where-Object { Test-Path (Join-Path $_.FullName "bin\g++.exe") }
    }
    $found | Sort-Object Name -Descending | Select-Object -First 1 |
        ForEach-Object { Join-Path $_.FullName "bin" }
}

function Find-Python {
    foreach ($name in @("python", "py")) {
        $cmd = Get-Command $name -ErrorAction SilentlyContinue
        if ($cmd -and $cmd.Source -notmatch "WindowsApps") { return $cmd.Source }
    }
    foreach ($path in @("$env:USERPROFILE\anaconda3\python.exe", "$env:LOCALAPPDATA\Programs\Python\Python312\python.exe",
                        "$env:LOCALAPPDATA\Programs\Python\Python311\python.exe")) {
        if (Test-Path $path) { return $path }
    }
    return $null
}

function Find-PipToolDir([string]$python, [string]$module, [string]$attribute) {
    # The pip packages "cmake" and "ninja" know where their .exe lives.
    if (-not $python) { return $null }
    try {
        # Windows PowerShell turns a native program's stderr into an error, so relax it here:
        # "module not found" simply means the tool is not installed yet.
        $ErrorActionPreference = "Continue"
        $dir = & $python -c "import $module; print($module.$attribute)" 2>$null
    } catch {
        return $null
    }
    if ($LASTEXITCODE -eq 0 -and $dir -and (Test-Path $dir.Trim())) { return $dir.Trim() }
    return $null
}

$QtKit = Find-QtKit
$MinGWBin = Find-MinGW
$Python = Find-Python

$extra = @()
if ($QtKit)    { $extra += Join-Path $QtKit "bin" }
if ($MinGWBin) { $extra += $MinGWBin }
foreach ($tool in @(@("cmake", "CMAKE_BIN_DIR"), @("ninja", "BIN_DIR"))) {
    if (-not (Get-Command $tool[0] -ErrorAction SilentlyContinue)) {
        $dir = Find-PipToolDir $Python $tool[0] $tool[1]
        if ($dir) { $extra += $dir }
    }
}
foreach ($dir in @("C:\Qt\Tools\CMake_64\bin", "C:\Qt\Tools\Ninja")) {
    if ((Test-Path $dir) -and -not (Get-Command (Split-Path $dir -Leaf) -ErrorAction SilentlyContinue)) { $extra += $dir }
}
if ($extra.Count -gt 0) { $env:PATH = ($extra -join ";") + ";" + $env:PATH }

function Show-Toolchain {
    $rows = @(
        @("Qt kit",  $QtKit),
        @("MinGW",   $MinGWBin),
        @("cmake",   (Get-Command cmake -ErrorAction SilentlyContinue).Source),
        @("ninja",   (Get-Command ninja -ErrorAction SilentlyContinue).Source),
        @("python",  $Python)
    )
    foreach ($row in $rows) {
        $value = if ($row[1]) { $row[1] } else { "NOT FOUND" }
        $color = if ($row[1]) { "Green" } else { "Yellow" }
        Write-Host ("  {0,-7} {1}" -f $row[0], $value) -ForegroundColor $color
    }
}
