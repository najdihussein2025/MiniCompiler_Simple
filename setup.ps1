# setup.ps1 — one-time setup on Windows. Installs what the project needs if it is missing
# (Qt 6.8.3 for MinGW, the MinGW 13.1 compiler, CMake, Ninja) and configures VS Code.
#
# Run from the project folder:
#     powershell -ExecutionPolicy Bypass -File .\setup.ps1
#
# Qt is installed with "aqtinstall" (a Python tool that downloads the official Qt packages,
# no Qt account needed) into C:\Qt. If you already installed Qt with the Qt installer,
# nothing is downloaded: the script finds it.

$ErrorActionPreference = "Stop"
$root = $PSScriptRoot
$QtVersion = "6.8.3"

. (Join-Path $root "tools\env.ps1")

function Install-WithPip([string[]]$packages) {
    if (-not $Python) {
        throw "Python was not found. Install Python from python.org (tick 'Add to PATH') or install Qt with the Qt Online Installer, then run this script again."
    }
    Write-Host "Installing with pip: $($packages -join ', ')" -ForegroundColor Cyan
    & $Python -m pip install --upgrade --quiet @packages
    if ($LASTEXITCODE -ne 0) { throw "pip install failed." }
}

# 1. Qt + MinGW
if (-not $QtKit -or -not $MinGWBin) {
    Install-WithPip @("aqtinstall")
    if (-not $QtKit) {
        Write-Host "Downloading Qt $QtVersion for MinGW into C:\Qt (a few hundred MB, please wait)..." -ForegroundColor Cyan
        & $Python -m aqt install-qt windows desktop $QtVersion win64_mingw -O C:\Qt
        if ($LASTEXITCODE -ne 0) { throw "Qt download failed. Check your internet connection and run setup.ps1 again." }
    }
    if (-not $MinGWBin) {
        Write-Host "Downloading the MinGW 13.1 compiler into C:\Qt\Tools..." -ForegroundColor Cyan
        & $Python -m aqt install-tool windows desktop tools_mingw1310 qt.tools.win64_mingw1310 -O C:\Qt
        if ($LASTEXITCODE -ne 0) { throw "MinGW download failed. Check your internet connection and run setup.ps1 again." }
    }
}

# 2. CMake + Ninja (pip packages ship ready-made .exe files)
$missing = @("cmake", "ninja") | Where-Object { -not (Get-Command $_ -ErrorAction SilentlyContinue) }
if ($missing.Count -gt 0) { Install-WithPip $missing }

# Look again now that everything is installed.
. (Join-Path $root "tools\env.ps1")
Write-Host "`nToolchain:" -ForegroundColor Cyan
Show-Toolchain
if (-not $QtKit -or -not $MinGWBin -or -not (Get-Command cmake -ErrorAction SilentlyContinue) -or
    -not (Get-Command ninja -ErrorAction SilentlyContinue)) {
    throw "Something is still missing (see NOT FOUND above)."
}

# 3. VS Code settings with the real paths of this PC
$qtBin = Join-Path $QtKit "bin"
$cmakeDir = Split-Path (Get-Command cmake).Source -Parent
$ninjaDir = Split-Path (Get-Command ninja).Source -Parent
$toolPath = "$qtBin;$MinGWBin;$cmakeDir;$ninjaDir"

$settings = [ordered]@{
    "terminal.integrated.env.windows" = @{ "PATH" = "$toolPath;`${env:PATH}" }
    "C_Cpp.default.compileCommands"   = "`${workspaceFolder}/build/compile_commands.json"
    "C_Cpp.default.cppStandard"       = "c++17"
    "cmake.configureOnOpen"           = $false
    "files.associations"              = @{ "*.qrc" = "xml" }
}
$launch = [ordered]@{
    "version" = "0.2.0"
    "configurations" = @(
        [ordered]@{
            "name" = "Debug CompilerStudio"
            "type" = "cppdbg"
            "request" = "launch"
            "program" = "`${workspaceFolder}/build/CompilerStudio.exe"
            "cwd" = "`${workspaceFolder}"
            "environment" = @(@{ "name" = "PATH"; "value" = "$toolPath;`${env:PATH}" })
            "MIMode" = "gdb"
            "miDebuggerPath" = (Join-Path $MinGWBin "gdb.exe")
            "preLaunchTask" = "Build"
        }
    )
}
$vscode = Join-Path $root ".vscode"
New-Item -ItemType Directory -Force -Path $vscode | Out-Null
$utf8 = New-Object System.Text.UTF8Encoding($false)
[IO.File]::WriteAllText((Join-Path $vscode "settings.json"), ($settings | ConvertTo-Json -Depth 6), $utf8)
[IO.File]::WriteAllText((Join-Path $vscode "launch.json"), ($launch | ConvertTo-Json -Depth 6), $utf8)
Copy-Item (Join-Path $root "tools\vscode\tasks.json") (Join-Path $vscode "tasks.json") -Force
Copy-Item (Join-Path $root "tools\vscode\extensions.json") (Join-Path $vscode "extensions.json") -Force
Write-Host "`nWrote .vscode\settings.json, launch.json, tasks.json and extensions.json" -ForegroundColor Green

# 4. VS Code extension for C++ (IntelliSense + debugger), if the 'code' command exists
if (Get-Command code -ErrorAction SilentlyContinue) {
    code --install-extension ms-vscode.cpptools --force | Out-Null
    Write-Host "Installed the VS Code C/C++ extension." -ForegroundColor Green
}

Write-Host "`nDone. Now run:  .\run.ps1   (or press Ctrl+Shift+B in VS Code)" -ForegroundColor Green
Write-Host "Close and reopen the VS Code terminal so it picks up the new PATH." -ForegroundColor Green
