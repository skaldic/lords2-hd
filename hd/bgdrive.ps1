# Drives the game in remote-testing mode ([Debug] Remote=1 in lords2hd.ini: its window is cloaked and
# click-through, its sound muted) by posting messages to it: nothing touches the real mouse, keyboard
# or screen. Positions are the game's own coordinates (640x480; on the widened map x runs negative
# over the spare columns, as drive.ps1's wclick).
#   wait:<seconds>  click:<x>,<y>  rclick:<x>,<y>  rdown:<x>,<y> rup:<x>,<y> (a right drag)  move:<x>,<y>  key:{ESC}|{ENTER}|...  shot:<name>
#   char:<text> (typed characters)  mods:<n> (hold 1 Shift, 2 Ctrl, 3 both, 0 let go; e.g. mods:2 key:1 mods:0 = Ctrl+1)
# -Start launches the game first (and waits for its window); -Stop closes it at the end.
[CmdletBinding(PositionalBinding = $false)]
param(
    [Parameter(ValueFromRemainingArguments = $true)][string[]]$Steps,
    [switch]$Start,
    [switch]$Stop,
    [string]$Game = ""   # another copy of the game (e.g. a test install from the release zip)
)
. "$PSScriptRoot\..\tools\game_folder.ps1"; $game = Get-GameFolder $Game
$shots = Join-Path $PSScriptRoot "shots"
Add-Type -AssemblyName System.Drawing
Add-Type -Namespace BG -Name M -MemberDefinition '[DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l); [DllImport("user32.dll")] public static extern bool IsWindow(IntPtr h);'
$info = Join-Path $game "lords2hd-remote.txt"
# Only the copy of the game in this folder is ever closed: another copy may be the player's own game.
$exe = (Join-Path $game "Lords2.exe")
function Stop-ThisGame { Get-Process Lords2 -ErrorAction SilentlyContinue | Where-Object { $_.Path -and ($_.Path -ieq $exe) } | Stop-Process -Force }
if ($Start) {
    Stop-ThisGame
    Remove-Item $info -ErrorAction SilentlyContinue
    Start-Process (Join-Path $game "Lords2.exe") -WorkingDirectory $game
    $t = 0; while (-not (Test-Path $info) -and $t -lt 200) { Start-Sleep -Milliseconds 100; $t++ }
}
$view = [IntPtr][long]((Get-Content $info -ErrorAction Stop) -split ' ')[0]
$base = 0x8100   # WM_REMOTE in lords2hd.c
function Post([int]$n, [long]$w, [long]$l) { [void][BG.M]::PostMessage($view, $base + $n, [IntPtr]$w, [IntPtr]$l) }
function XY([string]$a) { $x, $y = $a -split ','; return ([long][int]$y -shl 16) -bor ([int]$x -band 0xffff) }
$keys = @{ '{ESC}' = 0x1b; '{ENTER}' = 0x0d; '{LEFT}' = 0x25; '{UP}' = 0x26; '{RIGHT}' = 0x27; '{DOWN}' = 0x28; '{TAB}' = 0x09; '{BACKSPACE}' = 0x08; '{SPACE}' = 0x20; '{F2}' = 0x71; '{F6}' = 0x75; '{F7}' = 0x76; '{F8}' = 0x77; '{F9}' = 0x78; '{F10}' = 0x79; '{F11}' = 0x7a; '{COMMA}' = 0xBC; '{PERIOD}' = 0xBE; '{ADD}' = 0x6B; '{SUBTRACT}' = 0x6D; '{MULTIPLY}' = 0x6A; '{MINUS}' = 0xBD; '{EQUALS}' = 0xBB }
New-Item -ItemType Directory -Force $shots | Out-Null
foreach ($step in $Steps) {
    if (-not [BG.M]::IsWindow($view)) { "the game's window is gone (step '$step')"; break }
    $verb, $arg = $step -split ':', 2
    switch ($verb) {
        'wait'   { Start-Sleep -Milliseconds ([int]([double]$arg * 1000)) }
        'move'   { Post 1 0 (XY $arg); Start-Sleep -Milliseconds 60 }
        'click'  { $l = XY $arg; Post 1 0 $l; Start-Sleep -Milliseconds 120; Post 2 0 $l; Start-Sleep -Milliseconds 80; Post 3 0 $l; Start-Sleep -Milliseconds 60 }
        'rclick' { $l = XY $arg; Post 1 0 $l; Start-Sleep -Milliseconds 120; Post 5 0 $l; Start-Sleep -Milliseconds 80; Post 6 0 $l; Start-Sleep -Milliseconds 60 }
        'down'   { $l = XY $arg; Post 1 0 $l; Start-Sleep -Milliseconds 120; Post 2 0 $l; Start-Sleep -Milliseconds 80 }
        'rdown'  { $l = XY $arg; Post 1 0 $l; Start-Sleep -Milliseconds 120; Post 5 0 $l; Start-Sleep -Milliseconds 80 }   # the right button: down here ...
        'rup'    { $l = XY $arg; Post 1 0 $l; Start-Sleep -Milliseconds 120; Post 6 0 $l; Start-Sleep -Milliseconds 60 }   # ... up there (a right drag)
        'up'     { $l = XY $arg; Post 1 0 $l; Start-Sleep -Milliseconds 120; Post 3 0 $l; Start-Sleep -Milliseconds 60 }
        'burst'  { Get-ChildItem $game -Filter "lords2hd-burst-*.bmp" | Remove-Item; Post 9 ([int]$arg) 0 }   # keep the next n frames shown
        'getburst' {   # end the burst, save it as shots\<name>\NN-<ms>.png
            $log = Join-Path $game "lords2hd.log"; $done = @(Select-String -Path $log -Pattern "burst: \d+ frames written").Count
            Post 10 0 0; $t = 0; while (@(Select-String -Path $log -Pattern "burst: \d+ frames written").Count -le $done -and $t -lt 100) { Start-Sleep -Milliseconds 100; $t++ }
            Start-Sleep -Milliseconds 300
            $dir = Join-Path $shots $arg; New-Item -ItemType Directory -Force $dir | Out-Null
            Get-ChildItem $game -Filter "lords2hd-burst-*.bmp" | ForEach-Object {
                $b = [Drawing.Bitmap]::FromFile($_.FullName); $b.Save((Join-Path $dir ($_.BaseName.Substring(15) + ".png")), [Drawing.Imaging.ImageFormat]::Png); $b.Dispose(); Remove-Item $_.FullName
            }
            "burst saved to shots\$arg"
        }
        'mopup'  { Post 25 ([int]$arg) 0 }   # battle test: Mop-Up for side n at the next battle step
        'march'  { $x, $y = $arg -split ','; Post 26 (([int]$y -shl 16) -bor [int]$x) 0 }   # battle test: every human group marches to x,y
        'army'   { $x, $y = $arg -split ','; Post 30 (([int]$y -shl 16) -bor [int]$x) 0 }   # battle test: all of side 1's soldiers as one group, to x,y
        'wheel'  { $n, $x, $y = $arg -split ','; Post 27 ([int]$n) (([long][int]$y -shl 16) -bor ([int]$x -band 0xffff)) }   # wheel:<notches>,<client x>,<client y> (+ in, - out; window px)
        'video'  { Post 8 ([int]$arg) 0 }   # play video n of the DLL's test table (hang, jail, axmen, cart, win_game, intro, credits, castle1, bat_win1, imptitle)
        'shot1x' {   # the game's own frame at 1x (no HD art, no scaling) as shots\<name>.png
            $f = Join-Path $game "lords2hd-shot1x.bmp"; Remove-Item $f -ErrorAction SilentlyContinue
            Post 13 0 0
            $t = 0; while (-not (Test-Path $f) -and $t -lt 50) { Start-Sleep -Milliseconds 100; $t++ }
            Start-Sleep -Milliseconds 200
            if (Test-Path $f) { $b = [Drawing.Bitmap]::FromFile($f); $b.Save((Join-Path $shots "$arg.png"), [Drawing.Imaging.ImageFormat]::Png); $b.Dispose(); Remove-Item $f; "saved $arg.png" } else { "no frame for $arg" }
        }
        'shotview' {   # the picture as it goes to the screen (window size, settings panel included) as shots\<name>.png
            $f = Join-Path $game "lords2hd-shotview.bmp"; Remove-Item $f -ErrorAction SilentlyContinue
            Post 14 0 0
            $t = 0; while (-not (Test-Path $f) -and $t -lt 80) { Start-Sleep -Milliseconds 100; $t++ }
            Start-Sleep -Milliseconds 500
            if (Test-Path $f) { $b = [Drawing.Bitmap]::FromFile($f); $b.Save((Join-Path $shots "$arg.png"), [Drawing.Imaging.ImageFormat]::Png); $b.Dispose(); Remove-Item $f; "saved $arg.png" } else { "no frame for $arg" }
        }
        'capscroll' { Post 12 ([int]$arg) 0 }   # testing: the captured-county scroll with its video
        'centre' { Post 18 ([int]$arg) 0 }   # testing: centre the view on map object n
        'objects' { Post 17 0 0 }   # testing: log the map objects
        'select' { Post 19 ([int]$arg) 0 }   # testing: select army n as a click on it does
        'rec' {   # testing: record frames (rec:15 starts at 15 a second, rec:0 stops; with the GPU rec:30,x,y records a 1:1 1920x1080 crop at x,y of the picture)
            $p = $arg -split ','; $l = 0; if ($p.Count -ge 3) { $l = ([long][int]$p[2] -shl 16) -bor ([int]$p[1] -band 0xffff); if ($l -eq 0) { $l = 1 } }
            Post 21 ([int]$p[0]) $l }
        'bench' {   # benchmark n pictures back to back; prints the averages from the log
            $log = Join-Path $game "lords2hd.log"; $done = @(Select-String -Path $log -Pattern "bench: ").Count
            Post 22 ([int]$arg) 0; $t = 0
            while (@(Select-String -Path $log -Pattern "bench: ").Count -le $done -and $t -lt 600) { Start-Sleep -Milliseconds 100; $t++ }
            (Select-String -Path $log -Pattern "bench: " | Select-Object -Last 1).Line
        }
        'upscale' {   # upscale:<mode>[,<sharpness x100>]  mode 0 bilinear, 1 Catmull-Rom, 2 FSR, 6 FSR with EASU final
            $m, $s = $arg -split ','; if (-not $s) { $s = 20 }
            Post 23 ([int]$m) ([int]$s); Start-Sleep -Milliseconds 300
        }
        'stats' { Post 24 ([int]$arg) 0 }   # the frame-timing overlay: 1 on, 0 off
        'apstyle' { Post 20 ([int]$arg) 0 }   # testing: the army panel's frame kind (0, 1, 2)
        'wasd' { Post 15 ([int]$arg) 0 }   # WASD held: 1 A, 2 D, 4 W, 8 S, 0 released
        'battleend' { Post 11 ([int]$arg) 0 }   # (battleend:1 leaves it where the game puts it)   # testing: show the end-of-battle scroll and video over a running battle
        'edge'   { Post 7 ([int]$arg) 0 }   # mouse held at screen edges: 1 left, 2 right, 4 top, 8 bottom, 0 off
        'char'   { foreach ($c in $arg.ToCharArray()) { Post 28 ([int][char]$c) 0; Start-Sleep -Milliseconds 40 } }   # typed characters (WM_CHAR), as the game reads H and V
        'mods'   { Post 29 ([int]$arg) 0; Start-Sleep -Milliseconds 40 }   # hold modifiers until the next mods: 1 Shift, 2 Ctrl, 3 both, 0 let go
        'alert'  { $p = @($arg -split ',') + @(0, 0, 0); Post 58 ([int]$p[0] -bor ([int]$p[3] -shl 8)) ([int]$p[1] -bor ([long][int]$p[2] -shl 16)) }   # testing (alerts): alert:<cmd>,<message>,<county>,<kind>: 1 post a letter, 2 look for enemy armies and food now, 3 G, 4 H, 5 log, 6 crossed into county <message>, 7 arm the invasion tip, 8 army <message> has been there <county> seasons (army reports; kind 1: give it men of every kind)
        'gamespeed' { Post 31 ([int]$arg) 0 }   # testing: the game speed slider's value (10-100, the game's default 90)
        'key'    {
            if ($keys.ContainsKey($arg)) { Post 4 $keys[$arg] 0 }
            else { foreach ($c in $arg.ToCharArray()) { Post 4 ([int][char]([string]$c).ToUpper()) 0; Start-Sleep -Milliseconds 40 } }
        }
        'shot'   {
            $f = Join-Path $game "lords2hd-shot.bmp"; Remove-Item $f -ErrorAction SilentlyContinue
            Post 0x10 0 0
            $t = 0; while (-not (Test-Path $f) -and $t -lt 50) { Start-Sleep -Milliseconds 100; $t++ }
            if (Test-Path $f) {
                Start-Sleep -Milliseconds 100
                $b = [Drawing.Bitmap]::FromFile($f); $b.Save((Join-Path $shots "$arg.png"), [Drawing.Imaging.ImageFormat]::Png); $b.Dispose()
                Remove-Item $f; "saved $arg.png"
            } else { "no frame for $arg" }
        }
        default  { "unknown step '$step'" }
    }
}
if ($Stop) { Stop-ThisGame }
