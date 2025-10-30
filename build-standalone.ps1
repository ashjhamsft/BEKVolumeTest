# PowerShell build script for BEK Volume Test
# This version automatically finds and loads Visual Studio environment

param(
    [ValidateSet("Debug", "Release")]
    [string]$Configuration = "Debug"
)

Write-Host "=== Building BEK Volume Test ===" -ForegroundColor Cyan
Write-Host ""

# Function to find Visual Studio installation
function Find-VSInstallation {
    $vsWherePath = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    
    if (Test-Path $vsWherePath) {
        $vsPath = & $vsWherePath -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
        if ($vsPath) {
            return $vsPath
        }
    }
    
    # Fallback: Check common installation paths
    $commonPaths = @(
        "${env:ProgramFiles}\Microsoft Visual Studio\2022\Enterprise",
        "${env:ProgramFiles}\Microsoft Visual Studio\2022\Professional",
        "${env:ProgramFiles}\Microsoft Visual Studio\2022\Community",
        "${env:ProgramFiles(x86)}\Microsoft Visual Studio\2019\Enterprise",
        "${env:ProgramFiles(x86)}\Microsoft Visual Studio\2019\Professional",
        "${env:ProgramFiles(x86)}\Microsoft Visual Studio\2019\Community"
    )
    
    foreach ($path in $commonPaths) {
        if (Test-Path "$path\VC\Auxiliary\Build\vcvars64.bat") {
            return $path
        }
    }
    
    return $null
}

# Check if we're already in VS environment
if (-not $env:VSINSTALLDIR) {
    Write-Host "Visual Studio environment not detected. Searching for Visual Studio..." -ForegroundColor Yellow
    
    $vsPath = Find-VSInstallation
    
    if (-not $vsPath) {
        Write-Host ""
        Write-Host "ERROR: Could not find Visual Studio installation!" -ForegroundColor Red
        Write-Host ""
        Write-Host "Please either:" -ForegroundColor Yellow
        Write-Host "  1. Run this from Developer PowerShell/Command Prompt for Visual Studio, OR" -ForegroundColor Yellow
        Write-Host "  2. Install Visual Studio with C++ Desktop Development workload" -ForegroundColor Yellow
        Write-Host ""
        exit 1
    }
    
    Write-Host "Found Visual Studio at: $vsPath" -ForegroundColor Green
    Write-Host ""
    
    # Initialize VS environment in current PowerShell session
    Write-Host "Initializing Visual Studio environment..." -ForegroundColor Yellow
    $vsDevCmd = "$vsPath\Common7\Tools\Launch-VsDevShell.ps1"
    
    if (Test-Path $vsDevCmd) {
        & $vsDevCmd -Arch amd64 -HostArch amd64 -SkipAutomaticLocation
    } else {
        # Fallback to vcvars64.bat
        $vcvarsPath = "$vsPath\VC\Auxiliary\Build\vcvars64.bat"
        cmd /c "`"$vcvarsPath`" && set" | ForEach-Object {
            if ($_ -match "^(.*?)=(.*)$") {
                Set-Content "env:\$($matches[1])" $matches[2]
            }
        }
    }
    
    Write-Host "Environment initialized." -ForegroundColor Green
    Write-Host ""
}

# Create output directory
if (-not (Test-Path "bin")) {
    New-Item -ItemType Directory -Path "bin" | Out-Null
}

# Build
Write-Host "Compiling main.cpp..." -ForegroundColor Green

$compilerFlags = @(
    "/nologo",
    "/EHsc",
    "/W3",
    "/std:c++17",
    "/D_CONSOLE",
    "/DUNICODE",
    "/D_UNICODE",
    "/Fo:bin\",
    "/Fe:bin\BEKVolumeTest.exe"
)

if ($Configuration -eq "Debug") {
    $compilerFlags += "/Zi", "/Od", "/D_DEBUG"
} else {
    $compilerFlags += "/O2", "/DNDEBUG"
}

$linkerFlags = @(
    "/link",
    "virtdisk.lib",
    "kernel32.lib",
    "user32.lib",
    "advapi32.lib"
)

& cl.exe @compilerFlags main.cpp @linkerFlags

if ($LASTEXITCODE -eq 0) {
    Write-Host ""
    Write-Host "=== BUILD SUCCESSFUL ===" -ForegroundColor Green
    Write-Host ""
    Write-Host "Output: bin\BEKVolumeTest.exe" -ForegroundColor Cyan
    Write-Host ""
    Write-Host "To run the test (requires Administrator):" -ForegroundColor Yellow
    Write-Host "  .\bin\BEKVolumeTest.exe" -ForegroundColor Gray
    Write-Host ""
    Write-Host "Or right-click bin\BEKVolumeTest.exe and select 'Run as administrator'" -ForegroundColor Yellow
    Write-Host ""
} else {
    Write-Host ""
    Write-Host "=== BUILD FAILED ===" -ForegroundColor Red
    Write-Host "Exit code: $LASTEXITCODE" -ForegroundColor Red
    Write-Host ""
    Write-Host "Troubleshooting:" -ForegroundColor Yellow
    Write-Host "  - Ensure Visual Studio is installed with C++ Desktop Development workload" -ForegroundColor Gray
    Write-Host "  - Try running from Developer PowerShell for Visual Studio" -ForegroundColor Gray
    Write-Host "  - Check that Windows SDK is installed" -ForegroundColor Gray
    Write-Host ""
    exit $LASTEXITCODE
}
