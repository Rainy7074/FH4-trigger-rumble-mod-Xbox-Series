param(
    [Parameter(Mandatory = $true)]
    [string]$InputPath,

    [Parameter(Mandatory = $true)]
    [string]$OutputDirectory
)

$ErrorActionPreference = 'Stop'

$expectedHash = 'EEA0BCA6B0B9711896702A7AFFD87F8B260ABCBFF2BF4252A2AA278B03874423'
$resolvedInput = (Resolve-Path -LiteralPath $InputPath).Path
$actualHash = (Get-FileHash -LiteralPath $resolvedInput -Algorithm SHA256).Hash
if ($actualHash -ne $expectedHash) {
    throw "Unsupported input SHA-256: $actualHash"
}

function Assert-Bytes {
    param(
        [byte[]]$Bytes,
        [int]$Offset,
        [byte[]]$Expected,
        [string]$Label
    )

    for ($i = 0; $i -lt $Expected.Length; $i++) {
        if ($Bytes[$Offset + $i] -ne $Expected[$i]) {
            throw ('Unexpected bytes for {0} at file offset 0x{1:X}' -f $Label, ($Offset + $i))
        }
    }
}

function Set-Bytes {
    param(
        [byte[]]$Bytes,
        [int]$Offset,
        [byte[]]$Value
    )

    for ($i = 0; $i -lt $Value.Length; $i++) {
        $Bytes[$Offset + $i] = $Value[$i]
    }
}

function Write-Variant {
    param(
        [string]$Name,
        [scriptblock]$Patch
    )

    $bytes = [IO.File]::ReadAllBytes($resolvedInput)
    & $Patch $bytes
    $path = Join-Path $OutputDirectory $Name
    [IO.File]::WriteAllBytes($path, $bytes)
    [pscustomobject]@{
        Name = $Name
        Path = (Resolve-Path -LiteralPath $path).Path
        SHA256 = (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash
    }
}

New-Item -ItemType Directory -Path $OutputDirectory -Force | Out-Null

$initOffset = 0x410
$initBytes = [byte[]](
    0x48, 0x83, 0xEC, 0x28, 0x80, 0x3D, 0xE5, 0x8F,
    0x02, 0x00, 0x00, 0x74, 0x0A, 0xE8, 0x3E, 0x18,
    0x00, 0x00, 0xE8, 0xA9, 0x4E, 0x00, 0x00, 0x33,
    0xC0, 0x48, 0x83, 0xC4, 0x28, 0xC3
)

$iatCallOffset = 0x422
$configOffset = 0x29000
$configBytes = [byte[]](
    0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x3F,
    0x00, 0x00, 0x80, 0x3F, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x80, 0x3F, 0x00, 0x00, 0x80, 0x3F,
    0x00, 0x00, 0x00, 0x00, 0x78, 0x00, 0x00, 0x00,
    0xFF, 0xFF, 0xFF, 0xFF, 0x01, 0x00, 0x00, 0x00,
    0xDC, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
)

$results = @()
$results += Write-Variant -Name 'xinput1_3.pass-through.dll' -Patch {
    param([byte[]]$bytes)
    Assert-Bytes -Bytes $bytes -Offset $initOffset -Expected $initBytes -Label 'InitThread'
    $replacement = [byte[]](0x33, 0xC0, 0xC3) + [byte[]]::new($initBytes.Length - 3)
    for ($i = 3; $i -lt $replacement.Length; $i++) { $replacement[$i] = 0x90 }
    Set-Bytes -Bytes $bytes -Offset $initOffset -Value $replacement
}

$results += Write-Variant -Name 'xinput1_3.wgi-safe.dll' -Patch {
    param([byte[]]$bytes)
    Assert-Bytes -Bytes $bytes -Offset $initOffset -Expected $initBytes -Label 'InitThread'
    Assert-Bytes -Bytes $bytes -Offset $configOffset -Expected $configBytes -Label 'Config'

    # Keep the proxy interception, but avoid executable-image IAT writes.
    Set-Bytes -Bytes $bytes -Offset $iatCallOffset -Value ([byte[]](0x90, 0x90, 0x90, 0x90, 0x90))

    # Keep normal XInput motor output and use only the WinRT WGI backend.
    $bytes[$configOffset + 36] = 0x00
    Set-Bytes -Bytes $bytes -Offset ($configOffset + 44) -Value ([BitConverter]::GetBytes([int]2))
}

$results += Write-Variant -Name 'xinput1_3.wgi-full-detail.dll' -Patch {
    param([byte[]]$bytes)
    Assert-Bytes -Bytes $bytes -Offset $initOffset -Expected $initBytes -Label 'InitThread'
    Assert-Bytes -Bytes $bytes -Offset $configOffset -Expected $configBytes -Label 'Config'

    # Avoid executable-image IAT writes and the unstable GameInput ABI path.
    Set-Bytes -Bytes $bytes -Offset $iatCallOffset -Value ([byte[]](0x90, 0x90, 0x90, 0x90, 0x90))
    Set-Bytes -Bytes $bytes -Offset ($configOffset + 44) -Value ([BitConverter]::GetBytes([int]2))

    # Leave suppressXInput enabled so XInput cannot overwrite WGI's four-motor
    # state immediately after the trigger channels are submitted.
}

$results | Format-Table -AutoSize
