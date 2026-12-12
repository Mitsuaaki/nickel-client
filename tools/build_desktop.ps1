param(
    [string]$OutputFolder = 'dist/Nickel',
    [string]$BuildDirectory = 'build'
)
$ErrorActionPreference = 'Stop'
$ProjectRoot = Split-Path -Parent $PSScriptRoot
Set-Location -LiteralPath $ProjectRoot
function Check-BuildExit { if ($LASTEXITCODE -ne 0) { throw "Build failed with exit code $LASTEXITCODE" } }
# native/generated_catalog.hpp is the module catalog; ui/catalog.js must match it (python tools/sync_catalog.py).
python tools/sync_catalog.py --check
Check-BuildExit
cmake -S . -B $BuildDirectory -DCMAKE_BUILD_TYPE=Release
Check-BuildExit
cmake --build $BuildDirectory --config Release --target nickel_overlay nickel_overlay_probe
Check-BuildExit

# The generator knows where it linked the DLL, including single-config and custom build trees.
$PathFile = Join-Path $BuildDirectory 'nickel-overlay-Release.txt'
$NativePath = (Get-Content -LiteralPath $PathFile -Raw -Encoding UTF8).Trim()
if (-not (Test-Path -LiteralPath $NativePath -PathType Leaf)) { throw "Missing native output $NativePath" }
$NativeHash = (Get-FileHash -LiteralPath $NativePath -Algorithm SHA256).Hash.ToLowerInvariant()
dotnet publish desktop/Nickel.Desktop.csproj -c Release -o $OutputFolder --ignore-failed-sources "-p:NickelOverlayPath=$NativePath"
Check-BuildExit
$ApplicationPath = (Resolve-Path -LiteralPath (Join-Path $OutputFolder 'Nickel.exe')).Path
$CheckProcess = Start-Process -FilePath $ApplicationPath -ArgumentList '--self-test' -WindowStyle Hidden -Wait -PassThru
if ($CheckProcess.ExitCode -ne 0) { throw 'The bundled EXE self-check failed.' }
$Check = Get-Content -LiteralPath (Join-Path $OutputFolder 'self-check.json') -Raw | ConvertFrom-Json
if ($Check.status -ne 'passed' -or $Check.native_sha256 -ne $NativeHash) {
    throw 'The launcher contains a different overlay than the DLL produced by this build.'
}
Copy-Item -LiteralPath 'THIRD_PARTY_NOTICES.md' -Destination (Join-Path $OutputFolder 'THIRD_PARTY_NOTICES.txt')
$Report = @{
    status = 'passed'
    executable = $ApplicationPath
    sha256 = (Get-FileHash -LiteralPath $ApplicationPath -Algorithm SHA256).Hash.ToLowerInvariant()
    native_sha256 = $NativeHash
    bundled_native_component = $true
    minecraft_load_verified = $false
}
New-Item -ItemType Directory -Force -Path 'reports' | Out-Null
$Report | ConvertTo-Json | Set-Content -LiteralPath 'reports/desktop-build.json' -Encoding utf8
Write-Output "Built: $ApplicationPath"
