# Notice

This is an unofficial fan patch, not affiliated with or endorsed by the owners of Lords of the
Realm II. All rights in the game stay with them.

The art in the release archive is derived from the game's own pictures. It is free, is meant only for
use with a copy of the game you own, and is not covered by the license in LICENSE.md. Nobody may sell
it. It will be taken down on request from the rights holders.

## How the art was made

- The double-detail pictures, ground, buildings and troops are the game's own art enlarged with
  Real-ESRGAN, an AI upscaler.
- The new left and right parts of the widened full-screen paintings: since 1.5.0, those of the castle
  builder, the armoury, the custom game, battle setup and results screens, the greatest nobles and the
  merchant's left side are built from the painting's own pixels (its bricks, stone, plaster, clouds and
  yard). The others were painted by an AI image model (FLUX.1 Fill [dev], used under its
  non-commercial license) from the game's own picture. The original 4:3 picture is unchanged in the
  middle.
- The town screen has the original's grain put back over the upscaled picture.
- The seasonal Town Center (`[Display] Seasons`: the `_spring`, `_summer`, `_autumn` and `_winter`
  sprite files) and the new idle peasants (`misc_cty_seasonal`) are community art by AllYourBases
  and CaptainRoberts (the Town Center and the idle serfs by CaptainRoberts), shared with the community
  for this patch. The seasonal Town Center pictures were made with an AI image model from the game's
  own Town Center; the idle serfs are drawn by hand. The patch's tools fitted the
  overlays to the base pictures. The `_dark` files (`[Display] DarkTownCenter`) are the same art with
  its brightness and contrast adjusted by `tools/town_dark.py`, after a darkened reference picture; nothing is
  repainted, and the art is still AllYourBases' and CaptainRoberts'. Like the rest of the art, it is meant only for use with a copy of
  the game you own.
- In 1.10.2 the Town Center pictures, its workers and the peasants (the seasonal ones and the ones without
  seasons) are repainted from that art and the game's own with an AI image model (Google's Nano Banana, on
  fal.ai) and fitted back onto it. The woodcutter stays CaptainRoberts' own drawing.
- The army captains' portraits and trait pictures (`sprites/captains.bin`, since 1.10.2) are new pictures made
  with the same AI image model, not the game's art.
- The late 2026 paintings (files ending in `_2026`, since 1.10.5: the main menu, merchant, armoury, castle builder,
  nobles, custom game, skirmish and score screens) are the game's own scenes painted anew with an AI image model
  (Google's Nano Banana, on fal.ai) and fitted back onto them; the original look stays a choice in the menu.
- The unit cards' portraits (`sprites/troopcards.bin`, since 1.10.6) are new pictures made with the same AI image model,
  in the manner of the game's own noble portraits.
- The five castle films (`videohd/castle1` to `castle5`, since 1.10.6) are the game's own films, painted anew picture by
  picture with an AI image model (Black Forest Labs' FLUX.2 [klein] 4B, run on the maker's own PC), then steadied and
  brought to 30 pictures a second with this project's own scripts. Their light and shadows follow the original films.
- The seasonal battlefield tiles (the `t32_` files ending in `_spring`, `_autumn` and `_winter`) are not
  community art: they are the game's own tiles, upscaled like the rest and recoloured by
  `tools/season_battle.py`. No AI image model was used for the recolouring.
- The videos' upscaled frames (`lords2hd.pak`, `videohd/`) are the game's own frames enlarged with
  Real-ESRGAN, blended half and half with the original frame and gently de-dithered (the castle films: see above).

## How the voices were made

The dialogue and the unit voices (716 of the game's sound files) are the game's own recordings
restored with [Lords2Resounded](https://github.com/gqzomer/Lords2Resounded), used with its author's
permission: the LavaSR AI model rebuilds the high frequencies the game's 11 kHz files lost, and the
DPDFNet model removes hiss from the dialogue. The sound effects and the music are the game's own.

## The multiplayer layer

`dplayx.dll` is built from the LotR2 Fix multiplayer source in `multiplayer/`, by members of the
Lords of the Realm II community: Wolfe (the replacement DirectPlay layer, the per-turn sync check and
repair, the host checks and the game's multiplayer desync fixes) and Socius (GameRanger support). It
is included with Wolfe's and Socius's permission; see `multiplayer/CREDITS.md`.

The wheel zoom in battles (`[Display] WheelZoom`) follows the wheel zoom of Wolfe's LotR2 Fix (a
notch zooms by a quarter, around the point under the cursor). It is written anew for this patch; none
of the LotR2 Fix's display code is included. The county map zoom-out (`[Display] CountyZoom`) takes
the idea of Wolfe's ZoomUI (the mouse wheel shows the county map at half size, twice as wide and
tall); it too is written anew, and draws the extra map without changing the game's state.

## Jen With a B's Lords II Mod Manager

Game fixes and mods from the In-Game Mod Manager (v1.4.1) by Jen With a B (jenwithab) are brought into this patch
with Jen's consent: the food ration fix (`[Game] RationFix`) and the multiplayer message fix
(`[Game] MpMessageFix`), and the Esc-twice "Exit the game?" fix now also works without widescreen;
and Jen's mods in the Jen With a B's Mods panel (F11): field destruction, pillaging, castle doors, field
reclaim, castle garrisons, castle designs, uncapped game speed, the Black Death, population average,
uncapped resources, the resource multiplier, army size, scaled army icons, and unit stats and costs.
They are written anew in `hd/lords2hd.c`, following the places in the game and the rules the Mod
Manager uses; none of its code is included.

## open-lords2

The bug fixed by `[Game] PathCountersFix` (the battle route search clears only part of its step counters)
was found by the [open-lords2](https://github.com/brettins/open-lords2) project by brettins. The fix is
written for this patch; none of that project's code is included.

## AMD FidelityFX Super Resolution 1

The FSR upscaling (`[Display] Upscale=fsr`) is a port of the two passes of AMD FidelityFX Super
Resolution 1.0 (`ffx_fsr1.h`), to C for the processor and to HLSL for the graphics card, under the
MIT license:

> Copyright (c) 2021 Advanced Micro Devices, Inc. All rights reserved.
>
> Permission is hereby granted, free of charge, to any person obtaining a copy of this software and
> associated documentation files (the "Software"), to deal in the Software without restriction,
> including without limitation the rights to use, copy, modify, merge, publish, distribute,
> sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is
> furnished to do so, subject to the following conditions:
>
> The above copyright notice and this permission notice shall be included in all copies or
> substantial portions of the Software.
>
> THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT
> NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
> NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES
> OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
> CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

## The videos

The disc-quality videos are the game's own, as on its original CD, unchanged: the GOG release has
smaller, interlaced copies. The patch draws upscaled frames over them (see above); the videos
themselves are not altered. They were made available by a member of the community in the SMK_HIGH
thread on the GOG forum. Like the art, they are meant only for use with a copy of the game you own
and will be taken down on request from the rights holders.
