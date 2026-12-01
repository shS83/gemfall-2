[CmdletBinding()]
param(
    [string]$Msys2Root = $env:MSYS2_ROOT
)

$ErrorActionPreference = 'Stop'

$ProjectRoot = Split-Path -Parent $MyInvocation.MyCommand.Path

if ([string]::IsNullOrWhiteSpace($Msys2Root)) {
    $PossibleRoots = @(
        'C:\msys64',
        'C:\msys2',
        'C:\tools\msys64'
    )

    foreach ($PossibleRoot in $PossibleRoots) {
        $CandidateCompiler = Join-Path $PossibleRoot 'ucrt64\bin\g++.exe'
        if (Test-Path -LiteralPath $CandidateCompiler) {
            $Msys2Root = $PossibleRoot
            break
        }
    }
}

if ([string]::IsNullOrWhiteSpace($Msys2Root)) {
    throw 'MSYS2 was not found. Set MSYS2_ROOT or pass -Msys2Root.'
}

$UcrtRoot = Join-Path $Msys2Root 'ucrt64'
$UcrtBin = Join-Path $UcrtRoot 'bin'
$MsysUsrBin = Join-Path $Msys2Root 'usr\bin'

$Cmake = Join-Path $UcrtBin 'cmake.exe'
$Ninja = Join-Path $UcrtBin 'ninja.exe'
$CxxCompiler = Join-Path $UcrtBin 'g++.exe'
$Objdump = Join-Path $UcrtBin 'objdump.exe'
$MsysTar = Join-Path $MsysUsrBin 'tar.exe'

$InnoCompiler = $env:INNO_SETUP_COMPILER
if ([string]::IsNullOrWhiteSpace($InnoCompiler)) {
    $InnoCommand = Get-Command 'ISCC.exe' -ErrorAction SilentlyContinue
    if ($InnoCommand) {
        $InnoCompiler = $InnoCommand.Source
    }
}

if ([string]::IsNullOrWhiteSpace($InnoCompiler)) {
    $PossibleInnoCompilers = @(
        (Join-Path $env:ProgramFiles 'Inno Setup 6\ISCC.exe'),
        (Join-Path ${env:ProgramFiles(x86)} 'Inno Setup 6\ISCC.exe')
    )

    foreach ($PossibleInnoCompiler in $PossibleInnoCompilers) {
        if (Test-Path -LiteralPath $PossibleInnoCompiler) {
            $InnoCompiler = $PossibleInnoCompiler
            break
        }
    }
}

if ([string]::IsNullOrWhiteSpace($InnoCompiler) -or
    -not (Test-Path -LiteralPath $InnoCompiler)) {
    throw 'Inno Setup 6 was not found. Install it or set INNO_SETUP_COMPILER to ISCC.exe.'
}

foreach ($RequiredFile in @($Cmake, $Ninja, $CxxCompiler, $Objdump, $MsysTar)) {
    if (-not (Test-Path -LiteralPath $RequiredFile)) {
        throw "Required UCRT64 tool is missing: $RequiredFile"
    }
}

$env:MSYSTEM = 'UCRT64'
$env:MINGW_PREFIX = '/ucrt64'
$env:MSYS2_PATH_TYPE = 'inherit'
$env:PATH = "$UcrtBin;$MsysUsrBin;$env:PATH"

$ProjectFile = Join-Path $ProjectRoot 'CMakeLists.txt'
$VersionMatch = Select-String -Path $ProjectFile `
    -Pattern '^set\(GEMFALL_RELEASE_VERSION "([^"]+)"\)'
if (-not $VersionMatch) {
    throw 'Could not read the project version from CMakeLists.txt.'
}

$ProjectVersion = $VersionMatch.Matches[0].Groups[1].Value
$PackageName = "gemfall2-$ProjectVersion-windows-ucrt64"
$BuildDirectory = Join-Path $ProjectRoot 'build-windows-ucrt64'
$DistributionDirectory = Join-Path $ProjectRoot 'dist-windows'
$ZipArchive = Join-Path $DistributionDirectory "$PackageName.zip"
$GzipArchive = Join-Path $DistributionDirectory "$PackageName.tar.gz"
$InstallerExecutable = Join-Path $DistributionDirectory `
    "gemfall2-$ProjectVersion-windows-ucrt64-setup.exe"
$InstallerScript = Join-Path $ProjectRoot 'installer\gemfall2.iss'
$TemporaryRoot = Join-Path ([System.IO.Path]::GetTempPath()) "gemfall2-$([guid]::NewGuid().ToString('N'))"
$PackageDirectory = Join-Path $TemporaryRoot $PackageName

New-Item -ItemType Directory -Path $DistributionDirectory -Force | Out-Null
New-Item -ItemType Directory -Path $TemporaryRoot -Force | Out-Null

function Invoke-CheckedCommand {
    param(
        [Parameter(Mandatory = $true)]
        [string]$CommandPath,

        [Parameter(Mandatory = $true)]
        [string[]]$Arguments,

        [Parameter(Mandatory = $true)]
        [string]$Description
    )

    Write-Host $Description
    & $CommandPath @Arguments

    if ($LASTEXITCODE -ne 0) {
        throw "$Description failed with exit code $LASTEXITCODE."
    }
}

function Test-WindowsSystemDll {
    param(
        [Parameter(Mandatory = $true)]
        [string]$DllName
    )

    if ($DllName -match '^(api-ms-win-|ext-ms-win-)') {
        return $true
    }

    $SystemDll = Join-Path (Join-Path $env:WINDIR 'System32') $DllName
    return Test-Path -LiteralPath $SystemDll
}

try {
    $ConfigureArguments = @(
        '-S', $ProjectRoot,
        '-B', $BuildDirectory,
        '-G', 'Ninja',
        '-DCMAKE_BUILD_TYPE=Release',
        "-DCMAKE_CXX_COMPILER=$CxxCompiler",
        "-DCMAKE_MAKE_PROGRAM=$Ninja",
        "-DCMAKE_PREFIX_PATH=$UcrtRoot"
    )

    Invoke-CheckedCommand $Cmake $ConfigureArguments 'Configuring Gemfall 2 for MSYS2 UCRT64...'

    $BuildArguments = @(
        '--build', $BuildDirectory,
        '--target', 'gemfall2',
        '--parallel'
    )
    Invoke-CheckedCommand $Cmake $BuildArguments 'Building Gemfall 2...'

    $InstallArguments = @(
        '--install', $BuildDirectory,
        '--prefix', $PackageDirectory
    )
    Invoke-CheckedCommand $Cmake $InstallArguments 'Installing files into the package directory...'

    $ApplicationBin = Join-Path $PackageDirectory 'bin'
    $Executable = Join-Path $ApplicationBin 'gemfall2.exe'
    if (-not (Test-Path -LiteralPath $Executable)) {
        throw "The installed executable was not found: $Executable"
    }

    $InstallGuide = @"
Gemfall 2 for Windows (MSYS2 UCRT64)
====================================

Run the game with bin\gemfall2.exe. The package includes the game assets and
the non-Windows DLL dependencies from the MSYS2 UCRT64 environment.

The archive is built for 64-bit Windows using the UCRT64 toolchain.
"@
    Set-Content -LiteralPath (Join-Path $PackageDirectory 'INSTALL-WINDOWS.txt') `
        -Value $InstallGuide -Encoding UTF8

    Write-Host 'Collecting required UCRT64 runtime DLLs...'
    $FilesToInspect = [System.Collections.Generic.Queue[string]]::new()
    $InspectedFiles = [System.Collections.Generic.HashSet[string]]::new(
        [System.StringComparer]::OrdinalIgnoreCase
    )
    $FilesToInspect.Enqueue($Executable)

    while ($FilesToInspect.Count -gt 0) {
        $CurrentFile = $FilesToInspect.Dequeue()
        if (-not $InspectedFiles.Add($CurrentFile)) {
            continue
        }

        $ImportLines = & $Objdump -p $CurrentFile 2>&1
        if ($LASTEXITCODE -ne 0) {
            throw "Could not inspect DLL imports in $CurrentFile."
        }

        foreach ($Line in $ImportLines) {
            if ($Line -notmatch '^\s*DLL Name:\s*(?<Name>.+?)\s*$') {
                continue
            }

            $DllName = $Matches.Name
            $UcrtDll = Join-Path $UcrtBin $DllName

            if (Test-Path -LiteralPath $UcrtDll) {
                $DestinationDll = Join-Path $ApplicationBin $DllName
                if (-not (Test-Path -LiteralPath $DestinationDll)) {
                    Copy-Item -LiteralPath $UcrtDll -Destination $DestinationDll
                    $FilesToInspect.Enqueue($UcrtDll)
                }
                continue
            }

            if (Test-WindowsSystemDll $DllName) {
                continue
            }

            throw "Could not find required DLL '$DllName' in UCRT64 or Windows System32."
        }
    }

    if (Test-Path -LiteralPath $ZipArchive) {
        Remove-Item -LiteralPath $ZipArchive -Force
    }
    Compress-Archive -Path $PackageDirectory -DestinationPath $ZipArchive `
        -CompressionLevel Optimal

    $TarArguments = @(
        '-czf', $GzipArchive,
        '-C', $TemporaryRoot,
        $PackageName
    )
    Invoke-CheckedCommand $MsysTar $TarArguments 'Creating the gzip archive...'

    $InstallerArguments = @(
        "/DAppVersion=$ProjectVersion",
        "/DSourceDir=$PackageDirectory",
        "/DOutputDir=$DistributionDirectory",
        $InstallerScript
    )
    Invoke-CheckedCommand $InnoCompiler $InstallerArguments `
        'Creating the Inno Setup installer...'

    Write-Host ''
    Write-Host 'Created Windows packages:'
    Write-Host "  $ZipArchive"
    Write-Host "  $GzipArchive"
    Write-Host "  $InstallerExecutable"
}
finally {
    if (Test-Path -LiteralPath $TemporaryRoot) {
        Remove-Item -LiteralPath $TemporaryRoot -Recurse -Force
    }
}
