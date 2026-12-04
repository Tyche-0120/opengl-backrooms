$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path $PSScriptRoot -Parent
Push-Location $projectRoot
try {
    if (!(Test-Path build/QuietLevel.exe)) { throw 'Run scripts/build.ps1 first.' }
    $package = Join-Path $projectRoot 'output/QuietLevel-Windows'
    New-Item -ItemType Directory -Force $package | Out-Null
    Copy-Item build/QuietLevel.exe $package -Force
    Copy-Item shaders $package -Recurse -Force
    Copy-Item docs $package -Recurse -Force
    Get-ChildItem (Join-Path $package 'docs/screenshots') -Filter '*.ppm' | Remove-Item
    Copy-Item README.md,THIRD_PARTY.md $package -Force
    $licenses = Join-Path $package 'licenses'
    New-Item -ItemType Directory -Force $licenses | Out-Null
    Copy-Item third_party/glfw/LICENSE.md (Join-Path $licenses 'GLFW.txt') -Force
    Copy-Item third_party/glm/copying.txt (Join-Path $licenses 'GLM.txt') -Force
    Copy-Item third_party/glad/include/KHR/khrplatform.h (Join-Path $licenses 'KHR-platform.h') -Force
    $launcher = "@echo off`r`ncd /d `"%~dp0`"`r`nQuietLevel.exe %*`r`nif errorlevel 1 pause`r`n"
    Set-Content -LiteralPath (Join-Path $package 'run.bat') -Value $launcher -Encoding ascii
    Compress-Archive -Path $package -DestinationPath output/QuietLevel-Windows.zip -Force
    $source = @('src','shaders','scripts','docs','third_party','CMakeLists.txt','README.md','THIRD_PARTY.md','run.bat','.gitignore')
    Compress-Archive -Path $source -DestinationPath output/QuietLevel-Source.zip -Force
    Write-Host 'Created output/QuietLevel-Windows.zip and output/QuietLevel-Source.zip'
} finally { Pop-Location }
