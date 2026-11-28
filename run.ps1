# run.ps1 — builds the project with CMake + Ninja + MinGW and starts it.
#
#   .\run.ps1                      build, then open the GUI (CompilerStudio)
#   .\run.ps1 -Tests               build, then run all tests (core_tests, then runner_tests)
#   .\run.ps1 -BuildOnly           just build
#   .\run.ps1 -Clean               delete the build folder first
#
# If PowerShell refuses to run scripts:  powershell -ExecutionPolicy Bypass -File .\run.ps1

param(
    [switch]$Tests,
    [switch]$BuildOnly,
    [switch]$Clean
)

$ErrorActionPreference = "Stop"
$root = $PSScriptRoot
$build = Join-Path $root "build"

. (Join-Path $root "tools\env.ps1")
if (-not $QtKit -or -not $MinGWBin -or -not (Get-Command cmake -ErrorAction SilentlyContinue) -or
    -not (Get-Command ninja -ErrorAction SilentlyContinue)) {
    Show-Toolchain
    throw "Tools are missing. Run setup first:  powershell -ExecutionPolicy Bypass -File .\setup.ps1"
}

if ($Clean -and (Test-Path $build)) { Remove-Item -Recurse -Force $build }

# Configure once (or again when the build folder was made by another compiler).
if (-not (Test-Path (Join-Path $build "build.ninja"))) {
    if (Test-Path $build) { Remove-Item -Recurse -Force $build }
    $gxx = (Join-Path $MinGWBin "g++.exe") -replace '\\', '/'
    $qt = $QtKit -replace '\\', '/'
    cmake -S $root -B $build -G Ninja `
        -DCMAKE_BUILD_TYPE=RelWithDebInfo `
        -DCMAKE_CXX_COMPILER="$gxx" `
        -DCMAKE_PREFIX_PATH="$qt" `
        -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
    if ($LASTEXITCODE -ne 0) { throw "CMake configure failed." }
}

cmake --build $build
if ($LASTEXITCODE -ne 0) { throw "Build failed." }

if ($Tests) {
    & (Join-Path $build "core_tests.exe")
    $coreExit = $LASTEXITCODE
    # The runner tests compile and run real programs (g++, javac/java, dotnet, python); a
    # language whose toolchain is not installed is skipped. They need Qt, like the GUI.
    $runnerTests = Join-Path $build "runner_tests.exe"
    $runnerExit = 0
    if (Test-Path $runnerTests) {
        & $runnerTests
        $runnerExit = $LASTEXITCODE
    }
    exit $(if ($coreExit -ne 0) { $coreExit } else { $runnerExit })
}

# Copy the Qt DLLs (and, for the 3D explainer, the Qt Quick / Quick 3D / TextToSpeech DLLs
# and QML plugins) next to the .exe, so it also starts with a double-click or from the
# debugger. Done again whenever the .exe is newer than the last deployment, so a newly
# enabled Qt module is picked up. --qmldir lets windeployqt find the QML imports.
$exe = Join-Path $build "CompilerStudio.exe"
$stamp = Join-Path $build "deployed.stamp"
$qmlDir = Join-Path $root "src\explainer\qml"
$needsDeploy = -not (Test-Path (Join-Path $build "Qt6Core.dll")) -or -not (Test-Path $stamp) -or
               ((Get-Item $exe).LastWriteTime -gt (Get-Item $stamp).LastWriteTime)
if ($needsDeploy) {
    if (-not (Get-Command windeployqt -ErrorAction SilentlyContinue)) {
        throw "windeployqt was not found. Run setup.ps1 again, or add the Qt bin folder to PATH."
    }
    # Be explicit about the destination. Without --dir, windeployqt can resolve
    # the output relative to the current shell instead of the executable folder.
    $deployArgs = @("--dir", $build, "--no-translations", "--no-system-d3d-compiler", "--no-opengl-sw")
    if (Test-Path $qmlDir) { $deployArgs += @("--qmldir", $qmlDir) }
    windeployqt @deployArgs $exe | Out-Null
    if ($LASTEXITCODE -ne 0 -or -not (Test-Path (Join-Path $build "Qt6Core.dll"))) {
        throw "Qt deployment failed: Qt6Core.dll was not created next to CompilerStudio.exe."
    }
    Set-Content -Path $stamp -Value (Get-Date -Format o) -Encoding ascii
}
if ($BuildOnly) { return }
Start-Process $exe -WorkingDirectory $root
