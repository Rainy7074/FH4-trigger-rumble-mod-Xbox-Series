param([string]$Version = "1.1.0")

$ErrorActionPreference = "Stop"
$repo = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$name = "FH4-Trigger-Rumble-v$Version"
$releaseDir = Join-Path $repo "releases\v$Version"
$zipPath = Join-Path $releaseDir "$name.zip"
$stageRoot = Join-Path ([IO.Path]::GetTempPath()) ("fh4-verify-" + [guid]::NewGuid().ToString("N"))
$expectedDll = "804E30568B3158D2AA58287EA9EFC0D67D5929B4606615A85278CB9E7FD5E304"

try {
    if (-not (Test-Path -LiteralPath $zipPath -PathType Leaf)) { throw "Missing release zip: $zipPath" }
    Expand-Archive -LiteralPath $zipPath -DestinationPath $stageRoot -Force
    $packageDir = Join-Path $stageRoot $name
    $manifestPath = Join-Path $packageDir "SHA256SUMS.txt"
    if (-not (Test-Path -LiteralPath $manifestPath -PathType Leaf)) { throw "Missing SHA256SUMS.txt in zip" }

    $listed = [Collections.Generic.List[string]]::new()
    foreach ($line in Get-Content -LiteralPath $manifestPath) {
        if ([string]::IsNullOrWhiteSpace($line)) { continue }
        if ($line -notmatch "^([0-9a-fA-F]{64})\s+\*?([^\\/]+)$") { throw "Bad manifest line: $line" }
        $expected = $Matches[1].ToLowerInvariant()
        $relative = $Matches[2]
        $target = Join-Path $packageDir $relative
        if (-not (Test-Path -LiteralPath $target -PathType Leaf)) { throw "Manifest file missing: $relative" }
        $actual = (Get-FileHash -Algorithm SHA256 -LiteralPath $target).Hash.ToLowerInvariant()
        if ($actual -ne $expected) { throw "Checksum mismatch: $relative" }
        $listed.Add($relative)
    }
    $present = @(Get-ChildItem -LiteralPath $packageDir -File | Where-Object Name -ne "SHA256SUMS.txt" | ForEach-Object Name)
    if (Compare-Object -ReferenceObject @($listed | Sort-Object) -DifferenceObject @($present | Sort-Object)) { throw "SHA256SUMS does not list exactly the packaged files" }

    $packageDll = Join-Path $packageDir "xinput1_3.dll"
    $packageHash = (Get-FileHash -Algorithm SHA256 -LiteralPath $packageDll).Hash.ToUpperInvariant()
    if ($packageHash -ne $expectedDll) { throw "Packaged DLL is not the published full-detail DLL" }
    if ($packageHash -ne (Get-FileHash -Algorithm SHA256 -LiteralPath (Join-Path $repo "xinput1_3.dll")).Hash) { throw "Packaged DLL differs from repository-root DLL" }

    foreach ($relative in @("README.md", "README_EN.md", "CHANGELOG.md", "THIRD_PARTY_NOTICES.md", "LICENSE")) {
        $left = (Get-FileHash -Algorithm SHA256 -LiteralPath (Join-Path $packageDir $relative)).Hash
        $right = (Get-FileHash -Algorithm SHA256 -LiteralPath (Join-Path $repo $relative)).Hash
        if ($left -ne $right) { throw "Packaged $relative is stale; rebuild the archive" }
    }
    $notesLeft = (Get-FileHash -Algorithm SHA256 -LiteralPath (Join-Path $packageDir "RELEASE_NOTES.md")).Hash
    $notesRight = (Get-FileHash -Algorithm SHA256 -LiteralPath (Join-Path $releaseDir "RELEASE_NOTES.md")).Hash
    if ($notesLeft -ne $notesRight) { throw "Packaged RELEASE_NOTES.md is stale" }
    if ((Get-FileHash -Algorithm SHA256 -LiteralPath $manifestPath).Hash -ne (Get-FileHash -Algorithm SHA256 -LiteralPath (Join-Path $releaseDir "SHA256SUMS.txt")).Hash) { throw "Committed SHA256SUMS.txt is stale" }

    Write-Host "PASS: release zip manifest, docs, and original full-detail DLL verified"
    Write-Host ("zip SHA-256: {0}" -f (Get-FileHash -Algorithm SHA256 -LiteralPath $zipPath).Hash)
} finally {
    if (Test-Path -LiteralPath $stageRoot) { Remove-Item -LiteralPath $stageRoot -Recurse -Force }
}
