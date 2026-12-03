param(
    [string]$Configuration = 'RelWithDebInfo'
)

$ErrorActionPreference = 'Stop'
$Root = Split-Path -Parent $PSScriptRoot
$Spec = Get-Content -Raw (Join-Path $Root 'buildspec.json') | ConvertFrom-Json
$Version = $Spec.dependencies.'obs-studio'.version
$Asset = $Spec.testRuntimes.'windows-x64'
$Work = Join-Path ([System.IO.Path]::GetTempPath()) ("obs-autosub-smoke-" + [Guid]::NewGuid())
$Archive = Join-Path $Work $Asset.asset
$Portable = Join-Path $Work 'obs-portable'
try {
    New-Item -ItemType Directory $Work | Out-Null
    $Url = "https://github.com/obsproject/obs-studio/releases/download/$Version/$($Asset.asset)"
    Invoke-WebRequest $Url -OutFile $Archive
    if ((Get-FileHash -Algorithm SHA256 $Archive).Hash -ne $Asset.sha256) {
        throw "Unexpected OBS runtime hash"
    }
    Expand-Archive -Path $Archive -DestinationPath $Portable
    $Module = Join-Path $Root "release/$Configuration/plugins/obs-auto-subtitle/obs-auto-subtitle.dll"
    $CaFile = Join-Path (Split-Path -Parent $Module) 'data/ca-bundle.crt'
    if (-not (Test-Path $CaFile -PathType Leaf)) {
        throw "Missing packaged CA bundle: $CaFile"
    }
    python (Join-Path $PSScriptRoot 'module-load-smoke.py') --libobs (Join-Path $Portable 'bin/64bit/obs.dll') `
        --module $Module --source-id autosub_filter --expected-version $Version
    if ($LASTEXITCODE -ne 0) {
        throw "OBS libobs smoke test failed with exit code $LASTEXITCODE"
    }
} finally {
    if (Test-Path $Work) {
        Remove-Item $Work -Recurse -Force
    }
}
