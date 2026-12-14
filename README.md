# Lords of the Realm II HD

An unofficial fan patch for the GOG and Steam versions of **Lords of the Realm II**. It fills a
modern widescreen monitor, shows the game's art and videos at double detail, and fixes how battles
play. You need your own copy of the game; the patch changes none of its files.

Current version: **1.10.0** · [Download](https://github.com/skaldic/lords2-hd/releases/latest) ·
[Watch what's new in 1.9.0](https://github.com/skaldic/lords2-hd/releases/download/v1.9.0/lords2hd-1.9.0.mp4) ·
[Community Discord](https://discord.gg/uBzaMGjUR)

![The armoury, widened](https://github.com/skaldic/lords2-hd/releases/latest/download/armoury.jpg)

## New in 1.10.0

- **Campaign alerts** (F10 → Alerts, all off by default): "Go there" on a county's letter, a history of
  this session's letters and warnings (H), a warning when another lord's army reaches your borders, a
  warning for counties whose food lasts a season or less, and the computer's moves wait while such a
  warning is unread.
- **County map views** (F10 → County map, all off by default): your counties tinted by happiness, food,
  people or garrison; their figures when you point at one; a ledger of your counties (L). A **middle
  zoom**: the wheel stops half way before zooming right out.
- **Hold position:** H holds the selected groups (H again lets them go): they fight only an enemy right
  beside them, and their archers don't step back.
- **Seasons on the battlefield:** spring, summer and autumn details on the field (with `Seasons` on, the
  default).
- **Retreat, Surrender and Autocalc in the middle of a battle** (off by default; a battle rule): they
  keep what the battle did so far, and Surrender hands the castle over.
- **Quicksave** (F6, F7 twice to load) and **a save at each battle's start**, both off by default.
- **Difficulty explained:** on the new game's screen, the Difficulty list says what each level changes.
  The **result scroll** stays 6 seconds after its video, unless you click.
- **Enemy sieges need:** a too-weak computer army now gathers with others instead of standing still.
- **Mods:** a `mods\` folder overrides the game's files and the HD art, in a load order; campaign maps
  from `.l2map` files fill the empty map slots. **Jen With a B's Mod Manager** is rewritten into the
  patch. See [Mods](#mods).
- **Look:** the county map's tiles rebuilt with their real neighbours (no more seam lines on the coast);
  the side panel in HD with new art; new Town Center art for every season, with the peasants in front of
  the buildings; **County looks** (F10 → Experimental, off by default): ruined counties look it, happy
  ones have richer crops, your pillaged unhappy counties burn.
- **New advisor lines** by Von Djangos: "Victory!", mutinous troops and starving troops.
- **Fixes:** stuck armies no longer stop halfway into a square (by ldnunes); after loading a save the
  computer's armies, mobs, merchants and carts move again at once; a won battle plays its fanfare;
  Escape before the main menu skips the videos instead of quitting; the Town Center's selection box no
  longer leaves lines on the map; with Mandatory ASLR forced on, the game starts unpatched instead of
  crashing; and more screen and sound fixes.
- **1.9.0 and 1.10.0 players can play together**, with the original rules; see [Multiplayer](#multiplayer).

### Known issues in 1.10.0

- The seasonal Town Center has no pavilion at the bottom right.
- The rebuilt county map tiles cover the campaign map; tiles only used on other maps keep 1.9.0's look.
- The battlefield still judders a little while it scrolls.

## New in 1.9.0

- **Experimental: a 2.5D battlefield** (off by default: F10 → Experimental). Work in progress, for field
  battles (sieges later), from the next battle. **2.5D battlefield** shapes the ground from the map
  (hills, valleys, woods on high ground) and lights it by the sun; it needs Battle zoom-out.
  **High ground** (single player): arrows and bolts shot up at higher ground do less damage, and on
  Legendary shots down do more, and Legendary's computer holds hills with its archers on top. Still
  rough; see [Known issues](#known-issues-in-190).
- **Enemy sieges need** (F9 → Battles): a computer lord besieges a castle only with 2x or 3x the men
  inside it. Any army, the original, is the default.
- **Garrison sizes** (F9 → Castles; single player): each kind of castle can hold its own number of men,
  from 100 to 2000, and computer lords plan for the same sizes. Original is the default.
- **Soldiers in big battles** (F9 → Battle screen; off by default, a prototype): more soldiers on the
  field in large battles, each standing for fewer men.
- **Group lanes** (F9 → Movement; on by default; single player): an ordered group marches in lanes
  side by side, in single file only where the ground narrows.
- **Numbers can be typed**: the number beside a quantity's arrows is a box; type the number and press
  Enter. Shift, Ctrl or both on an arrow count 10, 100 or 1000 clicks. By ldnunes.
- **Run as administrator** (F10 → System, on by default): turned off, Steam's copy of the game restarts
  as your own account instead of as administrator. By ldnunes.
- **Fixes:** a double click on a man in a Modern battle, or on an army bar card, now counts as a double
  click; Modern right clicks count even when the game runs slowly; the moat on a winter siege's minimap
  stays wintry; the zoomed-out county map stays zoomed out under menus, windows, Game Help and between
  turns; with an army selected, a click on File, HD or the side panel no longer sends the army off.
- **1.8.0 and 1.9.0 players can play together**; see [Multiplayer](#multiplayer).

### Known issues in 1.9.0

- The battlefield judders a little while it scrolls, row by row. It's the game's own drawing; a new
  battlefield renderer planned for the next release replaces it.

## New in 1.8.0

[Watch 1.8.0's new features (77 s)](https://github.com/skaldic/lords2-hd/releases/download/v1.8.0/lords2hd-1.8.0.mp4)

- **Modern battle controls** (off by default: F9 → Battle screen → Battle controls → Modern): the left
  button selects whole groups and the right button orders them, with attack-move, stop, hold, hold
  fire, skirmish, waypoints, line-ups and control groups on Ctrl+1-9. Classic, the game's own controls,
  stays the default. See [Modern battle controls](#modern-battle-controls) for every button and key,
  and [Multiplayer](#multiplayer) for how it works there.
- **The battle screen**: the army bar (a card for each of your groups), a gauge of both armies' men
  left, a report of each side's losses after the battle, and keys for the battle's speed (Numpad + and
  -, 0.5x to 3x; single player).
- **Battle movement** (single player): blocked units find their way with a new search (A*), groups
  march at the pace of their slowest unit and gather again after a bridge or gate, catapults stop near
  a taken firing spot, and units queueing at a bridge or gate stand still. Mop-Up skips enemies closed
  in by their own men and waits less when a way is blocked. Optional: Mop-Up can keep your archers
  shooting (off by default).
- **Battle settings on a scroll of their own**: F9. Each of the new battle features has its own switch.
- **A darker Town Center**: the seasonal Town Center has a darker castle and darker peasants, on by
  default (F10 → Display → Darker Town Center; `DarkTownCenter=0`: the art as its artists made it).
  Adjusted from the art by AllYourBases and CaptainRoberts (see [NOTICE.md](NOTICE.md)).
- **Seasonal battlefields**: with Battle zoom-out on, the open field, the castles and the battle minimap
  follow the season (spring green, autumn gold, or winter snow with patches of bare ground) with `Seasons`
  on, the default. A custom battle keeps the last campaign's season, or summer if none was played since
  the game started. Optional: softer troop shadows, tinted for the season (`SoftShadows=1`; off by default).
- The HD county map's roads are as bright as the original's, and the blue lord's shield in battles is blue
  (`BlueShield=0`: grey, as in the original).
- **Drawing on the graphics card**: a new picture that comes late waits for one repeat of the last one
  at most. Before, on screens above 60 Hz, only a few new pictures a second could reach the screen.
- **Drawing on the processor with FSR**: zoomed-in battles run faster, because FSR now skips the parts
  of the battlefield that HD art covers.
- **Slow ground in battles** (`PathCountersFix`, single player): the game's own route search now counts
  slow ground in the bottom third of the field too. It doesn't matter with the new A* search on, which
  is the default. The open-lords2 project found the bug.
- **Custom maps**: the county minimap no longer shows another map's shading over a custom map. A custom
  map's minimap is the game's own, enlarged.
- **The game's own Full screen option** (on its Options scroll): turning it off now puts the game in a
  window. Before, the window could stay black, at every later start too. The option now switches the
  patch's own `Fullscreen` setting. By ldnunes.
- **Updates add new settings to your `lords2hd.ini`** and change nothing else in it, and the zip no
  longer has an ini that would replace yours.
- **1.7.0 and 1.8.0 players can play together**, in Classic with the original rules; see
  [Multiplayer](#multiplayer).

![A battle with the army bar and the strength gauge](https://github.com/skaldic/lords2-hd/releases/latest/download/battle.jpg)

![The same battlefield in spring, summer, autumn and winter](https://github.com/skaldic/lords2-hd/releases/latest/download/battleseasons.jpg)

## New in 1.7.0

[Watch 1.7.0's new features (79 s)](https://github.com/skaldic/lords2-hd/releases/download/v1.7.0/lords2hd-1.7.0.mp4)

- **Jen With a B's Mods**: Jen With a B's Lords II Mod Manager, built into the patch with Jen's
  consent, so one `ddraw.dll` does it all. Open it with F11 or Mods on the menu bar. It has fixes (the
  food ration exploit, multiplayer messages that closed by themselves, Esc twice in 4:3) and mods for
  fields, pillaging, castle doors and garrisons, siege maps, game speed, the Black Death, population,
  resources, army size and each unit's stats and costs. Every mod starts at the original game's value;
  see [Settings](#settings).
- **Internet games**: host or join a game listed on the mod's lobby server, with no address and no
  port forward. The host decides the campaign fixes; see [Multiplayer](#multiplayer). 1.6.0 and
  1.7.0 players can't play together.
- **Enemy tactics**: on Hard and Legendary every computer lord's army fights (in a campaign, lords 3
  to 5 used to stand still), and a lord that marched on you on the campaign map attacks in the battle.
- Games installed with the CD's folder layout no longer get a black F10 scroll, and the county map
  stays zoomed out while a letter is up.

## New in 1.6.0

[Watch 1.6.0's new features (67 s)](https://github.com/skaldic/lords2-hd/releases/download/v1.6.0/lords2hd-1.6.0.mp4)

- **Enemy tactics: Hard and Legendary** (now F9 → Battles). The computer stops switching between attack
  and defence every few seconds, keeps its archers behind its soldiers, charges together and storms a
  bridge you hold instead of pouring onto it. Legendary adds picked targets, regrouping and unit
  counters (pikemen against knights, swordsmen against pikemen). Normal, the game's own, stays the
  default; see [Game fixes](#game-fixes).
- **The Town Center follows the season**: spring green, autumn gold and winter snow, with new idle
  peasants, community art by AllYourBases and CaptainRoberts. F10 → Display → Seasonal Town
  Center; Off shows the original.
- **The mouse wheel zooms**: on the county map it shows the map twice as wide and tall (one notch
  stops half way), and in a
  zoomed-out battle it zooms in round the cursor, up to the normal size (or 4x).
- **Battles:** a formation next to stakes, a wall, the gate or the moat holds its line; archers don't
  chase after a fight, and behind stakes they stay put; only knights and macemen go a long way round in
  Mop-Up; a box selection brings its units together again.
- Cleaner shorelines and grass edges on the battlefield.
- The arrow keys scroll the map and the battlefield, and A scrolls left in battles; the Town Center
  window no longer leaves a strip of map beside it.

![The Town Center in spring, summer, autumn and winter](https://github.com/skaldic/lords2-hd/releases/latest/download/seasons.jpg)

![The county map, and zoomed out with the mouse wheel](https://github.com/skaldic/lords2-hd/releases/latest/download/countyzoom.jpg)

## New in 1.5.0 (and 1.5.1)

- **1.5.1:** zoomed-out battles no longer freeze on their first picture, and the Town Center window
  stays still when you move peasants.

- **Battles: improved pathfinding, cohesion and engagement.** Units no longer step back and forth when a friend is in the way, an army
  sent round a forest keeps together instead of trailing in single file, idle soldiers fight the
  enemy beside them, and archers step back from a charge and slip out of melee once a soldier takes
  over. Mop-Up keeps going until the field is clear. Both sides get the same rules, and each change
  has its own switch on F10's new **Battles** tab.
- **The videos are sharper:** the intro, the credits and the castle, battle and siege videos play
  with every frame upscaled.
- **New widened paintings:** the armoury's side passages lit by its torches, the castle builder's
  brick wall, and seamless sides on the custom game, battle setup, greatest nobles and results
  screens. The town keeps the original's grain in its grass and dirt.
- **Minimap outlines** (now F9 → Battle screen): troops on the battle minimap get a thin dark ring, so they
  stand out, the black player's especially.
- Zoomed-out battles no longer freeze while scrolling over a forest, and clicks work across the whole
  battlefield.
- Widescreen is on by default, and 4:3 no longer crashes at a yes/no question.

![Original video and the upscaled frames](https://github.com/skaldic/lords2-hd/releases/latest/download/videos.jpg)

| | |
|---|---|
| ![Castle builder](https://github.com/skaldic/lords2-hd/releases/latest/download/castle.jpg) | ![The town](https://github.com/skaldic/lords2-hd/releases/latest/download/town.jpg) |
| ![F9 → Controls, with the Modern battle controls on](https://github.com/skaldic/lords2-hd/releases/latest/download/controls.jpg) | ![F9 → Battles, with Enemy tactics](https://github.com/skaldic/lords2-hd/releases/latest/download/tactics.jpg) |
| ![Custom game](https://github.com/skaldic/lords2-hd/releases/latest/download/custom.jpg) | ![Battle setup](https://github.com/skaldic/lords2-hd/releases/latest/download/skirmish.jpg) |
| ![County map](https://github.com/skaldic/lords2-hd/releases/latest/download/map.jpg) | ![Kingdom overview](https://github.com/skaldic/lords2-hd/releases/latest/download/overview.jpg) |

The screenshots are hosted on the release: this repository holds no game art.

## What it does

**Picture**
- Runs fullscreen at your monitor's resolution, without switching its display mode
- Fills widescreen monitors: the county map, the kingdom overview and battles show more of the world,
  and the full-screen paintings are widened
- Battles can zoom out to show four times the field, and the mouse wheel zooms back in round the
  cursor; on the county map the wheel shows four times as much of it
- The Town Center (community art) and, with Battle zoom-out on, the battlefields change with the seasons
- Double-detail paintings, ground, buildings, troops, noble portraits, minimap, panels, lettering and
  videos
- Drawn by the graphics card (Direct3D 11) and upscaled with AMD FidelityFX Super Resolution 1, with
  the HD art or without it (the original art, scaled cleanly); a locked 60 frames a second in battles
  and on the map, with the game's own speed unchanged

**Battles**
- Units wait for a friend in the way instead of turning back, and stop beside a taken place instead of
  dancing round it
- Groups ordered round a forest, river or other obstacle keep their shape and their route, and your
  groups stay where you left them (the game no longer re-forms them every few seconds unordered)
- Idle soldiers fight an enemy within a few cells (knights a little further), but never wander more
  than 4 cells from where they stood and let a fleeing enemy go, so a group can't be baited away; and
  only when they aren't outnumbered by the enemy there and coming up behind it, so a few pikemen
  holding a gap stay in it; a formation standing next to stakes, stones, water, a castle wall, the gate
  or the moat holds that line and fights only an enemy right beside it, even after a fight
- Archers shoot the enemies fighting their soldiers first, never chase after a fight, step back from soldiers charging them and
  keep shooting (behind stakes, a hedge or water they stay put), and step out of melee once one of
  their soldiers reaches their enemy
- Mop-Up hunts down every enemy it can walk to, and your orders still take over; only knights and macemen go
  a long way round for one, slower troops take the enemy at hand
- A tougher computer if you want one: Hard and Legendary enemy tactics (see Game fixes)
- Blocked units find their way with a new search (A*); groups march at the pace of their slowest unit
  and gather again after a bridge, gate or gap; a catapult stops near a firing spot that's taken
- Optional Modern controls (select whole groups, right-click to order, attack-move, control groups),
  in multiplayer too
- An army bar with a card for each of your groups, a strength gauge, a report of the losses after the
  battle, and keys for the battle's speed
- Each of these on its own switch in the battle settings (F9)
- Troops outlined on the battle minimap, if you like (F9 → Battles)

**Comfort**
- An in-game settings panel on F10, drawn as one of the game's scrolls; an FPS counter on Ctrl+F10
- An army scroll beside the side panel while one of your armies is selected
- W, A, S, D scroll the map and the battlefield; `,` and `.` (or the `<` `>` buttons) jump between
  your counties, or your armies
- Fresh diplomatic letters where the game left the letter empty
- Numbers can be typed: the number beside a quantity's arrows is a box (the merchant, the armoury,
  splitting an army, sending supplies, a gift of gold, taxes, siege engines, a custom battle's troops);
  click it (or point at it), type the number (it replaces the one shown) and press Enter or click
  elsewhere (Esc drops it); a sale at the merchant shows its minus. The boxes need Scale=smooth (the
  default). It edits like a text box: a second click places the caret, as do the arrow keys,
  Home/End, Backspace/Delete, Shift or a drag to select, a double click or Ctrl+A for the whole number,
  Ctrl+arrows and Ctrl+Backspace/Delete by word, Ctrl+C/X/V/Z; Up/Down step the number (Shift, Ctrl:
  10, 100, 1000), Tab goes to the next box. A click on an arrow with Shift, Ctrl or both counts 10, 100
  or 1000 clicks (the rations' arrows too)
- Foam rolling in along the coast; message scrolls centred over the map or battlefield; a smaller
  mouse cursor; tutorial scrolls off, once, or every time
- The dialogue and unit voices restored to full quality (with Lords2Resounded), the disc-quality
  videos included, and the hi-fi soundtrack if you add it (below)
- Leaves the CPU mostly idle: the original redraws thousands of times a second; the patch runs it at
  120
- Every feature can be switched off, in the F10 panel or in `lords2hd.ini`

## Modern battle controls

They're off by default. Turn them on with F9 → Battle screen → Battle controls → Modern, and they start
with the next battle. F9's Controls tab shows this list in the game.

| Press | What it does |
|---|---|
| **Selecting groups** | |
| Left-click a man | Selects his group |
| Double-click a man | Selects every group of his kind in view |
| Drag a box | Selects every group it touches |
| Shift + click or drag | Adds or removes groups |
| F2 | Selects the whole army |
| Esc, or left-click the ground | Deselects |
| **Orders** | |
| Right-click the ground | Moves there |
| Right-click an enemy | Attacks it |
| Drag with the right button | Lines the groups up along the drag |
| Shift + right-click | Adds a waypoint |
| A, then left-click | Moves there and attacks anything on the way (attack-move) |
| S | Stops |
| **Stances and formations** | |
| H | Holds position, without chasing |
| F | Hold fire, on or off |
| K | Skirmish, on or off: archers keep their distance |
| L | Forms a line |
| C or V | Forms a column |
| **Control groups and scrolling** | |
| Ctrl + 1-9 | Stores the selected groups on that key |
| Shift + 1-9 | Adds them to that key |
| 1-9 | Selects that key's groups; pressed twice, also moves the view there |
| Arrow keys | Scroll the battlefield (W, A, S and D don't scroll in Modern battles) |

A left click on the battle minimap moves the view there.

## Game fixes

Bugs of the original game are fixed in single player, each with its own switch under `[Game]` in
`lords2hd.ini`:

- **Mop-Up** (`MopUpFix`, F9 → Battles → Mop-Up fix): your troops keep fighting after their first
  kill instead of standing idle, and pick the nearest enemy they can actually reach
- **Improved pathfinding** (`JitterFix`): no stepping back and forth, no swapping places over and over
- **Group cohesion** (`GroupMoveFix`): groups keep together round obstacles
- **Improved engagement** (`EngageFix`): idle soldiers and archers react to enemies close by, as
  described above
- **Hold position** (`HoldOrder`): select troops and press **H**; they fight only an enemy right
  beside them and their archers don't step back, until you give them a new order (H again lets them
  go). For swordsmen guarding a castle's stairs
- **Slow ground** (`PathCountersFix`): the game's own route search counts slow ground in the bottom
  third of the field too. Found by the open-lords2 project. With A* routes on, it no longer matters
- **The computer's castles** (`CastleCapFix`): a computer lord no longer starts a castle in every
  county at once (the Bishop's royal castles everywhere)
- **Wheat** (`WheatFix`): a wheat field lost after planting costs its grain once, not twice
- **Besieged castles** (`SiegeGarrisonFix`): no army can enter or strengthen a castle under siege
- **Leaving a battle early** (`RetreatFix`, off by default: it changes a battle rule): Retreat,
  Surrender and Autocalc in the middle of a battle keep what the battle did so far. The original
  autocalced from the armies as they marched in, so every man already killed stood again and the
  castle's damage was lost. With it, Autocalc decides the battle from the men still standing (the
  castle still counts as whole) and the castle keeps its damage, its lord paying the repairs.
  Surrender hands the castle over: the attacker takes the county and its castle and the garrison is
  lost, as when the castle is stormed. Retreat really withdraws: the enemy wins the field, your army keeps half of each troop
  type (a type of 10 men or fewer is lost; hired troops stay whole) and lives on with 50 men or more;
  a siege is lifted. Raised peasants and castle garrisons can't withdraw: Retreat is Autocalc for
  them. Found by the open-lords2 project (B76)
- **Screens and sounds** (`ScreenSoundFixes`), in multiplayer too, as they change only what you see and hear.
  Found by the open-lords2 project:
  - a won battle plays its fanfare: the game ships `Ff_win.wav` but only ever played the defeat one
  - typing a name over a default replaces it ("Ed" over "Player1" gave "Edayer1")
  - No on "Cannot garrison castle" closes the box (it stayed up over the map)
  - a county without a castle says "Barracks for 0 troops", not 2500
  - the levy slider shows the share of men really taken (it showed the share asked for when the county's
    happiness allowed less)
  - the music changes with the county you take that crosses into a new share of the land (it changed one county late)
- **Loading a save** (`LoadFix`): the computer's armies, peasant mobs, merchants and carts move again at
  once after a load; the game kept no map of where they may go in its saves, so they stood still until the
  season ended. Found by the open-lords2 project (their B108). Multiplayer: the host decides
- **Stuck armies** (`MarchFix`): an army no longer stops for good halfway into a square, unable to march and
  drawn half a square away from where a click picks it. An army already stuck in a saved game finishes its step
  at the end of the turn, or as soon as it's given an order

Not a fix but a choice: **Enemy tactics** (`BattleAI`, F9 → Battles). Normal is the game's own battle AI.
On Hard, in field battles, the computer picks attack or defence once instead of switching every few
seconds, keeps its archers behind its soldiers (shooting, stepping back from yours, and walking up into
range when its soldiers are fighting out of their reach), sends its
nearest soldiers to help archers you reach, and moves its soldiers up together and charges together.
When it attacks a bridge or other narrow crossing you hold, it no longer pours everyone onto it at once (the
ones behind used to set off on the long way round): its soldiers wait in a line on their bank while its
archers shoot at your men there from the side, and once they're all in place they storm it together when
your men there are down to half of its soldiers (after about 10 s of shooting), when it's free, or after
about a minute when it's the stronger army.
In sieges too, its soldiers step out of your burning oil and don't walk back in while it burns (they used
to stand in it until they died).
Legendary plays like Hard, and also:
- when it attacks, its knights ride for your archers and its pikemen for your knights, no more than two
  groups on one of yours;
- shot at from afar, it keeps closing in instead of charging at once;
- a beaten group falls back behind its archers while the battle goes badly, and comes back to finish you off;
- its archers shoot your archers first, unless your soldiers are close;
- a weaker army still attacks after a long wait, instead of waiting for you forever;
- units counter each other, for both sides: pikemen hit knights twice as hard and knights hit pikemen softer,
  swordsmen are strong against pikemen and maces against knights, and knights and swordsmen cut down the
  lightly armoured (peasants, archers and macemen, who hit hard but fall fast; crossbowmen are armoured).

At any Enemy tactics level, F9 → Battles → Enemy sieges need can make a computer lord besiege a castle
only with 2x or 3x the men inside it, or 1350 men (9/10 of the army limit) when that is more; too weak, its army goes for
another county or gathers with its lord's other armies until it is strong enough. It starts at Any army (original).

In multiplayer, Enemy tactics, the battle fixes and the new battle movement stay off, so everyone plays
the same battles.

## Multiplayer

The download includes `dplayx.dll`, the LotR2 Fix multiplayer layer by Wolfe and Socius of the
Lords of the Realm II community. It replaces Windows' DirectPlay with its own network code over TCP
port 47700, checks every turn that all players' games agree and repairs them if not, and fixes the
game's own multiplayer desyncs. Every player needs the same `dplayx.dll`.

- Multiplayer offers four ways in: **Host an internet game**, **Host a private game**, **Join an
  internet game** and **Join by address**.
- **Internet games** are listed on the mod's lobby server: no address and no port forward, and nobody
  sees anyone's IP address. Anyone can join a listed game; it can also be joined by address.
  `relay_host=0` in `lords2hd.ini` `[Multiplayer]` removes "Host an internet game".
- **Private games and joining by address:** the host allows the Windows Firewall prompt; the others
  must reach the host's TCP port 47700 (same network, a port forward, or a VPN such as ZeroTier,
  Tailscale or Radmin) and type the host's address. GameRanger works as before.
- The game keeps running when you switch windows, so nobody waits for you.
- **Game fixes:** the host decides. Its campaign fixes (food ration, wheat, castle cap, siege garrison,
  and since 1.10.0 stuck armies and the fix after loading a save) run when every player has the same
  version of the patch; otherwise everyone plays the original rules.
  The battle fixes, the new battle movement and Enemy tactics stay off in multiplayer.
- **Battle controls:** each player plays their own, Classic or Modern, unless the host sets
  `HostBattleControls=Classic` or `Modern` in `lords2hd.ini` `[Game]`: then everyone plays that one.
  If any player doesn't have this same version of the patch, everyone plays Classic. A Modern
  order given while the battle is paused goes out when it runs again. In Classic, clicks
  give no orders while it's paused, as in the original game.
- **1.9.0 and 1.10.0 players can play together**, but then everyone plays the original rules with
  Classic battle controls and no mods. For the fixes, Modern and mods, every player needs 1.10.0. 1.10.0's
  other new rules (hold position, Retreat in the middle of a battle, the alerts' pause) stay off in
  multiplayer.
- **1.8.0 and 1.9.0 players can play together**, with Modern and the host's fixes as before: 1.9.0's
  new rules (high ground, enemy sieges, garrison sizes, more soldiers, group lanes) stay off in
  multiplayer.
- **1.7.0 players can play with 1.8.0 or 1.9.0 players.** Everyone then plays Classic, with the original
  rules: the campaign fixes are off. For Modern or the host's fixes, every player needs 1.8.0 or newer.
- **The lobby shows each player's version.** On the setup screen, each human player's empty portrait
  shows their patch version, your ping to them and whether they can play the host's fixes (red when a
  player makes the game fall back). The host's portrait shows the rules the game will play. The game list
  of a typed address shows the host's version, whether its game plays the fixes and your ping to it.
- **When a game falls back** to the original rules or Classic battle controls, a banner says so as it
  starts, and which player causes it (another version, or a fix their game can't run). A refused join
  says why: another version, other multiplayer settings, the game has started, or it's full.
- **Resuming a saved game:** every player needs their own copy of the save (the host's `.sva`, each
  joiner's `.svb`). When the host loads one, each player's copy is checked first. A missing or
  different copy is replaced by the host's (with your own view kept; an old different copy is kept as
  `.svb.old`), and a banner says what happened. Players with 1.9.0 or older load their own copy as before.
- **Multiplayer logs:** each multiplayer game writes a folder `lords2hd-mp\<date and time>\` in the
  game's folder from the moment a second player joins the lobby, with what's needed to debug the
  session: the logs (stamped with one session clock, so all players' logs line up) and a summary of the
  session. If a game desyncs or crashes, **every player** zips their folder for that game and posts it
  on the [community Discord](https://discord.gg/uBzaMGjUR) or in an issue. The ten newest games are kept.
- **Mods:** they load in a multiplayer game only when every player has the same mods (the same files,
  whatever the folders are called). Otherwise nobody's mods load in that game and everyone plays the
  original rules, as with players on different versions; F10, System, Mods then says why. Maps from
  `.l2map` files are mod files too: every player needs the same ones.

## Mods

A mod is a folder in `mods\` in the game's folder, holding files with the game's own names: they are read
in place of the game's files, which stay as they are. Turn a mod on in `lords2hd.ini`, one line each, and
restart the game:

```ini
[Mods]
; a folder in mods\ = 1 (on) or 0 (off); a mod higher in the list wins a file over the ones below it
BetterText=1
RedShields=1
```

A folder that isn't in the list stays off. **F10, System, Mods** lists the mods that are on, and
`lords2hd.log` lists each mod's files and every file the game reads from one.

**Making one:** copy the game file you want to change into the mod's folder and change the copy.

- **Text:** `L2.eng` (the game's words), `BATTLES.ENG` and the `TROOPS*.ENG` lists of skirmish armies.
  `L2.eng` has an index of where each line starts: change a line to one of the same length, or rebuild
  the index. The game has room for 120,000 bytes of `L2.eng`, 7,999 of `BATTLES.ENG` and 23,007 of each
  `TROOPS` list; a longer file is cut there.
- **Pictures:** the `.pl8` files (the screens, the map, the units, the faces) and the `.256` palettes, in
  the game's own format. A mod's picture replaces the HD art made from the original one, so the mod's
  own shows: unless the mod also brings its HD version, with the art pack's name, in its own
  `lords2hd\` folder (`mods\RedShields\lords2hd\sprites\misc_bat.bin`).
- **Sounds and videos:** `.wav` files (and their restored versions in the mod's `lords2hd\sound\`) and
  `.smk` videos.
- **Maps and battlefields:** the files the game reads them from (`L2_maps.dat`, `mapNN.pl8`, the
  battlefield pictures).
- **New campaign maps:** `.l2map` files from the community map editor (L2EditII), anywhere in a mod
  (`mods\MapPack\maps\austria.l2map`). They take the game's 16 empty map slots in the order of their
  names, after YinYang in the new game's map list, with their own names and county names. No game file
  changes. Seventeen or more: the rest are left out, and the log says so. They take the place of a map
  pack already installed in those slots while the mod is on. A save remembers the slot, not the map:
  adding a map whose name sorts before another's moves that one, so keep the set the same while a
  campaign on one of them goes on.
- **HD art only:** a mod may hold nothing but a `lords2hd\` folder with art the art pack has (the
  names are the game file's without its extension: `lords2hd\screens\title.bin` for `Title.pl8`,
  `lords2hd\sprites\misc_bat.bin` for `Misc_bat.pl8`).
- A `mod.ini` gives the name the panel shows (`[Mod]` `Name=Better text`); a `readme` file is the
  mod's own. Neither is read as a game file.

Never read from a mod: saves (`.sav`, `.svb`, `.sg2`), `castles.dat` (it goes into every save),
`score.dat`, `lords2.inf`, the ini files and the programs. The hi-fi music (`lords2hd\music\`) isn't
read from mods yet.

**Multiplayer:** every player needs the same mods, see [Multiplayer](#multiplayer).

## Install

Download `Lords2-HD-1.10.0-setup.exe` from the [releases page](https://github.com/skaldic/lords2-hd/releases)
and run it with the game closed. It finds the GOG or Steam game by itself (or asks for the folder
holding `Lords2.exe`), adds the patch, and leaves the game's own files alone. Uninstall it from
Windows' Apps list. Windows may warn that the publisher is unknown: the installer is not code-signed.

The patch is a `ddraw.dll` the game loads by itself, the multiplayer layer `dplayx.dll`, an ini with
the settings, and `lords2hd.pak`, one file with the HD art, the restored voices and the videos. If
the game folder already holds a `ddraw.dll` or `dplayx.dll` from another wrapper or multiplayer fix,
these replace them.

**Updating:** run the installer over the old version. Coming from 1.4.0 or older, your settings go
back to the 1.5.0 defaults once (widescreen, the battle fixes and the sharper videos on); the old
ones are kept as `lords2hd-before-1.5.0.ini` beside it. Later updates keep your settings.
From 1.8.0 on, a new version also adds its new settings to your `lords2hd.ini` the first time the game
starts, and changes nothing else in it. `lords2hd.log` lists what it added. For the defaults again,
delete `lords2hd.ini` with the game closed; the game writes a new one at the next start.

Rather unzip by hand? `Lords2-HD-1.10.0.zip` holds the same files: unzip it into the game's folder,
replacing the old files. Up to 1.7.0 the zip has a `lords2hd.ini` too, which replaces your settings:
leave that file out to keep them. From 1.8.0 on, the zip has none, so unzipping keeps your settings.

## Fixes for common Windows 10/11 problems

The original game asks Windows for a 640x480 screen with 256 colours, which Windows 8 and newer only
emulate. That is behind most reports of a black screen and a return to the desktop, or of black-and-white,
grey, purple or rainbow colours. The patch never asks for that mode: it keeps the game's palette itself
and draws in full colour at your desktop's resolution. With it installed:

- **No more black screen at launch or wrong colours.** Tested on Windows 11. The old workarounds (closing
  Explorer, leaving the Screen Resolution window open, setting the desktop to 256 colours, older graphics
  drivers) aren't needed.
- **No need to turn on DirectPlay.** The game loads DirectPlay at every start, which is why Windows may
  ask to install it. The patch includes its own `dplayx.dll`, which the game loads from its folder instead.
- **Old compatibility settings:** these are harmless with the patch (tested): Windows 7 or 8 mode,
  Reduced colour mode (8-bit or 16-bit), Disable fullscreen optimisations, and high-DPI override set to
  "Application". Untick these:
  - **Override high DPI scaling: "System" or "System (Enhanced)".** Windows then draws the game at half
    your screen's resolution and stretches it, so it looks blurry.
  - **Run in 640x480 screen resolution.** The patch already fills your screen, so it isn't needed.
  - **Windows XP or 95 mode, Run as administrator:** these make Windows ask for administrator rights.
    For Steam's copy, which sets them itself, see Run as administrator under Settings.
- **Other display fixes:** remove DDrawCompat, dgVoodoo or cnc-ddraw's `ddraw.dll` (the installer
  replaces it), and turn off DxWnd for the game. The patch does their job.
- **The game still closes at once, or when a campaign starts:** players report that this happens when
  **Mandatory ASLR** ("Force randomization for images", off unless you or a security tool turned it on)
  is on for all programs, and that turning it off for `Lords2.exe` alone fixes it: Windows Security →
  App & browser control → Exploit protection settings → Program settings → add `Lords2.exe` → Force
  randomization for images → Override, Off. The game wasn't built to be moved in memory, and neither
  was the patch: when Windows moves it, the patch stays off and `lords2hd.log` says why.

If it still won't start, report it with `lords2hd.log` (see Bugs).

## Videos and music

- **Videos:** the disc-quality videos come with the patch (sharper and full-height; the GOG
  version's are interlaced), and play with upscaled frames drawn over them; the sound and timing
  are the game's own. `HDVideos=0` in the ini shows them at their original detail.
- **Music:** the composer, Keith Zizza, has published the original recordings of the soundtrack,
  far clearer than the game's 11 kHz tracks. They are his, so they are not in the download, but
  adding them takes a minute.

### Adding the hi-fi music

**With the MP3s** of the 2020 "Lords of the Realm II (Remastered)" release:

1. Get the MP3s of that release (the composer's own, for example from his Bandcamp or YouTube).
2. In the game's folder (the one holding `Lords2.exe`), open `lords2hd\music`. The installer makes
   it; otherwise create it.
3. Put the MP3s in, keeping their names (for example `07. Scroll 1 (1996, Remastered).mp3`).
4. Start the game. The patch converts them in the background, about a minute the first time,
   and cuts each one at the same points as
   [Lords2Resounded](https://github.com/gqzomer/Lords2Resounded) does, so the tracks loop seamlessly
   instead of fading out. From the next track on, the game plays them.

"Siege Pack Setup 2" is the game's third setup tune. The intro, credits, trailer and win tracks are
not used (the game plays those from its videos). To go back to the game's own music, delete the
files in `lords2hd\music`.

**With Lords2Resounded:** run [its tool](https://github.com/gqzomer/Lords2Resounded) on a copy of the
game's sound files; it fetches the composer's recordings and edits them for seamless loops. Copy the
music WAVs it makes (`Battle1.wav`, `Scroll3.wav`, ...) into `lords2hd\music`; the patch plays them
as they are.

## Settings

Press **F10** in the game: a scroll lists the settings on seven tabs, Display, Performance, Quality
of life, System, Experimental, Alerts and County map, on two lines (Tab switches them). **F9** opens the battle settings on a scroll of their own, with four
tabs, Battles, Battle screen, Movement and Castles; with the Modern battle controls on, a fifth, Controls,
lists their mouse buttons and keys on four pages (Previous and Next, the arrow keys or the mouse wheel
turn them). The line at the bottom of the F10 scroll opens it
too, and F10 goes back. Click a line (or use the arrow keys
and Enter) to change it, right-click to close. Most changes apply at once; those marked * (widescreen,
battle zoom-out, drawing on the graphics card or the processor, run as administrator) after a restart, and the battle fixes,
the battle controls, A* routes, group speed and the waits after chokes from the next battle. A switch
that was off when the game started says "(restart to apply)" when turned on. **Ctrl+F10** switches the FPS
counter: off, frames a second, or detailed timings.

The same can be reached with the mouse from the menu bar at the top of the county map and battles,
which reads File, Options, Help, **Mods**, **HD**: HD opens the scroll at Display, Performance,
Quality of life or System, or the battle settings at Battles, and
Mods (while Jen With a B's Mods is on) opens that panel at any of its groups. On the county map at 4:3
the rival lords' shields leave room for four titles only: there Help is named Mods and its list starts
with **Mod Menu**, as in Jen's Mod Manager, with the game's help below it.

| Tab | Setting | Choices | Default | In `lords2hd.ini` |
|---|---|---|---|---|
| Display | AI art: paintings | On, Off | On | `HDScreens` |
| Display | AI art: map, units | On, Off | On | `HDTiles` |
| Display | Sharp lettering | On, Off | On | `SharpText` |
| Display | Shore waves | On, Off | On | `ShoreWaves` |
| Display | Widescreen * | On, Off | On | `Wide` |
| Display | County map zoom-out | On, Off | On | `CountyZoom` |
| (ini only) | County map: a middle zoom level on the way out | 1, 0 | 1 | `CountyZoomMiddle` |
| (ini only) | New game: the Difficulty list says what each level changes | 1, 0 | 1 | `DifficultyHelp` |
| Display | Seasons: town, battles | On, Off (original) | On | `Seasons` |
| Display | Darker Town Center | On, Off | On | `DarkTownCenter` |
| Performance | Upscaling | AMD FSR 1 (sharpest), Catmull-Rom (sharp), Bilinear (soft) | AMD FSR 1 | `Upscale` |
| Performance | Drawing * | Graphics card, Processor | Graphics card | `Renderer` |
| Performance | Frame limit | 120 a second, Off (as the original) | 120 a second | `FrameLimit` |
| Performance | FPS counter | Off, Simple, Detailed | Off | `FpsCounter` |
| Quality of life | Tutorial scrolls | Off, Once, Every time | Once | `TutorialOnce` |
| Quality of life | WASD scrolling | On, Off | On | `WASD` |
| Quality of life | Arrow key scrolling | On, Off | On | `ArrowKeys` |
| Quality of life | , and . cycle | On, Off | On | `CycleKeys` |
| Quality of life | Army panel | On, Off | On | `ArmyPanel` |
| Quality of life | Fresh letters | On, Off | On | `Letters` |
| Quality of life | Lords2Resounded | On, Off | On | `Resounded` |
| Quality of life | Jen With a B's Mods | On (F11: its panel), Off | On | `JenMods` |
| System | Run as administrator * | On, Off | On | `RunAsAdmin` |
| System | Mods | Lists the mods that are on (see [Mods](#mods)) | None | its own section, [Mods] |
| Battles | Enemy tactics | Normal, Hard, Legendary | Normal | `BattleAI` |
| Battles | Enemy sieges need | 2x the garrison, 3x the garrison, Any army (original) | Any army (original) | `EnemySieges` |
| Battles | Improved pathfinding | On, Off | On | `JitterFix` |
| Battles | Group cohesion | On, Off | On | `GroupMoveFix` |
| Battles | Improved engagement | On, Off | On | `EngageFix` |
| Battles | Mop-Up fix | On, Off | On | `MopUpFix` |
| Battles | Battle zoom-out * | On, Off | On | `BattleZoom` |
| Battles | Wheel zoom | Up to 2x (normal size), Up to 4x, Off | Up to 2x | `WheelZoom` |
| Battle screen | Battle controls | Classic, Modern | Classic | `BattleControls` |
| Battle screen | Army bar | On, Off | On | `ArmyBar` |
| Battle screen | Strength gauge | On, Off | On | `StrengthGauge` |
| Battle screen | Battle report | On, Off | On | `BattleReport` |
| (ini only) | Result scroll stays after its video (seconds, a click closes it) | 0 (the game's own: it goes with the video) to 60 | 6 | `BattleResultHold` |
| Battle screen | Battle speed keys | On, Off | On | `BattleSpeedKeys` |
| (ini only) | Hold position: H holds the selected troops | 1, 0 | 1 | `HoldOrder` |
| Battle screen | Minimap outlines | On, Off | Off | `MinimapPop` |
| Battle screen | Soldiers in big battles | Original, More (a prototype: fewer men per soldier, next battle) | Original | `MoreFigures` |
| Movement | A* routes | On, Off | On | `PathAStar` |
| Movement | Group speed | On, Off | On | `GroupSpeed` |
| Movement | Group lanes | On, Off | On | `GroupLanes` |
| Movement | Waits after chokes | On, Off | On | `ChokeWait` |
| Movement | Catapult stop | On, Off | On | `CatapultStop` |
| Movement | Mop-Up archers | On, Off | Off | `MopUpArchers` |
| Castles | Garrison sizes | Original (150 to 600), Own sizes (the rows below; Jen's Army size wins) | Original | `OwnGarrisons` |
| Castles | Garrison of | Wooden palisade, Motte and bailey, Norman keep, Stone castle, Royal castle | Wooden palisade | (the castle the row below sets) |
| Castles | Its garrison | 100 to 2000 men (originals 150, 200, 200, 400, 600) | 150 | `<Castle>Garrison`; a change sets Own sizes |
| Game | Weather wrecks fields | On (original), Off | On | `FieldDestruction` |
| Game | Uncapped game speed | Off (original), On | Off | `UncappedSpeed` |
| Game | Black Death | On (original), Milder, Off | On | `BlackDeath` |
| Game | Population average | Original, 500, 1000, 1500, 2000, 2500, 3000, 4000, 5000 | Original | `PopulationTarget` |
| Economy | Field reclaim work | 200, 400, 800, 1600, 3200 | 800 | `ReclaimWork` |
| Economy | Reclaim work a season | 100, 200, 400, 800 | 200 | `ReclaimPerSeason` |
| Economy | Uncapped resources | Off (original: 999 a season), On (99,999,999) | Off | `UncappedResources` |
| Economy | Resource multiplier | 1x (original) to 10x | 1x | `ResourceMultiplier` |
| Buildings | Castle garrisons | Original (150 to 600), Army size (1500 each, or the Army size below) | Original | `GarrisonLimits` |
| Buildings | Inner castle door | 1000, 2500, then every 5000 up to 80000, 100000 | 5000 | `InnerDoor` |
| Buildings | Outer castle door | Every 5000 up to 80000, 100000 | 20000 | `OuterDoor` |
| Buildings | Wooden palisade | Original, River Island | Original | `PalisadeDesign` |
| Buildings | Motte and bailey | Original, Wooden Palace | Original | `MotteDesign` |
| Buildings | Norman keep | Original, Leeds Castle, Expanded Keep | Original | `KeepDesign` |
| Buildings | Stone castle | Original, Curtain Wall, The Ell, Portchester | Original | `StoneCastleDesign` |
| Buildings | Royal castle | Original, Chambers, Island Castle, Goodrich | Original | `RoyalCastleDesign` |
| Units | Pillaging | On (original), Off | On | `Pillaging` |
| Units | Army size | 500, 1000, 1500, 2000, 3000, 5000, 10000 | 1500 | `ArmySize` |
| Units | Scaled army icons | Off (original: 300 and 600), 1/5 and 2/5, 2/5 and 3/5, 3/5 and 4/5 of the army size | Off | `ScaledArmyIcons` |
| Unit stats | Stats of | Peasants, Archers, Swordsmen, Macemen, Pikemen, Crossbowmen, Knights | Archers | (the unit the rows below show) |
| Unit stats | Melee strength | half to three times the original (1 to 100) | Original | `<Unit>MeleeStrength` in `[Units]` |
| Unit stats | Ranged defence | half to three times the original (0 to 100) | Original | `<Unit>RangedDefence` in `[Units]` |
| Unit stats | Auto-calc strength | half to three times the original (0 to 100) | Original | `<Unit>AutoCalcStrength` in `[Units]` |
| Unit stats | Ranged strength | half to three times the original (0 to 1000) | Original | `<Unit>RangedStrength` in `[Units]` |
| Unit stats | Attack range | half to three times the original (0 to 50 cells) | Original | `<Unit>AttackRange` in `[Units]` |
| Unit stats | Attack speed | 25, 50, 100 (the time between shots) | Original | `<Unit>AttackSpeed` in `[Units]` |
| Unit costs | Costs of | Peasants, Archers, Swordsmen, Macemen, Pikemen, Crossbowmen, Knights | Archers | (the unit the rows below show) |
| Unit costs | Wood cost | half to three times the original (0 to 10000) | Original | `<Unit>WoodCost` in `[Units]` |
| Unit costs | Iron cost | half to three times the original (0 to 10000) | Original | `<Unit>IronCost` in `[Units]` |
| Unit costs | Sell price | half to three times the original (1 to 10000) | Original | `<Unit>SellPrice` in `[Units]` |
| Unit costs | Buy price | Original (sell price + the merchant's share), or a price (never below the sell price) | Original | `<Unit>BuyPrice` in `[Units]` |
| Fixes | Food ration fix | On, Off | On | `RationFix` |
| Fixes | Multiplayer messages | On, Off | On | `MpMessageFix` |
| Experimental | 2.5D battlefield | Off, On | Off | `Battle25D` in `[Experimental]` |
| Experimental | High ground | Off, On | Off | `Battle25DHighGround` in `[Experimental]` |
| Experimental | County looks | Off, Light, Medium | Off | `CountyLooks` in `[Experimental]` |
| Experimental | Quicksave keys | Off, On (F6 save, F7 load) | Off | `QuickSaveKeys` |
| Experimental | Save before battles | Off, On (battle) | Off | `BattleSave` |
| Alerts | Go there on letters | On (G), Off | Off | `AlertGoTo` |
| Alerts | Message history | On (H), Off | Off | `AlertHistory` |
| Alerts | Enemy army warning | On, Off | Off | `AlertEnemy` |
| Alerts | Food warning | On (1 season left), Off | Off | `AlertFood` |
| Alerts | Invasion tip fix | On, Off | Off | `InvasionTipFix` |
| Alerts | Auto-pause on alerts | On (single player), Off | Off | `AlertPause` |
| County map | Overlay | Off, Happiness, Food, People, Garrison | Off | `CountyOverlay` |
| County map | Info on hover | Off, On | Off | `CountyHover` |
| County map | Ledger and keys | Off, On (L: the ledger, O: the overlay) | Off | `CountyLedger` |

The Experimental tab holds work in progress; the battle ones work from the next battle, in field battles only (sieges later). The 2.5D
battlefield reads the hills and valleys from the map, for High ground; the battlefield itself looks as usual (the sunlight and
shadows of 1.9.0 and 1.10.0 are out); it needs Battle zoom-out. High ground (single player): arrows and bolts shot up at higher ground do less
damage, and on Legendary shots down do more; Legendary's computer also holds hills, its archers on top. County looks
(the county map, at once; Light or Medium): your ruined counties look it, with burnt scars on open land, scorched and
neglected fields, the whole county darker and greyer; struggling ones have dusty, weedy fields, and happy ones richer
crops. Any county another lord's army stands in (yours included, in someone else's county) is darker still. One of your
counties both pillaged and with its happiness under 25 burns: up to six of its burnt fields (three on Light; on Medium
a scar too), small fires that catch, burn a while and die down somewhere else on the charred ground. Towns don't burn,
and there is no smoke.
Only your own counties' happiness counts, so nothing hidden shows. Drawing only; the ground and colour need the AI map
art, and the zoomed-out county map shows none of it; it needs the widescreen map (`Wide=1`).

**Saves** (F10, Experimental tab; single player, both off by default). **Quicksave keys**: on the county map in your turn, F6 saves
the game and F7 pressed twice (within 3 seconds) loads that save (the game's own F6 and F7 work only in its
debug mode). **Save before battles**: a save as each campaign battle starts; load it to fight that battle again
from its start. Both are the game's own saves, files `_QUICK.sav` and `_BATTLE.sav` (its Load list shows them as
`quick` and `battle`), so they load without the patch too; the save box can't make a name with `_`, so they
never overwrite a save of yours. The game itself already
keeps a save of each of the last three seasons: `LASTTURN` (this season), `OLD_TURN` and `SAFETURN`.

The **Alerts** tab (all off by default) helps with the county map's letters. Go there on letters puts "Go there (G)"
on a letter that names a county (an unhappy county, a revolt, a siege, an invasion...): click it or press G and the
map moves to that county and selects it. Message history keeps this game's last 12 letters and warnings: H opens
them on a scroll (newest first), a click on a red line goes to its county, H, Esc or a click outside closes it. Enemy army
warning shows a banner when another lord's army comes next to one of your counties, only where the map
already shows it (fog of war counts; allies are left out). Food warning shows a banner after the season's report
when a county's grain or cattle will last one season or less at what it eats now (the harvest is not counted). G
goes to a banner's county. Invasion tip fix keeps the "Invasions:" tip for the next time when the game could not
show it (open-lords2's B101), and a tip the game could not show is no longer marked as seen. Auto-pause on alerts
(single player only) holds the game while an important letter or a banner is on screen. The alerts work in
multiplayer too, each player's own; nothing is saved with the game.

The **County map** tab shows your own counties' figures on the county map, at its normal size and zoomed out
(all off by default). **Overlay** tints each of your counties by its happiness (the game's own bands: under 25
its people start towards a revolt), food (the seasons its grain lasts at the current ration, or "herd only"
when its people eat no grain), people or garrison, with a legend at the map's top left. **Info on hover**: pointing
at one of your counties shows its people, happiness, grain, herd, fields and garrison. **Ledger and keys**: L
opens a scroll listing your counties with the same figures and totals; a click on a column's head sorts by it, a click
on a county centres the map there (as , and . do); L, Esc or a right-click on it closes it. O cycles the overlay.
Only your own counties are shown, as the game's side panel shows people and happiness only for them, so the views
reveal nothing in multiplayer games and send nothing.

**Run as administrator** (System, on by default). Steam's copy of the game asks Windows to run it as
administrator, which can be insecure, especially in multiplayer games. Turned off, Steam's copy restarts as
your own account before any of its code runs; Steam's overlay and play time keep working, and you might
still be prompted by UAC. It applies from the next start. To restart, the game takes RUNASADMIN and
WINXPSP3 out of Windows' compatibility settings for Lords2.exe (on a standard account where an administrator's
password was typed, the player's own settings too); Steam writes them again at each launch, so
nothing is left to undo when you turn it back on or uninstall. If the restart fails, they are put back and
the game runs as administrator, as without the patch (`lords2hd.log` says why). It also runs as administrator
when your account can't write to the game's folder (a Steam library in Program Files, say): restarted, the
game's saves and settings would end up in Windows' VirtualStore folder, where the game doesn't look when it runs as
administrator; F10 then shows Off as "Off (can't apply here)" and says why. Other copies, GOG's or any outside a
Steam library, are never restarted: running them as administrator stays your choice.

The four battle fixes stay off in multiplayer. The campaign fixes (the food ration fix, the wheat fix, the
castle cap fix, the siege garrison fix and the load fix) run in a multiplayer game when the host has them on and every
player has the same version of the patch; the host's settings decide, and a joiner's don't count. If any
player has another version, the original game or another multiplayer DLL, everyone plays the original rules.
`HostOffersFixes=0` in the host's `lords2hd.ini` plays the original rules in its games. It replaces 1.6.0's
`MultiplayerFixes`, which is ignored now (an update keeps the old line in your `lords2hd.ini`; it does nothing).
So one game can play the fixes and the next the original rules, with the same versions: that is the host's choice
(each player's `lords2hd-mp` folder notes it in `session.txt`), not a desync. Once the game starts, no one can join.

The Game, Economy, Buildings, Units, Unit stats, Unit costs and Fixes tabs are on a panel of their own, Jen With a B's Mods, grouped
as on Jen's Mod Menu: F11 or the Mods title opens it while Quality of life → Jen With a B's Mods is On (or
click the line under that tab's rows); F10 goes back to the HD settings. Pointing at a line shows what it
does below the list, and Reset all to default puts every line back as the patch ships it.
It holds the fixes and mods from Jen With a B's Lords II Mod Manager, rewritten for this patch with
Jen's consent; with the switch Off the game is as without them. Its switches work at once. Weather
wrecks fields: droughts and storms destroy fields. Pillaging: armies in an enemy county destroy its
fields; Off also stops computer lords raising the people of a threatened county that has no castle,
as in Jen's. The castle doors take that many blows before they give way in a siege. A destroyed
field needs the reclaim work in all, and a season puts at most the second number into it. Castle
garrisons: every castle holds as many men as an army may; computer lords still plan their garrisons
by the original sizes. The mods (all but the Fixes tab) work in single player games only: in a
multiplayer game everyone plays the original rules. In `lords2hd.ini` the door and reclaim numbers can be anything
from 1 to 100000 (doors) or 10000 (reclaim).

Uncapped game speed lets the game speed go past 10 (set back to 10 when turned off); every speed past 10 is the same, as fast as the PC runs the game. The Black Death can be milder
(Jen's 50% Reduced: about half as deadly) or off (it spares every county; the event still comes up). Population
average steers each county's births towards that population in the long run, by Jen's formula. Uncapped resources
lifts the cap of 999 on a season's wood, iron and stone, and the resource multiplier multiplies them (not the
blacksmith's weapons); choosing 2x or more in the panel turns Uncapped resources on (in the ini, set both). Army size is the most men in an army; castle
garrisons set to Army size follow it, and Scaled army icons moves the two- and three-man army icons to 1/5 and
2/5, 2/5 and 3/5, or 3/5 and 4/5 of it. Unit stats and Unit costs change one unit at a time: pick it on the first row, then click a
stat to step through half to three times its original value (attack speed: 2x or 4x faster or slower; peasants
have no ranged stats or price). The sell price applies at once in the game being played; a buy price replaces
the merchant's sell price plus share for you and the computer lords, and is never below the sell price (so
buying and selling back can't make crowns). Each unit's values are kept in `[Units]`
in `lords2hd.ini` (a missing key is the original), where any value in the range is allowed.

The five castle kinds on the Buildings tab (Jen's Castle Design): a siege on each kind of castle can be fought on one of the game's own
skirmish castles instead of its usual map, from the next siege. Each kind offers the ones Jen picked as
fitting it; only the map changes, the castle's garrison and doors stay its kind's. The maps come from the
game's STNFIEL2.PL8 (it is off if the file is missing). Single player campaign games only, like the
other mods.

![The Performance tab and the FPS counter](https://github.com/skaldic/lords2-hd/releases/latest/download/performance.jpg)

With Battle zoom-out on, `Seasons` (Display, Seasons: town, battles) also makes the battlefields and their minimap
follow the season, from the next battle, where `lords2hd\sprites` or `lords2hd.pak` has seasonal tiles for them.
`SoftShadows=1` (off by default, only in `lords2hd.ini`, after a restart), also with Battle zoom-out on, makes troops'
shadows darken the ground, tinted for the season, instead of being black.

In the Town Center, the peasants stay in front of its animations (the iron mine, the woodcutters, the quarry, the
smithy). The original game redraws each animation as a solid rectangle and so cut off the head, sack or feet of a
peasant standing in one, such as the mine's carriers. `TownPeasantsOnTop=0` (only in `lords2hd.ini`) shows the
original look.

Everything is saved in `lords2hd.ini` next to the exe; [hd/INSTALL.txt](hd/INSTALL.txt) lists all
its keys and is also the readme that comes with the patch.

## Requirements

- The GOG or Steam version of Lords of the Realm II (they share the same game files)
- Windows, a screen of 720p (1280x720) or larger, and about 2 GB of disk space
- For drawing on the graphics card: Direct3D 11 (feature level 11.0) graphics from any maker, such as
  NVIDIA GeForce GTX 400 or newer, AMD Radeon HD 5000 or newer, or Intel HD Graphics 4000 or newer.
  AMD FSR 1 is not limited to AMD cards. On older graphics (Intel HD 2000/3000, for example) the patch
  draws on the processor by itself, and FSR still works there, on the processor

## About the art

The HD art is the game's own art enlarged with an AI upscaler (Real-ESRGAN). The videos' frames are
upscaled the same way, blended half and half with the original frame and gently de-dithered, keeping
the original's colours.

The new left and right parts of the widened paintings:
- **Built from the painting's own pixels (new in 1.5.0):** the castle builder's sides are laid with
  bricks cut from its own wall; the armoury's side passages are traced through a model of the room
  and lit by its torch; the custom game, battle setup and results screens carry on their own stone and
  plaster; the greatest nobles' sky is made of its own clouds; the merchant's left side, with the cow
  and barrel, is drawn from the painting's own yard
- **Painted by an AI image model** (FLUX.1 Fill) from the game's own pictures: the remaining sides,
  such as the merchant's right side and the title screen
- The original 4:3 picture is unchanged in the middle

The seasonal Town Center (spring, summer, autumn and winter) and its new idle peasants are community
art by AllYourBases and CaptainRoberts (CaptainRoberts made the Town Center and the idle serfs): the
Town Center pictures were made with an AI image model, the idle serfs drawn by hand. Both were fitted to the game's pictures by the patch's tools; with the switch off the Town Center
is the upscaled original. The darker look (Darker Town Center) is the same art with its brightness and contrast
adjusted by `tools/town_dark.py`, after a darkened reference picture; nothing is repainted.

The seasonal battlefield tiles (spring, autumn and winter) are the patch's own: the game's upscaled tiles,
recoloured by `tools/season_battle.py` (no AI image model was used for that). Winter's patches of bare ground are put
together by the patch as it draws the battlefield.

The town screen has the original's grain put back over the upscaled picture. The voices are the
game's own recordings, restored with [Lords2Resounded](https://github.com/gqzomer/Lords2Resounded)
with its author's permission. See [NOTICE.md](NOTICE.md).

**Improve the paintings:** `tools/wide_art.ps1 -Export` turns every full-screen painting into PNGs
(widened, double size and the original) and `-Import` turns edited PNGs back into the patch's files.
Better versions are welcome on the Discord.

## Thanks

- **[Lords2Resounded](https://github.com/gqzomer/Lords2Resounded)** by gqzomer: the restored dialogue
  and unit voices were made with its pipeline (LavaSR and DPDFNet), used with its author's
  permission, and its hand-picked loop points make the hi-fi music loop seamlessly. Go give it a star.
- **Wolfe** and **Socius**, for the LotR2 Fix multiplayer layer included as `dplayx.dll` (built from
  `multiplayer/`, see its `CREDITS.md`); Wolfe also for the ideas behind the battle wheel zoom and the
  county map zoom-out (his ZoomUI).
- **Jen With a B** (jenwithab), for the fixes and mods of the Lords II Mod Manager behind Jen With a B's Mods,
  brought in with Jen's consent.
- **brettins** and the [open-lords2](https://github.com/brettins/open-lords2) project, for finding the
  battle route search's bug behind `PathCountersFix`.
- **AllYourBases** and **CaptainRoberts**, for the seasonal Town Center art; CaptainRoberts also for
  the new idle serfs.
- **ldnunes**, for the fix to the game's own Full screen option.
- The Discord community, for the bug reports and ideas behind this release (the minimap outlines
  among them).
- The member of the GOG community who shared the disc-quality videos in the SMK_HIGH thread.
- Keith Zizza, for publishing the original recordings of his soundtrack.
- AMD, for FidelityFX Super Resolution 1 (MIT license, see [NOTICE.md](NOTICE.md)).

## Building it yourself

The repository holds only original code: nothing extracted from the game is in it. The scripts in
`tools/` rebuild the art from your own copy of the game.

- `hd/build.ps1 -Install` builds `ddraw.dll` (32-bit, llvm-mingw) and copies it to the game folder
- `tools/build_screens.ps1`, `build_tiles.ps1`, `build_sprites.ps1`, `build_battle_ground.ps1`,
  `likeness.ps1` and `build_rooms.ps1` make the art in `<game>\lords2hd`; `tools/build_videos.py`
  makes the videos' upscaled frames in `lords2hd\videohd`
- `tools/expand_sides.ps1` and `expand_all.ps1` paint the sides of the widened screens;
  `tools/wide_art.ps1` exports and imports them as PNGs
- `tools/make_pak.ps1` packs the art, voices, videos and video frames into `lords2hd.pak`;
  `tools/make_release.ps1 -Version x.y.z` makes the installer (Inno Setup 6, `tools/lords2hd.iss`)
  and the zip, with `dplayx.dll` built from `multiplayer/` (`multiplayer/dplayx/build.ps1`)
- The scripts find the game folder (the one with `Lords2.exe`) from `-Game`, the `L2HD_GAME`
  environment variable, a `.game-folder` file in the repository's root holding its path, or the
  folder the repository sits in (`tools/game_folder.ps1`)
- External tools (llvm-mingw, Real-ESRGAN, stable-diffusion.cpp and its models) are found through
  the `L2HD_TOOLS` environment variable, or `tools\external`
- `NOTES.md` holds the reverse-engineering notes

Testing uses a hidden, muted mode (`[Debug] Remote=1` in the ini) driven by `hd/bgdrive.ps1`, so
it never takes the mouse or the speakers. `[Debug] BattleLog=1` writes every battle's moves to
`lords2hd-battle.txt`, and `BattleSeed=1` makes battles repeat exactly, for comparing changes.

## Bugs

Report bugs in an issue or on the [community Discord](https://discord.gg/uBzaMGjUR). For a multiplayer
problem, every player sends their `lords2hd-mp` folder of that game (see Multiplayer). After a crash,
keep `lords2hd.log` from the game's folder straight away: it is rewritten at each start. Say which
monitor you use and whether another `ddraw.dll` wrapper or an overlay is running.

## License

Code and tools: [PolyForm Noncommercial 1.0.0](LICENSE.md). The art is not covered by it; see
[NOTICE.md](NOTICE.md). This project is not affiliated with or endorsed by the owners of the game.
