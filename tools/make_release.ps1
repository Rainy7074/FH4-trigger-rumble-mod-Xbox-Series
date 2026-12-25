param([string]$Version = "1.1.0")

$ErrorActionPreference = "Stop"
$repo = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$name = "FH4-Trigger-Rumble-v$Version"
$releaseDir = Join-Path $repo "releases\v$Version"
$zipPath = Join-Path $releaseDir "$name.zip"
$stageRoot = Join-Path ([IO.Path]::GetTempPath()) ("fh4-release-" + [guid]::NewGuid().ToString("N"))
$packageDir = Join-Path $stageRoot $name

$copyFrom = @{
    "README.md" = (Join-Path $repo "README.md")
    "README_EN.md" = (Join-Path $repo "README_EN.md")
    "CHANGELOG.md" = (Join-Path $repo "CHANGELOG.md")
    "RELEASE_NOTES.md" = (Join-Path $releaseDir "RELEASE_NOTES.md")
    "THIRD_PARTY_NOTICES.md" = (Join-Path $repo "THIRD_PARTY_NOTICES.md")
    "LICENSE" = (Join-Path $repo "LICENSE")
    "xinput1_3.dll" = (Join-Path $repo "xinput1_3.dll")
}

try {
    New-Item -ItemType Directory -Path $packageDir -Force | Out-Null
    foreach ($entry in $copyFrom.GetEnumerator()) {
        Copy-Item -LiteralPath $entry.Value -Destination (Join-Path $packageDir $entry.Key)
    }

    $files = Get-ChildItem -LiteralPath $packageDir -File | Sort-Object Name
    $lines = foreach ($file in $files) {
        $hash = (Get-FileHash -Algorithm SHA256 -LiteralPath $file.FullName).Hash.ToLowerInvariant()
        "$hash  $($file.Name)"
    }
    $manifest = Join-Path $packageDir "SHA256SUMS.txt"
    $manifestText = (($lines -join "`n") + "`n")
    [IO.File]::WriteAllText($manifest, $manifestText, [Text.Encoding]::ASCII)

    if (Test-Path -LiteralPath $zipPath) { Remove-Item -LiteralPath $zipPath }
    Compress-Archive -Path $packageDir -DestinationPath $zipPath -CompressionLevel Optimal
    Copy-Item -LiteralPath $manifest -Destination (Join-Path $releaseDir "SHA256SUMS.txt") -Force
    Write-Host ("Built {0} ({1} bytes)" -f $zipPath, (Get-Item -LiteralPath $zipPath).Length)
    Write-Host ("SHA-256: {0}" -f (Get-FileHash -Algorithm SHA256 -LiteralPath $zipPath).Hash)
} finally {
    if (Test-Path -LiteralPath $stageRoot) { Remove-Item -LiteralPath $stageRoot -Recurse -Force }
}
