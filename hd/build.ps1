# Builds the HD DLL. Pass -Install to also copy it next to the game as ddraw.dll (game folder: tools\game_folder.ps1).
# Needs llvm-mingw's 32-bit clang (i686-w64-mingw32-clang): on PATH, or in an llvm-mingw-*
# folder of the external tools folder (tools\tools_dir.ps1).
# -Version 1.9.1: the patch version the multiplayer lobby shows other players (make_release passes its own); without
# it the DLL says "dev".
param([switch]$Install, [string]$Version = "")

$c = & "$PSScriptRoot\..\tools\find_cc.ps1"   # (shared with tests\run.ps1)
$cc = $c.cc; $target = $c.args
$out = "$PSScriptRoot\ddraw.dll"
$ver = @()
if ($Version) {
    if ($Version -notmatch '^[0-9][0-9A-Za-z.]{0,14}$') { throw "-Version: digits, letters and dots, at most 15 (got '$Version')" }
    $ver = @("-DL2HD_VERSION_RAW=$Version")
}

& $cc @target -O2 -Wall -shared -static @ver -o $out "$PSScriptRoot\lords2hd.c" "$PSScriptRoot\lords2hd.def" -luser32 -lgdi32 -lwinmm -lole32 -lmfuuid -lwindowscodecs -luuid
if ($LASTEXITCODE -ne 0) { throw "build failed" }
"built $out ($((Get-Item $out).Length) bytes)"

if ($Install) {
    . "$PSScriptRoot\..\tools\game_folder.ps1"
    Copy-Item $out (Join-Path (Get-GameFolder) "ddraw.dll") -Force -ErrorAction Stop
    "installed to game folder"
}
