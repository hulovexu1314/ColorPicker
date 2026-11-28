param(
    [string]$QtRoot = (Join-Path $PSScriptRoot 'build-qt-static\install'),
    [string]$QtTools = 'D:\qt\Tools',
    [string]$MinGwRoot = (Join-Path $QtTools 'mingw1310_64'),
    [string]$UpxPath,
    [switch]$RunTests
)

$ErrorActionPreference = 'Stop'
$qtConfig = Join-Path $QtRoot 'lib\cmake\Qt6\Qt6Config.cmake'
if (-not (Test-Path -LiteralPath $qtConfig -PathType Leaf)) {
    throw "QtRoot must point to an installed static Qt SDK. Missing: $qtConfig"
}
$QtRoot = (Resolve-Path -LiteralPath $QtRoot).Path
if ($UpxPath) { $UpxPath = (Resolve-Path -LiteralPath $UpxPath).Path }

$cmake = Join-Path $QtTools 'CMake_64\bin\cmake.exe'
$ctest = Join-Path $QtTools 'CMake_64\bin\ctest.exe'
$ninja = Join-Path $QtTools 'Ninja\ninja.exe'
$mingwBin = Join-Path $MinGwRoot 'bin'
$compiler = Join-Path $mingwBin 'g++.exe'
$objdump = Join-Path $mingwBin 'objdump.exe'
$testOption = if ($RunTests) { 'ON' } else { 'OFF' }

$previousPath = $env:PATH
$previousPluginPath = $env:QT_PLUGIN_PATH
$previousQpaPluginPath = $env:QT_QPA_PLATFORM_PLUGIN_PATH
$previousPlatform = $env:QT_QPA_PLATFORM
$previousLocation = (Get-Location).Path
$mappedDrive = $null
try {
    $sourceDir = $PSScriptRoot
    $buildName = 'app'
    if ($sourceDir -match '[^\x00-\x7f]') {
        $drive = @('Z:', 'Y:', 'X:', 'W:', 'V:', 'U:') |
            Where-Object { -not (Test-Path -LiteralPath "$_\") } | Select-Object -First 1
        if (-not $drive) { throw 'Could not find an unused drive letter for the project path.' }
        subst.exe $drive $sourceDir
        if ($LASTEXITCODE -ne 0) { throw 'Could not map an ASCII path for the project.' }
        $mappedDrive = $drive
        $sourceDir = "$drive/"
        $buildName = 'app-' + $drive.TrimEnd(':')
        $workspacePrefix = $PSScriptRoot.TrimEnd('\') + '\'
        if ($QtRoot.StartsWith($workspacePrefix, [StringComparison]::OrdinalIgnoreCase)) {
            $QtRoot = Join-Path $sourceDir $QtRoot.Substring($workspacePrefix.Length)
        }
    }
    $buildDir = Join-Path $sourceDir "build-qt-static\$buildName"
    $configureArgs = @(
        '-S', $sourceDir, '-B', $buildDir, '-G', 'Ninja',
        "-DCMAKE_MAKE_PROGRAM=$ninja", "-DCMAKE_CXX_COMPILER=$compiler",
        "-DCMAKE_PREFIX_PATH=$QtRoot", '-DCMAKE_BUILD_TYPE=MinSizeRel',
        '-DCOLORPICKER_STATIC_WINDOWS=ON', "-DCOLORPICKER_BUILD_TESTS=$testOption"
    )
    $env:PATH = "$mingwBin;$previousPath"
    Set-Location -LiteralPath $sourceDir
    & $cmake @configureArgs
    if ($LASTEXITCODE -ne 0) { throw "Static configuration failed with exit code $LASTEXITCODE." }

    & $cmake --build $buildDir --parallel
    if ($LASTEXITCODE -ne 0) { throw 'Static build failed.' }

    $exePath = Join-Path $buildDir 'ColorPicker.exe'
    $headers = & $objdump -p $exePath
    if ($LASTEXITCODE -ne 0) { throw 'Could not inspect the executable imports.' }
    if (-not ($headers -match 'file format pei-x86-64')) { throw 'The executable is not Windows x64.' }
    $systemDir = Join-Path $env:SystemRoot 'System32'
    $imports = @($headers | ForEach-Object {
        if ($_ -match 'DLL Name:\s*(\S+)') { $Matches[1] }
    })
    if ($imports.Count -eq 0) { throw 'No Windows imports found in the executable.' }
    $external = @($imports | Where-Object {
        $_ -match '^(Qt6|qwindows\.dll$|lib(gcc|stdc|winpthread|c\+\+|unwind))' -or (
            $_ -notmatch '^(api|ext)-ms-win-' -and
            -not (Test-Path -LiteralPath (Join-Path $systemDir $_) -PathType Leaf)
        )
    })
    if ($external.Count -ne 0) { throw "The executable still needs external DLLs: $($external -join ', ')" }

    if ($RunTests) {
        $env:PATH = "$systemDir;$env:SystemRoot"
        $env:QT_PLUGIN_PATH = $null
        $env:QT_QPA_PLATFORM_PLUGIN_PATH = $null
        $env:QT_QPA_PLATFORM = 'windows'
        & $ctest --test-dir $buildDir --output-on-failure --timeout 45
        if ($LASTEXITCODE -ne 0) { throw 'Static regression checks failed.' }
    }

    $dist = Join-Path $PSScriptRoot 'dist'
    New-Item -ItemType Directory -Path $dist -Force | Out-Null
    $outputPath = Join-Path $dist 'ColorPicker-static-win64.exe'
    Copy-Item -LiteralPath $exePath -Destination $outputPath -Force
    $outputFile = Get-Item -LiteralPath $outputPath
    Write-Output ('{0} ({1:N2} MiB)' -f $outputFile.FullName, ($outputFile.Length / 1MB))

    if ($UpxPath) {
        $packedExe = Join-Path $buildDir 'ColorPicker-compressed.exe'
        & $UpxPath --no-env -9 --lzma --force-overwrite -o $packedExe $exePath
        if ($LASTEXITCODE -ne 0) { throw 'UPX compression failed.' }
        & $UpxPath --no-env -t $packedExe
        if ($LASTEXITCODE -ne 0) { throw 'UPX integrity check failed.' }
        $packedFile = Get-Item -LiteralPath $packedExe
        if ($packedFile.Length -ge $outputFile.Length) { throw 'The compressed executable is not smaller.' }
        $packedOutputPath = Join-Path $dist 'ColorPicker-static-win64-compressed.exe'
        Copy-Item -LiteralPath $packedExe -Destination $packedOutputPath -Force
        Write-Output ('{0} ({1:N2} MiB)' -f $packedOutputPath, ($packedFile.Length / 1MB))
    }
}
finally {
    Set-Location -LiteralPath $previousLocation
    $env:PATH = $previousPath
    $env:QT_PLUGIN_PATH = $previousPluginPath
    $env:QT_QPA_PLATFORM_PLUGIN_PATH = $previousQpaPluginPath
    $env:QT_QPA_PLATFORM = $previousPlatform
    if ($mappedDrive) { subst.exe $mappedDrive /D }
}
