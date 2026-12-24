# Tests

Unit tests for the HD patch (`hd\lords2hd.c`) and its tools: 180 tests in about 8 seconds. They need only the compiler
that builds the patch (llvm-mingw, 32-bit). The five hook tests also need a copy of the game's exe.

```powershell
tests\run.ps1                # build and run everything; exit code 0 = all passed
tests\run.ps1 -Filter pak    # only the tests whose name contains "pak"
tests\run.ps1 -Parts 1       # one after another (otherwise six parts run at the same time)
tests\run.ps1 -GameExe "D:\L2HD-test\Lords of the Realm II\Lords2.exe"   # with the hook tests (or set L2HD_GAME_EXE)
```

`tools\make_release.ps1` runs these first and builds nothing if a test fails; it needs `-GameExe` so the hook tests
run too, and takes `-Integration` and `-RefDll` for the slow checks.

Before a release, the slow checks too (about 30 minutes, in a COPY of the game, never your own):

```powershell
tests\run.ps1 -GameExe "D:\L2HD-test\Lords of the Realm II\Lords2.exe" -Integration "D:\L2HD-test\Lords of the Realm II" -RefDll <last release's ddraw.dll>
```

- `integration.ps1`: four seeded battles played hidden, each twice. They must match each other (determinism) and the
  reference DLL; a battle you changed on purpose shows as differing from some second on.
- `mp_selftest.ps1`: the multiplayer layer's own self-test (34 cases), built natively.
- `ai_battles.ps1 -Game <copy>`: the computer battle AI's numbers, not a pass/fail check. It plays maps × odds
  (the custom battle screen's advantage arrows: computer stronger, even, weaker), seeded and hidden. Per battle it
  prints how often the computer switched between attack and defence, its charges, the first contact, the seconds its
  archers stood isolated or in melee, each side's shots, and the men left on each side. `-Ini Game.BattleAI=1`
  plays Hard and `Game.BattleAI=2` Legendary; `Debug.AiParts` (a sum of 1 steady mode, 2 archers, 4 melee, 8 unit
  counters, 16 target picks, 32 advancing under fire, 64 regrouping, 128 the archers' target, 256 the weaker
  defender's late attack) runs only those rules.
  - `-Roles cpuatt,cpudef`: the computer attacks (you defend, the screen's default) or defends; `-Players
    stand,charge`: you stand, or Mop-Up at the start; maps include the sieges `palisade`, `acre` and `keep`.
  - `-Ini 'Debug.TestOrder=hold:melee attack:archers:50,55@200'`: the new battle orders (B2) at set battle steps
    (verb[:who][:x,y[+x,y...]][@step]; verbs stop, hold, attack, queue, qattack, skirmish, unskirmish, holdfire,
    fireatwill, move; who all, archers, melee, enemy or a group number); the battle log shows each order at work.
  - `-Ini 'Debug.TestArmies=<attacker>/<defender>'`: a custom battle's armies, each the 11 counts by type (peasants,
    crossbows, maces, swords, pikes, archers, knights, catapults, towers, rams, oil), then maybe a hired type and its
    count. `lords2hd.log` then has a "battle figures" line: the men per figure, the figures, the groups, the men
    placed and left out. `Debug.MoreFiguresParts` (1 damage tiers, 2 engines, 4 strength bars) measures `MoreFigures`
    one part at a time.
  - Battles end at a wall-clock cut, so under load they reach different battle seconds: `-Logs <saved logs>
    -AtSec 150` summarises saved battle logs at one battle second, playing nothing. Compare two runs of the same
    battle second by second over the seconds both have, not by their last hash.
  - A battle "second" in the log is 82 logic steps, not a second of real time: each hash line is stamped with its
    step, and a `wall` line after it gives the real time those 82 steps took (the game speed slider and the battle
    speed keys change it, never the hashes). `-AtMenu gamespeed:50` sets the game speed slider at the main menu,
    `-Paused 'key:{ADD}'` presses keys while the battle is still paused, and `-Running 'wait:10','key:{ADD}'` once it runs.

Set `L2HD_TOOLS` to the tools folder if llvm-mingw is not on PATH (as for `hd\build.ps1`). Output goes to
`tests\out` (not in git). A failing run keeps its temp folder and prints where the patch's log of the run is.

## What is tested

| File | What |
|---|---|
| `t_core.c` | the memory guard, the art pack, the upscalers, HD video frames, WAV files and the music cut, CRC-32 |
| `t_battle.c` | walking distances, Mop-Up, engagement, archers, group routes, the jitter fixes, reading the field's crossings, the battle minimap, soft shadows (a troop's shadow against the dark parts of its figure), the winter battlefields' bare ground, the F10 Battles switches |
| `t_ai.c` | the battle log's computer AI lines (each group's decisions, the archers' cover count); enemy tactics on Hard: the steady mode, the archers, soldiers helping attacked archers, the melee advancing smoothly and charging together, the crossing assault (parking, the archers' place, the storm, waiting at a jam), soldiers stepping out of burning oil (sieges too); on Legendary: the unit counters, target picks, advancing under fire, regrouping, the archers' target |
| `t_orders.c` | the new battle orders in the order's facing byte: never passed to the game as a formation, stop, hold (no chasing), attack-move (melee charges what it meets, archers stop to shoot), the queue, skirmish, hold fire, a plain order ending them, the multiplayer send (only when every PC runs this DLL), `[Debug] TestOrder`, and nothing changed without them |
| `t_campaign.c` | the wheat, castle cap and besieged castle fixes; the county minimap's HD picture only on the map it was made from |
| `t_countylooks.c` | County looks: each county's look from happiness (your own counties only) and enemy armies or burning industries, the cell kinds, neighbours from the map's table (and which rows lie half a cell left), the scars (kept clear of fields, the same on both sides of a cell edge), the county's colour easing off at its edge, the tile cache, which charred fields burn (none on towns) and the fire pictures |
| `t_crest.c` | Coats of arms: the crests folder and its row on F10, a picture cut to its drawing, a file that is no PNG, which frames are shields, whose crest goes where (alone, multiplayer, Mine only, Off), what is drawn and what is left alone, and the shields laid on a battle's panel |
| `t_settings.c` | the code's defaults and the shipped ini; F10 changes saved and read back; the README's F10 table |
| `t_input.c` | the scroll keys (WASD, arrow keys), A in battles, frame copy numbering, a late frame's one repeat (at any refresh rate), the monitor's own refresh clock, the half-drawn guard, moved windows, the battle wheel zoom, the county map zoom-out (the wheel, its switch, clicks on the zoomed-out map, an army selected on it) |
| `t_qty.c` | the quantity boxes and Shift/Ctrl clicks: typed numbers reached by the game's own arrows (its limits, one multiplayer message to every player for taxes and a custom battle's troops, none for siege engines), where each box sits on its number, the text-box keys, mouse, clipboard and undo, drawing on the picture shown, hidden under the settings panel |
| `t_hooks.c` | `install()` on a real Lords2.exe: every hook goes in (4:3 and widescreen); no NULL trampoline called |
| `t_morefigures.c` | more figures in large battles (`MoreFigures`, off as shipped): the men per figure just below and above each limit, the exact count against the game's own group loop over made-up armies, mixed types, small armies, hired men, engines, garrisons, the 12 starting places; the damage tiers, the engines' men and the strength bar; nothing in multiplayer or switched off; a loaded battle; its hooks |
| `t_town.c` | the Town Center's peasants in front of its animations (`TownPeasantsOnTop`): their places read from the game's tables, drawn again only inside the rectangle an animation just drew (the frame and the HD layer), in the game's order, nothing else touched, off as the original |
| `t_retreat.c` | leaving a battle early (`RetreatFix`, off as shipped): off, multiplayer and other callers get the game's own; Autocalc writes the battle back (and the siege's damage) before the game's autocalc; Surrender hands the castle to the attacker (as at its flag); Retreat ends the battle as the game's own retreat (the winner, the result, back to the campaign) as attacker and defender, in a custom battle too; raised peasants and garrisons get Autocalc; its hook |
| `t_battlespeed.c` | the battle speed keys: the steps run at 0.5x, 1x, 2x and 3x, off in multiplayer and outside battles, the keys and their typed character, back to 1x after a battle, the note and its drawing, the test driver's keys, the setting |
| `t_screenfix.c` | the screen and sound fixes (`ScreenSoundFixes`): the won battle's fanfare, typing over a field's default, No on "Cannot garrison castle", a castle-less county's barracks, the levy slider against the game's own percent loop, the music counting the county taken; their six sites in the game's exe |
| `t_panel.c` | the county map's side panel in HD: frames the game copies whole (its place_sprite) stamped where they landed, only on matching pixels, not index 0, not moved by the blitters' clip globals; the letters under them cleared; the zoomed-out map's pass only recorded; the panel's icons with soft edges over the plate's HD, the same when stamped again, only on the county map's panel and only over the plate |
| `t_text.c` | the sharp letters' soft edges: inside a letter its own colour, a straight side where it was, the steps of a diagonal blended, the corners the EPX rule rounds showing the HD art under them (not the doubled colour), the same pixels when drawn again, hard between the letter's own colours, nothing with SharpText off, nothing changed away from letters |
| `t_record.c`, `test_captain_record.py` | the battle record (`[Debug] BattleRecord`): its hooks (off as shipped, all or none, the game's memory only read), a scripted campaign against `record_golden.txt`, the same with captains on against `record_captains_golden.txt`, and the reader `tools\captain_record.py` (Python), which works the captain rules out again from the record |
| `t_captains.c` | army captains (`[Game] Captains`, off as shipped): the 7 bytes, names, levels and backgrounds, every lord's army and no county defenders, split and join, experience by the strength beaten, retreat and surrender, maiming, the debug switches, nothing written when off, in multiplayer or a custom battle, only those bytes written, the panel's keys and numbers. Included last, with the record's tests (their install tests fragment the 32-bit test process) |

## How it works

- `tests.c` includes the patch's own source, so the tests can call its `static` functions directly.
  - The patch's `DllMain` is renamed away there, so its start-up (settings, hooks into the game) never runs.
  - `GetModuleHandleA(NULL)` gives the copied game exe while the hook tests have one mapped.
  - The shipped DLL is built from `hd\lords2hd.c` alone and is not changed by the tests.
- The patch reads the game's data and patches its code at fixed addresses (`FIG(i)` at 0x00554480 and others).
  - `host.c` is linked at 0x00300000, and its zero-filled array covers the game's whole image (0x00400000-0x005e9000).
  - It loads the test DLL, so tests can build a made-up game state there (`game_mem.h`), or copy in a real exe's
    sections (`t_hooks.c`).
  - Game memory from 0x00410000 is cleared before each test.
- The patch's hooks call the game's own functions through `o_*` pointers. The tests point those at small stand-ins.
- `run.ps1` lists every `o_*` trampoline in the source into `tests\out\tramps.h`, so the hook tests can see which
  stay NULL.
- Each test gets a fresh game folder in `%TEMP%\l2hd-tests-<pid>\<test name>` (`g_gameDir` points there).
- `t.h` is the framework:
  - `TEST(name) { ... }` registers a test.
  - `CHECK(cond)` and `CHECK_EQ(a, b)` record a failure and go on; `REQUIRE(cond)` ends the test.
  - A crash inside a test is caught and reported, and the run goes on.

## Adding a test

Put it in the file for its area as `TEST(what_it_checks) { ... }`. Use made-up data only: no game exe bytes, saves or
art in the repository. When a test finds a bug in the patch, the fix and its test go in together.

The plan and its status are in `PLAN.md`.
