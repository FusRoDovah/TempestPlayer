# Downloads exactly the parts of Qt that TempestPlayer needs, without the Qt installer or an account.
#
#   tools\install-qt.ps1 -Out C:\Qt\6.12.1\msvc2022_64
#
# Needs 7-Zip. For a newer Qt, change $qt, $build and the hashes; the names are in Updates.xml in $base.
param(
    [Parameter(Mandatory)][string]$Out
)
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'

$qt = '6121'
$build = '6.12.1-0-202611180427'
$base = "https://download.qt.io/online/qtsdkrepository/windows_x86/desktop/qt6_$qt/qt6_${qt}_msvc2022_64"
$platform = 'Windows-Windows_11_24H2-MSVC2022-Windows-Windows_11_24H2-X86_64'
$parts = @(
    @('', 'qtbase', '7e96dac9569f350c4e328be9f4a53ed18175ebfeec3e997cdd16832582ceb71e'),
    @('', 'qtdeclarative', '00e0c3b59893fdb19379a50d695a795ba0264c5038c99b6f291f5b42752ebbe1'),
    @('', 'qtsvg', 'a45551f4e5876ad1b2cd8d969967f78f5040f3c31cf9991892a3da130b8ee739'),
    @('', 'qttools', '38870d9905d612d6801d2b2e0d2a1e48dc84a641f0674ee7106df3a80f820215'),
    @('addons.', 'qtshadertools', '3786e83a79860aa5974384466d6245e4a14651b0f2bf8ceeef95f48f92e8df27'),
    @('addons.', 'qtwebview', '7c625f5cf8c4d13a734a76b3e69d87029aafe63a5ef422b4067abea27cac4c95'),
    @('addons.', 'qtimageformats', '5f757033000aba6f7e60b0886333c2baf8fd81b94be0f4d7bd48e4732b094612')
)

$sevenZip = (Get-Command 7z -ErrorAction SilentlyContinue).Source
if (-not $sevenZip) { $sevenZip = "$env:ProgramFiles\7-Zip\7z.exe" }
if (-not (Test-Path $sevenZip)) { throw '7-Zip is needed to unpack Qt.' }

New-Item -ItemType Directory -Force $Out | Out-Null
foreach ($part in $parts) {
    $group, $name, $sha256 = $part
    $package = if ($group) { "qt.qt6.$qt.$group$name.win64_msvc2022_64" } else { "qt.qt6.$qt.win64_msvc2022_64" }
    $file = Join-Path ([IO.Path]::GetTempPath()) "$build$name.7z"
    for ($try = 1; ; $try++) {
        try {
            Invoke-WebRequest "$base/$package/$build$name-$platform.7z" -OutFile $file -UseBasicParsing
            break
        } catch {
            if ($try -eq 4) { throw }
            Start-Sleep -Seconds (10 * $try)
        }
    }
    if ((Get-FileHash $file -Algorithm SHA256).Hash -ne $sha256) { throw "$name is not the expected file." }
    & $sevenZip x $file "-o$Out" -y -bso0 -bsp0
    if ($LASTEXITCODE -ne 0) { throw "$name could not be unpacked." }
    Remove-Item $file
    Write-Output "$name installed"
}
