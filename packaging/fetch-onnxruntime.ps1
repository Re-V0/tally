# Copyright (c) 2026 re-v0
# SPDX-License-Identifier: MPL-2.0
#
# ONNX Runtime for the Windows build: Microsoft's own from its NuGet package
# (MIT), the same version and file as fetch-onnxruntime.sh takes for Ubuntu
# 24.04, checked against a known SHA-256, laid out as CMake's
# TALLY_ONNXRUNTIME_DIR expects:
#   <dir>\include\*.h  <dir>\lib\onnxruntime.lib + .dll  <dir>\LICENSE
#
#   pwsh packaging\fetch-onnxruntime.ps1 <dir>
param([Parameter(Mandatory = $true)][string]$Dir)
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'

$version = '1.29.0'
$sha256 = '4557021fec4da3924e2e12ff44b1cc50b176de0d2c5c7daa89ab11c208b3a454'
$url = "https://api.nuget.org/v3-flatcontainer/microsoft.ml.onnxruntime/$version/microsoft.ml.onnxruntime.$version.nupkg"

$work = Join-Path ([IO.Path]::GetTempPath()) ("tally-ort-" + [guid]::NewGuid())
New-Item -ItemType Directory -Path $work | Out-Null
try {
    # Expand-Archive takes only a .zip by its name; a .nupkg is one.
    $package = Join-Path $work 'ort.zip'
    for ($try = 1; ; $try++) {
        try { Invoke-WebRequest -Uri $url -OutFile $package -UseBasicParsing; break }
        catch { if ($try -ge 5) { throw }; Start-Sleep -Seconds (3 * $try) }
    }
    $got = (Get-FileHash -Path $package -Algorithm SHA256).Hash.ToLower()
    if ($got -ne $sha256) { throw "ONNX Runtime package: SHA-256 $got, expected $sha256" }
    $unpacked = Join-Path $work 'x'
    Expand-Archive -Path $package -DestinationPath $unpacked
    New-Item -ItemType Directory -Force -Path (Join-Path $Dir 'include'), (Join-Path $Dir 'lib') | Out-Null
    Copy-Item -Path (Join-Path $unpacked 'build\native\include\*') -Destination (Join-Path $Dir 'include')
    Copy-Item -Path (Join-Path $unpacked 'runtimes\win-x64\native\*') -Destination (Join-Path $Dir 'lib')
    Copy-Item -Path (Join-Path $unpacked 'LICENSE'), (Join-Path $unpacked 'ThirdPartyNotices.txt') -Destination $Dir
    Write-Output "ONNX Runtime $version in $Dir"
} finally {
    Remove-Item -Recurse -Force -Path $work -ErrorAction SilentlyContinue
}
