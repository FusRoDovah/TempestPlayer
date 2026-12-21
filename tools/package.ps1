# Puts a built TempestPlayer together with everything it needs into one folder,
# and optionally into a ZIP file for a release.
#
#   tools\package.ps1                         into dist\TempestPlayer
#   tools\package.ps1 -Zip                    also writes dist\TempestPlayer-<version>-windows-x64.zip
#
# Needs a RelWithDebInfo build (cmake --build --preset local-release) and the
# QT_ROOT_DIR environment variable or -QtRoot.
param(
    [string]$Build = 'build',
    [string]$Config = 'RelWithDebInfo',
    [string]$Out = 'dist\TempestPlayer',
    [string]$QtRoot = $env:QT_ROOT_DIR,
    [string]$VcRedist = '',
    [switch]$Zip
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Push-Location $root
try {
    $bin = Join-Path $Build $Config
    if (-not (Test-Path (Join-Path $bin 'TempestPlayer.exe'))) { throw "No TempestPlayer.exe in $bin. Build $Config first." }
    if (-not $QtRoot) { throw 'Set QT_ROOT_DIR or pass -QtRoot.' }
    if (-not $VcRedist) {
        # The Visual C++ runtime, so that the program runs without installing it.
        $vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath 2>$null
        if (-not $vs) { $vs = 'E:\Dev\VS2022BuildTools' }
        $VcRedist = Get-ChildItem "$vs\VC\Redist\MSVC\*\x64\Microsoft.VC14*.CRT" -Directory | Sort-Object FullName | Select-Object -Last 1 -ExpandProperty FullName
    }

    if (Test-Path $Out) { Remove-Item $Out -Recurse -Force }
    New-Item -ItemType Directory $Out | Out-Null
    foreach ($file in 'TempestPlayer.exe', 'libmpv-2.dll', 'sqlite3.dll', 'tag.dll', 'z.dll', 'lexbor.dll', 'avif.dll', 'dav1d.dll', 'libyuv.dll', 'jpeg62.dll') {
        Copy-Item (Join-Path $bin $file) $Out
    }
    & (Join-Path $QtRoot 'bin\windeployqt.exe') --release --no-translations --no-compiler-runtime `
        --qmldir Presentation --qmldir App (Join-Path $Out 'TempestPlayer.exe') | Out-Null
    if ($LASTEXITCODE -ne 0) { throw 'windeployqt failed' }
    Copy-Item "$VcRedist\*.dll" $Out

    Copy-Item THIRD_PARTY_LICENSES.md $Out
    Copy-Item Presentation\Fonts\Licenses (Join-Path $Out 'Licenses') -Recurse
    Copy-Item third_party\licenses\*.txt (Join-Path $Out 'Licenses')
    foreach ($library in 'sqlite3', 'taglib', 'zlib', 'lexbor', 'quickjs-ng', 'libavif', 'dav1d', 'libyuv', 'libjpeg-turbo') {
        Copy-Item "$Build\vcpkg_installed\x64-windows\share\$library\copyright" (Join-Path $Out "Licenses\$library.txt")
    }

    $files = (Get-ChildItem $Out -Recurse -File | Measure-Object -Sum Length)
    Write-Output ("{0}: {1} files, {2:N0} MB" -f $Out, $files.Count, ($files.Sum / 1MB))

    if ($Zip) {
        $version = (Select-String -Path CMakeLists.txt -Pattern 'project\(TempestPlayer VERSION ([0-9.]+)').Matches[0].Groups[1].Value
        $zipPath = Join-Path (Split-Path $Out) "TempestPlayer-$version-windows-x64.zip"
        if (Test-Path $zipPath) { Remove-Item $zipPath }
        Compress-Archive -Path $Out -DestinationPath $zipPath -CompressionLevel Optimal
        Write-Output ("{0}: {1:N0} MB" -f $zipPath, ((Get-Item $zipPath).Length / 1MB))
    }
} finally {
    Pop-Location
}
