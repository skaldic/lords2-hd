# MoreFigures prototype: results (29 November 2026)

Branch `feat/more-figures` (local, cut from `v1.8.0` at e94b3f5). `[Game] MoreFigures=0` is the default; single player only.
**Status: battles done, with U. N. Owen's sieges and the Royal Castle. Speed not run yet, attackers at its gates not tested.** Whether it ships is the user's decision.

## Recommendation for 1.8.0

**Leave MoreFigures out of 1.8.0, and keep the branch as a prototype.** It does what it was built for: 2,500 men become 80
figures instead of 40 or 48, and nobody is left out who wasn't before. In the field battles the winner changed about as often
as it did from tiny army changes. But it changes battles in ways players would notice:

1. **Castles change a lot.** On the palisade the defender held out 2.5 to 3.1 times longer, and lost about 2,100 to 2,400 men
   instead of 257. At Acre the castle fell sooner, in all three pairs. One cause is possible but not shown: blows on castle
   doors count per figure, whatever its men.
2. **Field battles are shorter:** 46 of 64 pairs, typically by about 28%. That is a balance change even where the winner stays
   the same.
3. **Three Bridges jams:** figures waiting go from 7% to 23%. The other three maps don't jam.
4. **Not tested:** speed, attackers at the Royal Castle's gates, saving and loading in a battle, campaigns, multiplayer, and play with a person giving orders.

If it is wanted later, the next steps are the speed test, saves, and a choice between field battles only and a fix for doors
and sieges. Each changes balance or needs its own tests, so each needs the user's OK. Nothing here is built.

## Figures and men

Men fielded are the same before and after in every size below, and none were left out. "Game" is the value without the switch.

| Men | Two types a side, in battle: figures off -> on (men per figure) | Seven types a side, in battle |
|---|---|---|
| 2400 | 76 -> 80 (32 -> 30) | 80 -> 80 (32, unchanged) |
| 2500 | 40 -> 80 (64 -> 32) | 48 -> 80 (64 -> 34) |
| 4800 | 76 -> 80 (64 -> 60) | 80 -> 80 (64, unchanged) |
| 5000 | 40 -> 80 (128 -> 64) | 48 -> 80 (128 -> 67) |

Sieges at 2500 and 5000: 54 figures (28 + 26, six of them engines) become 78, or 80 in the castle variants below. Two-type
armies of 2500 and 5000 get 5 groups a side instead of 3. The calculated limits (305, 609, 1217, 2433, 4865...) and the same
counts just below and above them are in the unit tests.

**Men left out by the original:** with 2,432 men and seven types a side, 86 figures are needed. On Three Bridges and
Squigglewood 43 + 37 were made, and the defender had 1,061 of 1,216 men: **155 were left out**. It is the same with the switch
on, which never goes above the game's value. At 2400 and 4800, armies split 85/15 with seven types would need 81 (calculated
only). In random made-up armies near the limits about 5.5% need more than 80 (no hired men). That is a sample, not real play.

## How the battles were run

- 260 hidden battles, each run on one of the four test copies, with the battle log on. All ended and no exception was logged. Same `fig.dll` (5D07260770B9B33E23D054A9556AF6E2)
  for off and on; plain v1.8.0 (`base.dll`) only for the switch-off check below.
- `BattleSeed=1` is one fixed seed, not a choice of seeds. To repeat each field setup, a few men were moved between types
  (set B: the same totals, and the same figure counts and values in both modes, checked in the logs). Sets A and B share the
  seed, maps and roles, so they are **not independent**. The p-values below treat the pairs as independent: rough guides only.
- Field: Three Bridges, Squigglewood, Two Lakes and Guerrilla War, each with the computer attacking and defending. Your army
  gets Mop-Up at step 1 and fights by itself. **No person gives orders**, so this is not how people play.
- Sieges: Palisade and Acre, the computer attacks and you stand still. One setup per castle and size, plus sets B and C at 5000.
- **Replaced runs:** 3 battles (5000, seven types, Squigglewood, you attack: off, on and raw) opened after 72-78 s instead of
  about 39 s, got no Mop-Up order and never got past step 0. They overlapped with setting up another game copy, which may or
  may not be the cause. They were thrown out and replayed. 5 others ran out of time and were replayed with more. All 260 were
  then checked: the slowest start was 44 s, and all 236 field battles had Mop-Up at step 1. The first results are kept locally
  (`tests/out/ai-first`, not committed).
- **The right map and role:** in all 260 logs each map name has its own map dump, different from every other name's. Acre has two,
  the same but for the cells marked for siege engines: two battles used the default army, without those engines. The side built
  first (the attacker) and the half of the map each army starts in match the role in the file name every time. That the names are
  the right ones was only seen in pictures for Three Bridges.
- **Three failed launches:** while recording the video, the game's window was gone right after launch three times in a row, with the
  switch on. The second and third were instant retries by the script, so they say nothing on their own. No exception, crash dump
  or Windows error report was found. The same setup then launched 6 times out of 6 (3 on, 3 off), and the recording worked once
  the script waited for the old game to close. The script starting the game too soon is the likely cause, but it is **not confirmed**.
- Near the end the test went from four game copies to two, between battles, for other sessions' timing runs. Nothing was interrupted.

**Switch off is v1.8.0:** the state checkpoints match plain v1.8.0 on Three Bridges (137), Squigglewood (144) and Acre (42), up to
the end of the shorter log of each. At 300 men, where nothing should change, on and off match at all 103 checkpoints. These are one run each.

## Field battles: does the winner change by more than chance?

No clear sign of it. Same army with the switch off and on, against almost the same army with the switch the same:

| Men, types a side | Winner changed, off -> on | Winner changed by a few men, switch off / on | Length on / off (median) | Change in losses with it on, yours / the enemy's (mean men) |
|---|---|---|---|---|
| 2500, seven | 4 of 16 | 1 of 8 / 1 of 8 | 0.67 (shorter in 14 of 16) | +105 / -42 |
| 2500, two | 0 of 16 | 0 of 8 / 0 of 8 | 0.89 (9 of 16) | +105 / +35 |
| 5000, seven | 4 of 16 | 2 of 8 / 2 of 8 | 0.72 (12 of 16) | -34 / +117 |
| 5000, two | 0 of 16 | 0 of 8 / 0 of 8 | 0.72 (11 of 16) | +106 / +74 |
| **All** | **8 of 64 (12%)** | **6 of 64 (9%)** | **0.72 (46 of 64)** | +4.9% / +1.8% of the army |

- **Winner:** 12% against 9%, Fisher exact p = 0.78. Of the 8 changes, 4 went to you and 4 to the computer. Every change was in
  battles with seven types a side. This doesn't show that there is no effect: a small one could be hidden in 64 pairs.
- **Length:** shorter in 46 of 64, sign test p = 0.001. This is the clearest field result.
- **Losses:** yours were higher in 23 pairs and lower in 14 (27 the same; p = 0.19), the enemy's in 19 and 16 (29 the same; p = 0.74). Not clear of chance.
- **2400 and 4800 (8 pairs each, no set B):** with seven types the value doesn't change, and the winners and
  losses are the same in all 16 pairs. Their lengths differ by up to 2 steps (the game's last step isn't exact between runs). With two types (76 -> 80 figures) the winner changed in 1 of 8
  at 2400 and 0 of 8 at 4800. Median length: 1.05 and 1.10.

**The parts of the switch (first set only, 8 pairs each):** "raw" leaves the damage tiers as the game has them. The winner then
changed in 4 of 8 (2500, seven types), 1 of 8 (2500, two), 2 of 8 (5000, seven) and 0 of 8 (5000, two). With the tiers scaled it
was 2, 0, 1 and 0. Scaling leans the right way, but this is too little to prove it. In sieges, "eng" leaves out the engine
correction. It did take effect: engines start with 38 or 75 men (their toughness) instead of 64 or 128, and the checkpoints
differ from the first one (step 82). The losses were still the same in all 4 battles and the length within 2 steps, so these 4 don't
show that the correction changes the result. Without it an engine is weaker than in the original, so it stays in.

## Three Bridges

From the first melee (4 or more figures in it), as the average per battle: the share of live figures waiting, and the number
in melee. All four setups, sets A and B, 16 pairs a map.

| Map | Waiting, off -> on | More waiting in | Figures in melee, off -> on |
|---|---|---|---|
| **Three Bridges** | **7% -> 23%** | 13 of 16 | 18.5 -> 20.6 |
| Two Lakes | 1% -> 3% | 14 of 16 | 21.0 -> 33.5 |
| Guerrilla War | 1% -> 1% | 13 of 16 | 21.5 -> 33.8 |
| Squigglewood | 1% -> 2% | 10 of 16 | 21.8 -> 35.2 |

On Three Bridges only some of the extra figures can reach the fight. In the two-type 2500 battle in the video (Three Bridges, the
computer attacks, set A), 40 to 50 figures are often waiting and 4 to 11 in melee for most of steps 5,000 to 12,000, and the battle
takes 37,727 steps instead of 23,656. By army: 2500 two types 1% -> 28%, 5000 seven types 1% -> 24%, 5000 two types 1% -> 22%, but
2500 seven types 26% -> 18%. So the original can jam there too, and it isn't always worse with the switch. On the other three maps
about 57 to 61% more figures are in melee.

## Castles

The computer took the castle in all 12 battles at 5000 men below (6 off, 6 on). The four at 2500 were lost too. What changes is when, and at what cost.
"Losses doubled" was the mean of the first two castles (768 -> 1,564), which went opposite ways:

| Castle, 5000 men | Ended at step, off -> on | You lost, off -> on | The enemy lost, off -> on |
|---|---|---|---|
| Palisade A | 6,289 -> 15,639 | 257 -> 2,131 | 224 -> 1,444 |
| Palisade B | 6,303 -> 19,381 | 258 -> 2,123 | 232 -> 1,537 |
| Palisade C | 6,289 -> 17,523 | 257 -> 2,440 | 225 -> 1,188 |
| Acre A | 19,687 -> 8,702 | 1,280 -> 996 | 615 -> 467 |
| Acre B | 12,893 -> 8,708 | 1,295 -> 976 | 255 -> 382 |
| Acre C | 14,822 -> 9,913 | 1,214 -> 1,120 | 292 -> 315 |

**Limits of B and C:** they were only checked for equal figure counts at 128 and 75 men per figure. With the switch on it chose 74
(B) and 73 (C) with 41 + 39 figures, not 75 and 40 + 38 as in A. They aren't exact repeats of A with the switch on. They also share
the seed, so three alike palisade results are not three independent ones. They do show that the early end with it off doesn't
depend on a few men.

**Palisade:** mostly, a much longer battle.
- **How it ends (read in the game's code, checked against the log):** in a siege the attacker wins as soon as one of its figures
  tries to enter the keep's gate, whatever the garrison still has. With the switch off, a peasant figure is next to the gate at
  step 6,288 and the battle ends at 6,289. That fits it entering, but the log doesn't show the step itself. With it on, figures
  head for the same place from about step 2,420, but the battle ends only at 15,639. More defending figures in the way (38
  instead of 26) is the likely reason. It is **not proven**.
- **Deadlier at the same step too:** at step 6,232 (A), you have lost 464 men with it on and 254 with it off, the enemy 300 and
  219, with 30 and 21 figures in melee. At 2500 men it is 391 and 231 for you. Most of the total difference still comes after the
  battle with it off has ended.

**Acre:** the castle falls sooner in all three pairs. Your losses are lower in all three; the enemy's are lower in A, higher in B and C. **A possible cause, not tested:** blows
on castle doors count per figure, not per man (the inner door gives way after 5,000, the outer after 20,000). More figures at a
door could break it sooner. No battle measured the doors, and the switch doesn't correct for this.

## Against 600 defenders (U. N. Owen's question)

You attack 600 defenders and Mop-Up plays your army. 16 sieges on the palisade and Acre, then the Royal Castle below. One run each
(apart from the two Royal Castle repeats), the same seed, and other games running on the PC: **no timings, and nothing here says who wins or how many are lost.**

**The engines count too (read in the code, the values in the exe's tables):** the game picks its men per figure from attackers +
defenders + K for each siege engine, on both sides and with the defenders' oil. K depends on the men; here it is 32. So against 600
the original goes from 32 to 64 at 1,833 attackers without engines, and 32 men sooner for each engine: 1,641 with 6, 1,449 with 12.

| Attackers | Engines, both sides | Castle | Off: men per figure (figures, engines included) | On |
|---|---|---|---|---|
| 1,832 | 0 | Palisade | 32 (60 + 20) | 32 (60 + 20) |
| 1,833 | 0 | Palisade | **64** (31 + 12) | **33** (58 + 21) |
| 1,640 | 6 | Palisade | 32 (58 + 22) | 32 (58 + 22) |
| 1,641 | 6 | Palisade | **64** (33 + 14) | **33** (55 + 23) |
| 1,500 | 6 | Palisade, Acre, Royal Castle | 32 (53 + 23) | 30 (55 + 23) |
| 2,000 | 6 | Palisade, Acre, Royal Castle | **64** (38 + 14) | **38** (60 + 19) |

- The value is the most men in one troop figure, from the game's own figure records at the start. Only the two switch points above were
  played (on the palisade); the other engine counts are calculated. Other troop mixes get other values with the switch on.
- **Past 2,000 attackers it can't stay at exactly 32:** 600 defenders need at least 19 figures, so at most 61 x 32 = 1,952
  attackers fit in 80 figures, fewer with engines and several troop types (calculated).
- **Men left out:** 22 defending pikemen at 1,832 and at 1,640, off and on alike (81 figures needed). None in the other sieges.
- The 8 sieges at the switch points only played the start, on purpose. Of the other 8, 5 finished. **The 3 that didn't, all at
  Acre, had stalled** when their 120 s ended: 1,500 off, 1,500 on and 2,000 on. No figure had been lost for
  about 89,000 to 126,000 steps, and no one-second log line after that shows melee. One has the switch off, so it isn't needed for
  a stall. The logs have many "no route to target" lines; whose they are, and whether they matter, wasn't looked into.
- The last 12 read every setting and the DLL's hash back before the start. The first 4 (1,640 and 1,641) set them without
  reading them back.

### Royal Castle

Four sieges (1,500 and 2,000 attackers, off and on, up to 300 s each), then the two off ones again for up to 170 s for matching
pictures. Values are in the table above; nobody was left out. **The garrison starts inside the walls. Whether attackers jam at the
gates is not known: no attacker crossed the moat. None of the 6 runs finished**, and they are counted apart from the sieges above.

- **Which castle:** the custom battle's Royal Castle, castle 6 (from 0) in `STNFIEL2.PL8`, highlighted in the list in a picture.
  1,531 cells of each battle's own saved map match castle 6's file; the next castle matches 111. The other 4,869 are 4,112 plain
  ground and 757 moat cells, which the game draws with varied tiles. It is **not an exact copy** of the campaign's original royal
  castle (kind 4 in `Stnfield.pl8`): the ground layer is the same, but 154 of 6,400 cells differ in the second layer (troops and
  gates), in the castle area. What they change wasn't looked into. The campaign's version and its other designs (Chambers, Island
  Castle, Goodrich) weren't played.
- **Garrison against the walls, all 33 groups in the four sieges:** every cell the attackers can walk to by the game's rules
  (`FUN_00490a44`) was marked, with the moat left and with it filled in. With it filled in they reach all 757 moat cells and all 444
  between moat and walls, but no wall, courtyard or keep cell, so the check can tell inside from outside. **None of the 79
  defending figures (oil included) is on a reached cell.** All are on wall, courtyard or keep cells, at most 4 cells from their
  group's place (castle file and `FUN_004816f9`), and can walk to it. No two figures share a cell, and no troops are on blocked or
  moat cells. This is the start only, for these four armies. It doesn't cover broken walls or doors, or siege towers.
- **The moat:** the log has a line for each step a figure takes, and each figure's lines join up with no gaps. **Every attacker
  step ends on the ground outside the moat**, in all 6 runs. The attackers' last step was at battle step 289,178 (1,500 off),
  229,538 (1,500 on), 32,290 (2,000 off) and 17,463 (2,000 on). No one-second log line shows melee. Mop-Up didn't get the army
  across; why wasn't looked into. A few attackers came near the gatehouse, still outside the moat.
- **Waiting:** there is a queue **at the moat, not at a gate**, on its west bank (x 8-11, y 43-51). At 1,500 nearly all the
  attackers' held and route-wait lines are there, off (6,543 of 6,663) and on (8,317 of 8,456), so the switch isn't needed for it.
  At 2,000 it is 18 of 75 off and 660 of 928 on. These are log lines, not times, so they don't say which is worse.
- **The keep's doorway** (by position and pictures, not confirmed in the code): only defenders crossed it (x 37-40, y 37): 14, 14, 5 and 8 figures (1,500 off and on, 2,000 off and
  on). At most 5 figures in a run logged route waits within 2 cells of it. Many defenders gather by the flag in the keep's corner.
  Nobody crossed the
  outer gate's cells (x 37-40, y 54, also by position and pictures), so this says nothing about attackers at either.
- **Losses:** at 1,500 no figure is lost after step 7,790 (off) and 17,876 (on), though figures can still lose men. At 2,000 some
  were still lost long after the attackers' last step: 3 defending figures with it off (steps 204,426 to 259,858), and attacking
  figures with it on (the last at 296,676). No melee is logged, and what killed them wasn't looked into.
- **Which build:** every run used the prototype's DLL on top of v1.8.0. The stand-off at the moat happens with the switch off
  too, so the switch isn't needed for it. Plain v1.8.0 and the original game weren't run, so **whose behaviour it is isn't known.**
- **Repeats:** the state checkpoints match the first runs all the way: 1,544 (to step 126,608) at 1,500 and 2,200 (to step 180,400)
  at 2,000. Moving the view for the pictures didn't change these battles. They are repeats, not independent results.
- **Not measured:** blows on the doors. Their counters are only in the game's memory, and Windows refused the helper script that
  would read them ("access denied", twice, before any game started; why is not known). It was dropped, not worked around. Nothing
  in these runs reads the game's memory.
- All 7 starts (one only for the list) read the settings and the DLL's hash back first.

### Above 2,000 attackers

Against 600 defenders, with the same troop mix. **Played: 3,000 only**, once, with the switch on and 6 engines, at the Royal Castle.
The rest is calculated, with the switch's own rule and the exe's tables. Those match all seven army setups played against 600.

| Attackers, 6 engines | Off: men per figure (calculated above 2,000) | On | Figures with it on |
|---|---|---|---|
| 2,500 (calculated) | 64 | 45 | 62 + 18 = 80 |
| **3,000 (played with it on)** | 64 | **50** | 64 + 14 = 78 |
| 3,500 (calculated) | 64 | 59 | 64 + 14 = 78 |

- **3,000, played:** all 3,000 and 600 men are there, nobody left out, 11 attacking groups. None of the 14 defending figures starts outside the
  walls. The run was short (to step 14,924) and recorded, so it wasn't finished. No attacker crossed the moat and no melee was
  logged, so it says nothing about gates, balance or speed. The log's "game 64" is the original's value.
- **64 a figure from (calculated):** 3,784 attackers with it on and 6 engines. From 1,641 (where it starts with it off) to
  there, everyone fits. Men are left out, off or on, at 3,844 to 3,880 and some larger sizes. Some sizes from 8,196 need 13 or 14
  attacking groups, and the game reads its 12 starting places without a check.
- **More engines (calculated, 2,000 attackers):** 34 men per figure with none, 38 with 6, 40 with 10 or 12, and 63 with 16 (12
  attacking, 4 oil), where the 12 groups limit it.
- **The army limit is separate:** the game checks for 1,500 men where armies join (0x4a97c1, 0x4aa1b2). `ArmySize` (since 1.7.0, single
  player) changes it. It wasn't tested with this switch. These sieges use `TestArmies` in custom battles.

## Other side effects, not corrected

- Melee hits are per figure. The damage tiers are scaled with the men per figure, but more figures still means more attacks.
- The rates that depend on the army-size step (burning and losses) and the cap on engine damage stay as they are.
- There can be more groups. Field armies stay within 12 starting places, but the game's list of numbered groups holds 10.
- A battle saved with the switch on and loaded with it off would use the game's own damage tiers.

## Speed

**Not run yet.** It waits for a time when no other game runs on the PC. The script is ready, checked for syntax only; its
measuring DLL isn't built. It will use the shipped settings with `Timing=0`, no battle log and counted new pictures, and alternate
off and on.

Not evidence either way: in the recorded 1x video runs, and in one queued battle at 3x (median 74 ms against 63 ms for 82 steps), the run
with it on was slower. The battle log was on, and it is about 17 times longer with it on in that battle. Other games were running.

## Raising the 80-figure limit a little

Not built, and read-only findings only. It **can't be raised in place, not even to 81**: slot 81 runs into other game data in use
(a sprite pointer among it) and the county map's table. Figures above 80 would mean moving the records. That touches 1,772
instructions, 61 compares that need checking one by one, the 80-bit (10-byte) selection masks and orders, the fixed save format,
multiplayer's copies, and many of the patch's own arrays. Battle balance, pathfinding and speed above 80 are unknown. Options:

1. **Keep 80** (suggested).
2. Keep 80, but use slightly more men per figure only in battles where men would be left out. It goes above the game's value and
   changes balance, so it needs the user's OK.
3. Move the records. Large and risky, and it would need a prototype of its own.

## Changes to shipped code (on the branch only)

- `hd/lords2hd.c` (+226 lines): the switch, and the `battle figures` log line. With the switch off and no `TestArmies`, none of
  its game hooks go in. `[Debug] TestArmies` (single-player custom battles) and `MoreFiguresParts` are for tests only.
- `hd/lords2hd.ini`: `MoreFigures=0` with a comment. No F10 row.
- Tests: `tests/t_morefigures.c` (15 tests), the include in `tests/tests.c`, and rows in `tests/README.md`. The full run with the game's exe: 359 tests, 3 failed. Those are the known failures
  `hooks_group_speed_and_choke_waits`, `controls_modern_hooks_go_in` and `hooks_battle_speed_keys_setting`.

## Not tested

- Speed (above), and anything above 80 figures.
- Multiplayer live: the unit tests check it is off there, but no session was played.
- Saving and loading during a battle.
- Campaign battles with the switch on, and whether men left out stay lost in a campaign.
- A person giving orders, and any other seed. Only one set at 2400, 4800 and in sieges at 2500.
- **The Royal Castle's gates under attack:** the army never crossed the moat. That needs a new test, with orders to fill it.
- The campaign's Royal Castle and its other designs, and the garrison's places with other armies.
- The switch points with engine counts other than 0 and 6, against other numbers of defenders, or on castles other than the palisade.
- Other maps and castles, and Hard and Legendary tactics (these battles used Normal).
- The strength bars by eye, and how the doors and the keep gate behave with more figures.
