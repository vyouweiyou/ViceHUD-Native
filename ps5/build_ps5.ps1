$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
$LlvmBin = if ($env:LLVM_MINGW_BIN) { $env:LLVM_MINGW_BIN } else { "E:\PS5\Toolchain\llvm-mingw-20261215-ucrt-x86_64\bin" }
$SdkRoot = if ($env:PS5_PAYLOAD_SDK) { $env:PS5_PAYLOAD_SDK } else { "E:\PS5\Toolchain\ps5-payload-sdk\ps5-payload-sdk" }
$env:PATH = "$LlvmBin;$SdkRoot\win;" + $env:PATH

$OutDir = Join-Path $Root "build-ps5"
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

# 1. Compile zlib inflate sources for PS5
$ZlibSrcs = @("inflate.c", "inffast.c", "inftrees.c", "adler32.c", "crc32.c", "zutil.c", "uncompr.c")
$ZlibObjs = @()
foreach ($src in $ZlibSrcs) {
    $in = Join-Path $Root "third_party\zlib\$src"
    $obj = Join-Path $OutDir "$src.o"
    & "$SdkRoot\win\prospero-clang.cmd" -c -O2 -I "$Root\third_party\zlib" $in -o $obj
    if ($LASTEXITCODE -ne 0) { throw "Failed compiling $src" }
    $ZlibObjs += $obj
}

# 2. Compile C++20 core + ps5/main.cpp and link standalone ViceHUD-Native.elf
$OutElf = Join-Path $OutDir "ViceHUD-Native.elf"
$CxxArgs = @(
    "-nostartfiles", "-std=c++20", "-O2",
    "-I", "$Root\core",
    "-I", "$Root\third_party\zlib",
    "-I", "$Root\ps5",
    "$SdkRoot\target\lib\crt1.o",
    "$Root\core\index.cpp",
    "$Root\core\scheduler.cpp",
    "$Root\ps5\main.cpp"
) + $ZlibObjs + @("-o", $OutElf)

& "$SdkRoot\win\prospero-clang++.cmd" @CxxArgs
if ($LASTEXITCODE -ne 0) { throw "Failed linking ViceHUD-Native.elf" }

Get-Item $OutElf | Select-Object FullName, Length
