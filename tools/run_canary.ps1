$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$tmp = New-Item -ItemType Directory -Path (Join-Path ([IO.Path]::GetTempPath()) ([guid]::NewGuid().ToString()))
Push-Location $tmp.FullName
try {
    function Test-TerraProbe([string[]]$Options, [int[]]$Expected) {
        & cl.exe /nologo /std:c++20 /O2 /EHsc "/I$root/src/core/include" @Options "$root/src/core/src/fp_env.cpp" "$root/tests/canary/main.cpp" /Fe:probe.exe
        if ($LASTEXITCODE -ne 0) { throw 'Canary compilation failed' }
        & .\probe.exe
        if ($LASTEXITCODE -notin $Expected) { throw "Unexpected probe exit $LASTEXITCODE" }
    }
    Test-TerraProbe -Options @('/fp:precise') -Expected @(0)
    Test-TerraProbe -Options @('/fp:fast','/fp:contract','/DTERRA_UNSAFE_FP_CANARY=1') -Expected @(41,42)
} finally {
    Pop-Location
    Remove-Item -Recurse -Force $tmp.FullName
}
exit 0
