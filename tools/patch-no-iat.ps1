param(
    [Parameter(Mandatory = $true)]
    [string]$InputPath,

    [Parameter(Mandatory = $true)]
    [string]$OutputPath
)

$ErrorActionPreference = 'Stop'

$expectedHash = 'EEA0BCA6B0B9711896702A7AFFD87F8B260ABCBFF2BF4252A2AA278B03874423'
$before = [byte[]](0xE8, 0x3E, 0x18, 0x00, 0x00, 0xE8, 0xA9, 0x4E, 0x00, 0x00, 0x33, 0xC0)
$after = [byte[]](0xE8, 0x3E, 0x18, 0x00, 0x00, 0x90, 0x90, 0x90, 0x90, 0x90, 0x33, 0xC0)

$resolvedInput = (Resolve-Path -LiteralPath $InputPath).Path
$actualHash = (Get-FileHash -LiteralPath $resolvedInput -Algorithm SHA256).Hash
if ($actualHash -ne $expectedHash) {
    throw "Unsupported input SHA-256: $actualHash"
}

$bytes = [IO.File]::ReadAllBytes($resolvedInput)
$matches = [Collections.Generic.List[int]]::new()
for ($i = 0; $i -le $bytes.Length - $before.Length; $i++) {
    $matched = $true
    for ($j = 0; $j -lt $before.Length; $j++) {
        if ($bytes[$i + $j] -ne $before[$j]) {
            $matched = $false
            break
        }
    }
    if ($matched) {
        $matches.Add($i)
    }
}

if ($matches.Count -ne 1) {
    throw "Expected one initialization sequence, found $($matches.Count)"
}

$offset = $matches[0]
for ($j = 0; $j -lt $after.Length; $j++) {
    $bytes[$offset + $j] = $after[$j]
}

$outputDirectory = Split-Path -Parent $OutputPath
if ($outputDirectory) {
    New-Item -ItemType Directory -Path $outputDirectory -Force | Out-Null
}
[IO.File]::WriteAllBytes($OutputPath, $bytes)

$outputHash = (Get-FileHash -LiteralPath $OutputPath -Algorithm SHA256).Hash
[pscustomobject]@{
    InputPath = $resolvedInput
    OutputPath = (Resolve-Path -LiteralPath $OutputPath).Path
    PatchedFileOffset = ('0x{0:X}' -f ($offset + 5))
    InputSHA256 = $actualHash
    OutputSHA256 = $outputHash
}
