param([string]$Compiler = "g++")
$ErrorActionPreference = "Stop"
$projectRoot = Split-Path $PSScriptRoot -Parent
Push-Location $projectRoot
try {
    $cxx = (Get-Command $Compiler -ErrorAction Stop).Source
    $cc = Join-Path (Split-Path $cxx) "gcc.exe"
    if (!(Test-Path $cc)) { throw "gcc.exe must be next to g++.exe; alternatively use CMake with Visual Studio." }
    New-Item -ItemType Directory -Force build,build/obj | Out-Null
    $common = @("context","init","input","monitor","platform","vulkan","window","egl_context","osmesa_context","null_init","null_monitor","null_window","null_joystick","win32_module","win32_time","win32_thread","win32_init","win32_joystick","win32_monitor","win32_window","wgl_context")
    foreach ($unit in $common) {
        $source = "third_party/glfw/src/$unit.c"
        $object = "build/obj/$unit.o"
        if (!(Test-Path $object) -or (Get-Item $source).LastWriteTime -gt (Get-Item $object).LastWriteTime) {
            & $cc -std=c99 -O2 -D_GLFW_WIN32 -Ithird_party/glfw/include -Ithird_party/glfw/src -c $source -o $object
            if ($LASTEXITCODE -ne 0) { throw "GLFW compilation failed: $unit" }
        }
    }
    & $cc -O2 -Ithird_party/glad/include -c third_party/glad/src/glad.c -o build/obj/glad.o
    if ($LASTEXITCODE -ne 0) { throw "GLAD compilation failed" }
    $objects = @(Get-ChildItem build/obj/*.o | ForEach-Object { $_.FullName })
    & $cxx -std=c++17 -O2 -Wall -Wextra -Wpedantic -Ithird_party/glad/include -Ithird_party/glfw/include -Ithird_party/glm src/main.cpp @objects -o build/QuietLevel.exe -static -lopengl32 -lgdi32 -luser32 -lshell32
    if ($LASTEXITCODE -ne 0) { throw "Application compilation failed" }
    Copy-Item shaders build -Recurse -Force
    Write-Host "Built: $projectRoot/build/QuietLevel.exe"
} finally { Pop-Location }
