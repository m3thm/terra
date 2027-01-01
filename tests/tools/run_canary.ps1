$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
if ($args.Count -ge 1) { $root = [IO.Path]::GetFullPath($args[0]) }
foreach ($rel in @('include/terra/core/fp_env.h', 'src/fp_env.cpp', 'tests/tools/canary/main.cpp')) {
    if (-not (Test-Path -LiteralPath (Join-Path $root $rel) -PathType Leaf)) {
        throw "Missing $rel under $root"
    }
}
$tmp = New-Item -ItemType Directory -Path (Join-Path ([IO.Path]::GetTempPath()) ([guid]::NewGuid().ToString()))
Push-Location $tmp.FullName
try {
    function Test-TerraProbe([string[]]$Options, [int[]]$Expected) {
        & cl.exe /nologo /std:c++20 /O2 /EHsc "/I$root/include" @Options "$root/src/fp_env.cpp" "$root/tests/tools/canary/main.cpp" /Fe:probe.exe
        if ($LASTEXITCODE -ne 0) { throw 'Canary compilation failed' }
        & .\probe.exe
        if ($LASTEXITCODE -notin $Expected) { throw "Unexpected probe exit $LASTEXITCODE" }
    }
    Test-TerraProbe -Options @('/fp:precise') -Expected @(0)
    Test-TerraProbe -Options @('/fp:fast', '/fp:contract', '/DTERRA_UNSAFE_FP_CANARY=1') -Expected @(41, 42)
} finally {
    Pop-Location
    Remove-Item -Recurse -Force $tmp.FullName
}
exit 0
