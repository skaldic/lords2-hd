# Lords of the Realm II HD: version history

What each version added, newest first. The [README](README.md) describes the patch as it is now;
every release, with its installer and notes, is on the [releases page](https://github.com/skaldic/lords2-hd/releases).

## New in 1.10.7

- **Painted screens on 16:10 monitors** (2560x1600, 1920x1200) are one whole picture again. The merchant, the main menu, the armoury and
  the others broke near the left and right (the merchant's cow and jug were cut), and on the greatest nobles screen the text lay over the
  row of buttons. Now only the outer edges are left off. 16:9 screens had a much smaller step in the same places, gone too.
- **Custom maps in multiplayer** are compared by what is in them, not by what the file is called. A map saved by one player as
  `Alaska.l2map` and by another as `Alaska (1).l2map` counted as different mods, so it left the map list for everybody. When mods
  really differ, the lobby now says so: the host's box reads "other mods" instead of "original".

## New in 1.10.6

- **Unit cards in battles** (on by default; F9 → Battle screen → Army bar: Text or Off): each of your units, siege engines too, has a card at the
  bottom of the battlefield: its soldier, its number, its men and a health bar. The number, in Roman numerals, is the 1-9 key
  that selects it. Click selects, Shift or Ctrl + click adds, a double-click moves the view there.
- **Four orders above the cards** for the selected units: Hold, Mop up (only those units), line or column, and
  Split: units you made one by selecting them together become separate again, and a single unit splits into two halves.
- **New castle films:** the five short films that play when you start building a castle are painted anew, at four times the detail
  and 30 pictures a second instead of 12. The game's own sound and length stay. The castle builder's window opens on each film's first
  picture. They are H.264 films, played by Windows' own decoder; where that is missing, a smaller version plays at the old rate.
- **An army standing where a castle was begun can be clicked again.** The click went to the castle and switched its building on or
  off (a fault of the original game). Part of `MarchFix`; it only selects, so in multiplayer it is each player's own.

## New in 1.10.5

- **New paintings** (F10 → Display → Painted screens: Late 2026 (new), the default, or Original look): the main menu, the merchant,
  the armoury, the castle builder with its pictures and plans, the greatest nobles, the custom game, skirmish and score screens.
  They were painted with an AI image model from the game's own scenes. The original merchant is cleaned up too: its broken pot is whole.
- **Long lists scroll faster:** the mouse wheel and Page Up / Page Down move the new game's map list, the save and load lists and
  the skirmish armies. In multiplayer only the host moves the map list, as before.

- **Smarter lords** (F9 → County map, on by default; Off is the original; single player): computer lords weigh the defenders before they attack, gather
  armies that are too weak alone (also with **Enemy sieges need**, and now from all their neighbouring counties), call up fewer unarmed peasants, guard their borders and march to a besieged castle of theirs.
  Alliances no longer break by themselves, your own with a computer lord too, and the others do turn on a lord who holds much of the map.
  It changes how campaigns you already play go on from here: an army that has waited to gather attacks at worse and worse odds, after six
  turns with as little as 60% of the defenders' strength; your castle is besieged by an army with twice its garrison's men (or as many as
  **Enemy sieges need** asks for; near the army limit fewer do) that is a fifth stronger than its defenders, without counting its walls;
  and roaming armies no longer chase a stronger one.
- **Enemy tactics on Hard and Legendary:** soldiers under fire react, and a group stuck behind rocks or water no longer keeps the whole
  army waiting. In sieges the attackers set to work when they are shot at, and a strong garrison comes out sooner.
- **Neutral spearmen are a militia now** (F11 → Units → Neutral defenders): they fought as full pikemen, which made neutral counties
  too hard to take. They now fight between peasants and pikemen. Only with this setting on Spearmen; on Peasants everything is as in the original.
  The battle screens call them Spearmen, and yours Pikemen. Unit stats has a Spearmen entry, to make them stronger or weaker.
- **The red arrows by the county's name** no longer flicker on the zoomed-out map.
- **Smoother loading:** a saved game opens on the wide map at once, without a flash of the small 4:3 one.
- **Cleaner castle clips:** the short films after you choose a castle, without the speckle.
- **Fields at the county borders** have their furrows and grass back, in every season; they looked washed out.

## New in 1.10.4

- **One settings window:** F10, F9 and F11 open the same window, with its sections on the left, in place of three panels. Values
  step both ways, numbers can be typed, and every line says what it does, when it counts and whether the host decides it.
- **Profiles** (F10 → Profiles): the game rules, unit stats, castles and battle settings under a name, each a small file in the
  `profiles` folder to share. Original game and Recommended are always there. Display, sound and keys are in no profile.
- **Maps from a link:** a link such as `lords2hd://map/four-tress-06ea0d` starts the game, which asks first, then downloads that
  map from Korvus's community maps, checks it and adds it to the map list. In multiplayer, every player opens the same link before
  the game. The installer registers these links; the zip doesn't.
- **Town Center art** (F10 → Display): Sharper (new) or Softer (1.9.0), for the town, its peasants and its workers in every season.
- **Enemy castle upgrades** (F9 → Castles, off by default; single player): computer lords rebuild a castle as a better one
  once they have the crowns for it. In the original they never improve a castle they have.
- **Mercenary fix is now a choice** (F10 → General), off by default. 1.10.3 had it on for everyone; turn it on again if you
  liked it. In `lords2hd.ini` it is `MercenariesHiredOnce`; the old `MercenaryFix` line does nothing.
- **Unit stats and costs** go up and down by 1 with the arrows, or take a typed number.
- County map zoom-out is on the County map page now.

## New in 1.10.3

- **Experimental: a tilted battlefield** (F10 → Experimental, off by default; turning it on needs a restart): with 2.5D battlefield
  and Tilted view on, field battles are seen from a camera tilted back over the field; sieges stay as they were. It needs drawing on
  the graphics card and Battle zoom-out. Work in progress. The sunlight and shadows the 2.5D battlefield had since 1.9.0 are out.
- **All of the F11 mods in multiplayer, the host decides:** game speed, population average, army size, army
  icons, castle doors, castle garrisons and castle designs now count for every player too, as do your own
  garrison sizes (F9 → Castles). They are fixed when the game starts. Every player needs 1.10.3; otherwise
  everyone plays the original rules.
- **Castle designs in multiplayer** also need every player to have the game's own `STNFIEL2.PL8`; if one
  doesn't, every castle keeps its usual map and the other mods still count.
- **No raiding parties** (F11 → Units → Pillaging): computer lords stop sending bands of 50 peasants to destroy
  your fields; armies passing through still trample them. Pillaging Off now stops the bands too.
- **Neutral defenders** (F11 → Units, off by default): the peasants who defend a neutral county can fight as
  spearmen instead, so it is harder to take. Computer lords' armies stay as they are.
- **Enemy catapults keep their distance** (Enemy tactics: Legendary; single player): they stop as soon as the wall is
  in range, 20 squares away, instead of walking up under your archers. They start shooting when they always did,
  and turn to the next wall right after one falls, without the original's pause.
- **Calmer soldiers among rocks** (single player): men held up behind each other no longer flash a walking pose, groups no
  longer stop to regroup at every gap between scattered rocks (bridges, gates and gaps in walls and woods still count), and
  a man standing at his place isn't pushed aside again and again.
- **Groups turn to a new order in good order** (Group lanes; single player): each man gets the place on his own side of the
  formation instead of crossing the others' ways, and joins his lane going forward. With quick orders one after another
  the men turn back about half as often.
- **Tilted battlefield:** ground lifted by a hill keeps the season's flowers and patches.
- **The bridge in field battles** is repainted: a clear shadow on the water instead of a black one with holes, evenly lit
  planks, and trodden earth as wide as the deck at both ends.
- **Mercenaries can't be hired twice** (`MercenaryFix`): a band whose army joins another stays hired; the original
  put it up for hire again with its men still in the army. Found by the open-lords2 project. Multiplayer: the host decides.
- **Flag ends the siege** (F9 → Castles; single player): turn it off and a siege goes on after an attacker reaches
  the castle's flag, until one side has no men left.

## New in 1.10.2

- **Your own coat of arms:** F10 → Coats of arms opens the new `crests` folder: put PNG pictures there (the ones
  Korvus's [coat of arms page](https://lord-editor.200.work/crest/) saves fit as they are) and choose one with
  a click. It shows on
  your lord's shields and on your banner among the greatest nobles, inside a rim of your lord's colour.
  Troops, flags and counties keep their colours.
- **Coats of arms in multiplayer:** the players see each other's. A player with an older version can still join: they see
  the game's own shields, and everyone plays the original rules, as with any mix of versions.
  Show coats of arms (`Crests`): On, Mine only, Off.
- **Army captains** (F10 → Experimental, off by default; single player campaigns): every lord's army has a
  named captain with a portrait, a background and a profile. Captains gain experience and levels from the
  battles they win, and earn traits you choose. Right-click an army to see its captain; both captains show
  before and after a battle. You choose who leads when armies join or split. Backgrounds, traits and
  ratings are titles only: battles and marching stay as they were. You can switch it in the middle of a
  campaign.
- **Multiplayer mods, the host decides:** the host's F11 settings for the Black Death, uncapped resources,
  resource multiplier, field reclaim, weather, pillaging, unit stats and unit costs now count for every
  player, and so does the mud in filled moats. They are fixed when the game starts. Every player needs
  1.10.2; otherwise everyone plays the original rules. Game speed, population average, army size and
  icons, and the Buildings tab stay single player only.
- **F11 in a multiplayer game** shows the host's values ("Host: 10x") or "Single player only", and a
  click there no longer changes a setting that does nothing.
- **Another Lords2.exe:** the lobby and a banner warn when a player's `Lords2.exe` is not the same file
  as the host's, which puts the game out of sync.
- **Town Center:** its art is repainted in finer detail for every season, peasants and
  workers included.
- **Maps from the map editor:** a long map name no longer runs over the map list's scroll bar.
- **County map:** no more black squares in the land outside the counties, at the left of the wide map.
- **Multiplayer logs:** the summary in the host's `session.txt` counts the sync checks again (it said 0
  when the host left first).

## New in 1.10.1

- **Battles:** one click ends the result scroll, and the battle report is written on the same, taller
  scroll. Filled moat squares turn to **mud** right up to the water, in every season, and soldiers take
  twice as long to cross them (single player; F9 → Movement, `MoatMud`). New mace icon and smoother
  digits on the battle cards; no more spring flowers on rocks; the wrong water tile where three arms of
  a moat meet is fixed.
- **Sieges:** the computer's siege towers and ram wait until the moat is filled wide enough, and its men
  fill along their way (single player, `EngineWait`, on by default).
- **Hold position** (H) holds through a fight: a held unit no longer runs off when its opponent falls.
- **Music:** each song starts from its beginning (sometimes it carried on from where the last one was).
- **County map:** the middle zoom is sharp; County looks' Light no longer colours the whole county, and a
  county looks ruined only when a third of its fields are wrecked. The number on a siege's tent shows
  in the wide map's left columns too.
- **Enemy army reports** (F10 → Alerts, off by default; single player): right-click another lord's army
  in one of your counties to see what your peasants counted, more the longer it stays.
- **Version:** the main menu and F10's title show the patch's version.
- **Multiplayer:** when the games go out of sync, the joining player's log lists the values that differed,
  so reports can say what drifted. 1.10.0 and 1.10.1 players can play together, with the original rules.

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
  patch. See [Mods](GUIDE.md#mods).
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
- **1.9.0 and 1.10.0 players can play together**, with the original rules; see [Multiplayer](GUIDE.md#multiplayer).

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
- **1.8.0 and 1.9.0 players can play together**; see [Multiplayer](GUIDE.md#multiplayer).

### Known issues in 1.9.0

- The battlefield judders a little while it scrolls, row by row. It's the game's own drawing; a new
  battlefield renderer planned for the next release replaces it.

## New in 1.8.0

[Watch 1.8.0's new features (77 s)](https://github.com/skaldic/lords2-hd/releases/download/v1.8.0/lords2hd-1.8.0.mp4)

- **Modern battle controls** (off by default: F9 → Battle screen → Battle controls → Modern): the left
  button selects whole groups and the right button orders them, with attack-move, stop, hold, hold
  fire, skirmish, waypoints, line-ups and control groups on Ctrl+1-9. Classic, the game's own controls,
  stays the default.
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
  [Multiplayer](GUIDE.md#multiplayer).

## New in 1.7.0

[Watch 1.7.0's new features (79 s)](https://github.com/skaldic/lords2-hd/releases/download/v1.7.0/lords2hd-1.7.0.mp4)

- **Jen With a B's Mods**: Jen With a B's Lords II Mod Manager, built into the patch with Jen's
  consent, so one `ddraw.dll` does it all. Open it with F11 or Mods on the menu bar. It has fixes (the
  food ration exploit, multiplayer messages that closed by themselves, Esc twice in 4:3) and mods for
  fields, pillaging, castle doors and garrisons, siege maps, game speed, the Black Death, population,
  resources, army size and each unit's stats and costs. Every mod starts at the original game's value;
  see [Settings](GUIDE.md#settings).
- **Internet games**: host or join a game listed on the mod's lobby server, with no address and no
  port forward. The host decides the campaign fixes; see [Multiplayer](GUIDE.md#multiplayer). 1.6.0 and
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
  default; see [Game fixes](GUIDE.md#game-fixes).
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
