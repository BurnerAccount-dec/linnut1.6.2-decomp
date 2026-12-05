# Angry Birds PC engine (unofficial, C++)

An unofficial, from-scratch reimplementation of the Angry Birds PC engine, rebuilt from Ghidra decompiles of the original executables. It is written in C++ (SDL2, OpenGL 1.x, Lua 5.1, Box2D 2.1 and 2.2) and does not re-implement the game logic: it runs the game's **original Lua scripts** and provides the native functions those scripts expect, so levels, menus, physics and scoring behave like the original game.

**Version 4.7.**  Changes are listed in [`CHANGELOG.md`](CHANGELOG.md) and the unfinished parts of every game in [`docs/STUBS.md`](docs/STUBS.md); 

**New in 4.7:** Angry Birds Seasons 6.6.2 reaches its menus and plays its levels (its towers stand, its pigs collide, its coin shop opens and leaving a level goes back to the menu), and Angry Birds 8.0.3's Mighty League levels load; 8.0.3 gains `setShaderToGameObject`, `setObjectAsGhostBlock`, `setObjectAsForceAdder`, `getHash`, `exportLuaTableAsJSON`, `loadTableFromFile`, `clearWorld` and the trail renderer's polygon and effect functions (see `docs/SCRIPTING.md`).

**New in 4.6:** Rio's marmosets for every game (`16_marmosets.lua`), Seasons 4.1.0's portal pictures for the Lua portals, `addOutline` draws outside the shape or behind it (a mode), Stella's slow motion always comes back to full speed, Dahlia kicks harder, Willow keeps her speed after a hit, 4.0.0's unused Facebook boomerang can be switched on (`14_facebook_boomerang.lua`), an optional fix keeps blocks from hanging asleep (`15_keep_blocks_awake.lua`, off by default as the retail bug is kept), the joint window opens in every game whose level code makes the 1.6.0 joints, the editor changes the draw order, size and collision of the selected objects (8 / 7, 0 / 9, Shift + 0), `config.lua` can load your own scripts at every start (`loadScripts`) and swap any file the exe reads (`replaceFiles`), `engine.on("readFile")` sees every read, a `mods` folder beside `data` replaces any script or level, `res.setClipRect` gains tweens, fills, nested clips and easing curves, menu pages from the game's template (`13_menu_pages.lua`), joints stack in the editor, Surf and Turf page 2's background no longer races (Classic 4.0), the Mighty Eagle no longer breaks the ground pieces, the 4.0 store needs a connection, the Red's Mighty Feathers tutorial freezes the world, Stella's rays stop on the ground, Classic 2.0.0 (PC) loads its own pictures and fonts again, Escape in a Shift+P playtest only ends the playtest, three or more selected objects can be jointed in a chain, the borders of a restricted aspect ratio stay black, tints above 1 brighten (the extra scripts' highlights show), a portal no longer counts as a hit, `addOutline` is new, `episodes.lua` is in the `extra_scripts` folder, the aiming aid dots have an outline, Stella's slow motion eases out and Dahlia's kick follows the mass of what it hits; Angry Birds Seasons 6.6.2: its stream sheets (`.stream`, `.stream.7z`) and the `common` profile load and its level start opens the groups the exe opens (`createNonPhysical` is added), and the older iPhone packages (Classic 2.2.0, the Hatchery, 8.0.3) are no longer mistaken for it, Angry Birds 8.0.3 runs on Box2D 2.3.0 with its exe's values, plays its Ogg sounds, zooms with the wheel, draws the sling's band and the trajectory puffs, and its structures stand until they are hit, Classic 1.0.0 saves with a table `gameStarts` load, Angry Birds 4.0 (PC) and Seasons 4.x no longer stop when pausing or at the menu with a save whose `playtime` is a table (4.5 had turned it into a number), and `forceX` / `forceY` push like the retail game (multiplied by the block's mass; `forceRelative` instead of them when set), Angry Birds Friends finds the Social account that logged in last, the Social server has a starter level when `poached-eggs.json` is missing, the clouds of Bad Piggies drift in Angry Birds 4.0 and Seasons 4.x, the "+" next to the power-ups of Angry Birds 4.0 opens the shop, and the suction particles of the Egg Defender suckers fly towards the sucker, and a game in a restricted aspect ratio (the Egg Defender) is drawn inside dark grey borders with the stickers, with the clicks in the right place, and Seasons 4.1.0 portals teleport objects (and `extras/extra_scripts/12_portals.lua` gives them to every other game, in Lua), the glue of the plunger blocks (collider 10) welds the bird or egg it touches to its plunger, collisions follow the retail code (no double-counted points; ignoreGroundDamage, ignoreAllDamage and noCollisionDamage blocks take no collision damage)

**New in 4.5:** Angry Birds 4.0 for PC has its power-ups, its in-game store (the game's own power-up shop, purchases free) and the debug keys of `debugUtils.lua` (also in Seasons 4.x), no gap of sand under the Bad Piggies sea (foreground layers at the exe's default scale), the Surf and Turf rain falls as slanted streaks (particles start at their emitter's angle, as the exe does), Friends 2.0.0's Christmas tree slingshot in Classic 1.6.2 (`extras/extra_scripts/11_christmas_slingshot.lua`), Red's Mighty Feathers' balloons, fans and rockets push with the forces of their definitions (Classic 3.x and 4.0), saves with a table `playtime` no longer stop the older Classic games at the menu, the `fillBelow` colour of Seasons theme layers, `setObjectAlpha` works again, the Social check says when an older server is running, `extra_scripts.lua` is split into one file per feature (`extras/extra_scripts/`) with fixes to Stella's abilities (no removal mid-ability, Dahlia through immovable blocks, Luca's full wave), the engine's background, foreground, bird trail and aiming aid written in Lua for mods (`extras/extra_scripts/native_drawing/`, `drawTrail` / `drawAim` events), and `--decrypt` stops runaway decompiles

**New in 4.4:** Stella's unused natives `native_applySensorForces` and `native_setThemeFgLayerOffsetY` matched against the retail binary and documented for modders (`applySensorForces` in every game), every other native Stella registers matched and documented too (`getObjectVertices`, `decomposePolygon` with the game's own algorithm, `objectAndTrackOverlap`, `drawPolygon`, `native_shareScreenShot` and five that do next to nothing in the shipped game), Angry Birds 4.0 for PC has every Lua function its exe registers (Short Fuse levels and the Egg Defender walls load and draw, Red's Mighty Feathers' `getRadius`, theme rectangle layers with their flashes and tints, joint lists, composite-sprite parts, text input fields and more), Stella's theme foreground is drawn, the Sling Scope switches off in every game (Rio kept it after a reset during a pull), Friends finds the Social server (`socialPlayer` / `socialServer` in `config.lua`), the Christmas tree slingshot keeps its collision rules after a reset, Classic 3.x data with cleared levels no longer stays black after the splash, the Bad Piggies sea and foam sway up and down (`setThemeForegroundOffsetY`)

**New in 4.3:** Rio's Samba Burst power-up works (`setStatic`) and Rio particles turn by their own angle range, the Sling Scope leaves from the bird's real position (`tuning["scope.accurate"]`), Friends 2.0.0's Christmas tree slingshot no longer collides with the birds (its lobbed ornaments hit everything but birds), the Wingman animation shows its comic background again, "Connect now!" logs in through the Social account instead of failing, the Tutorial Tournament's end no longer leaves the level buttons shut, both Friends versions have a coin shop (paid with the fake ad) while a network is on, and Rio 2.0.0's aiming aid uses the red sling dot

**New in 4.2.1:** pop-ups of the scripts keep their clicks to themselves (a button of one no longer presses the one under it), the Stella abilities wait while the game is paused and slow only the physics, Willow's boost starts by itself when her spin runs out and she keeps her speed while turning, Dahlia stays inside the level and her kick pushes the way her body faces

**New in 4.2:** Friends coins can be shared with (or moved to and from) the Social account, "Log in with Facebook" in Friends looks for the Social account and says so when there is a connection but no account, Space 1.1.0's drifting background elements loop at the screen's edge, per-sprite control also covers the Stella / Space theme layers and the bird trail, background and foreground sprites that scripts can move, scale, rotate, fade or hide one repeat at a time (`getBackgroundSprites`, `setBackgroundSprite`), the wheel in Friends scrolls the profile panel or zooms the game, never both, the backgrounds of the 3.3.0 apk no longer sink when the view is zoomed out, every Stella ability draws its own aim aids in Classic (Luca's wave marks with a target or wall glow, Poppy's dotted line with the twirl at the tap, Willow's fading dots with a contact marker, Dahlia's flowing particles), Dahlia hits harder, Stella and the other iPhone packages (Star Wars, Space, Rio HD) load their own natives again (Stella's menu answers the mouse), Rio HD 2.0.0 levels no longer freeze, coin ads need only a network connection (not the Social server), Stella's ability aiming dots grow and fade like the retail game

**New in 4.1.2.1:** the Social server check of the wallet no longer holds the game still when the server does not answer (`httpGetAsync`, `httpPoll`), and the background shimmer of the laser mod is off by default (it halved the frame rate)

**New in 4.1.2:** Stella's five bird abilities for the Classic birds in `extra_scripts.lua` (ricochet, scream, drop, dash, teleport; the laser goes to the Big Brother Bird), the episode system as one self-contained `extras/episodes.lua` (no longer in `extra_scripts.lua`), more of the engine's built-in numbers in the `tuning` table (the marmosets' stand-up, what counts as moving, gravity sensors, zoom and speed limits) and `listTuning` / `getTuning`, plain writes to `objects.world[name]` (`x`, `y`, `angle`, `xVel`, `yVel`, `density`, `friction`, `restitution`, `radius`, `z_order`, `collisionEnabled`) reach the body, and keys can be added or removed, `math.sin` / `cos` / `tan` and Box2D's rotations with the x87's 66-bit pi, an internet check that really tries a connection, and a reason in the "Social server does not answer" window

**New in 4.1.1:** `setRenderScale` / `getRenderScale` (and number-form `setScale` / `getScale`) scaling around a point

**New in 4.1:** round pop-ups in the green of the pause menu (`drawRoundRect`), a purchase window with the Angry Birds Social piggy bank, a wallet of coins (F10) shared with the Social stand-in server, a fake ad that rewards coins and needs a network connection and the server (`isNetworkConnected`, `isOnline`, `getWalletInfo`, `abCoinsConfig`, hooks for scripts), a language list (F9) that reads every language of a game's text files and remembers the choice, Game Center leaderboards, notification timers, an analytics log and update checks answered on this computer, Star Wars natives matched against the executable (particles, Cloud City backgrounds, theme offsets, menu particles, the sling's rubber band, smooth zooming, stats), Stella's Inflate power-up (`native_resizeRadius`), the Social V1 page and Avatar Creator profile picture, the episodes file for Android and iPhone builds with the old menu, wrapped messages in the Social levels list, and episode names for the pop-up episode style

**New in 3.9:** the `social-server/` folder (a stand-in server for Angry Birds Social that anyone can run or host), an `episodes.lua` for the menus before 2.0.0 (Classic 1.6.2 / 1.6.3.1: the levels of each world and their folder, the art and the order of the six episode tiles; Seasons 2.3.0 and before: the levels of each pack; `extras/episodes.lua`), F12 lists the levels of a Social stand-in server and plays the one that is picked (`extras/extra_scripts.lua`, `socialLevels`; the script natives `httpGet` and `playLevelText`), key 8 (the hit-box view) of Classic 1.6.2 no longer fails on birds, pigs and props, round static rocks for Classic 1.6.2 levels (`StaticBlockThemeNN_07`, `_08` and `_09`, drawn with the theme's ground texture), a level file dropped on the window outside a level is played like any other level (birds, physics and keys work), the exe that replaces the retail exe keeps its icons and version information (Explorer, taskbar and title bar), a saved `.exe.original` dropped on the engine puts itself back, an `.apk` or `.ipa` dropped on it can be played or replaced by the engine (kept as `.original`), `debugTools = false` in `config.lua` turns off the command prompt, the debug keys and the speed keys (the replace asks whether to keep them), no command prompt flashes up when it is off, and the floating scores use the black-outlined font of the other releases (`floatingScoreFont`)

**New in 3.8.1:** the editor's joint window goes on past "Destroy-attached" with pulley, gear, mouse, line / wheel, friction and rope joints (F6 to F11), a click on the level spawner's picture lets you move the level about as a half-transparent copy before it is put down, folders and levels come in the order the game loads them, and the picture uses the blocks' own images

**New in 3.8:** the level spawner (F1, or dropping a level file) makes objects the way the game loads them (rotated, static blocks with their textures, the spawned birds join the line-up), walks through every level folder, shows a picture of the level, `listDataFolder`

**New in 3.7.3.1:** no screen wipe on the way into, out of and around the editor of Classic 1.6.2

**New in 3.7.1 to 3.7.3:** saved levels put birds back properly (the flying bird, the bird sent to the slingshot, the body type, the trail), `console = false` in `config.lua` closes the command prompt window, `getBodyType`

**New in 3.7:** F1 (or dropping a level file on the window) spawns another level's blocks, pigs and joints into the level that is being played, and split Blue Birds are kept and tween back on restart

**New in 3.6:** a pop-up when pressing Level select or Menu on the pause page (leave and keep, or leave and start over; save states are written only when asked for), a guide to adding and removing achievements, hole blocks made by every creation call, no screen wipe in the level editor, the older joint call taking the newer joint types, the collision skin in every game, and blocks with holes (a box, circle or polygon outline with holes of any shape at any position, cut out of the physics and the sprite: the wood blocks `WoodBlock16` and `WoodBlock17`, `createShapeWithHoles`, `registerHoles`)

**New in 3.5:** save states in the engine, for every game (leave a level half played, also by closing the game, and come back to exactly that), and the Box2D joints no editor offers as `createJoint` types 6 to 11 (pulley, gear, mouse, line / wheel, friction, rope; the rope joint was back-ported to the bundled Box2D 2.1.1). The editor keys of every game are in [`docs/USAGE.md`](docs/USAGE.md#editor-keys)

**New in 3.3:** a crash when loading a level from the update script fixed (1.0.0 level 1-8), --decrypt no longer hangs on scripts unluac repeats for ever, shaders written in GLSL with live reload, editable presets and a console shader creator, the layout (`setOffset`, `setLayoutScale`, `setMirror`) of the natively drawn backgrounds, foregrounds, trajectory dots and particles can be changed from Lua

**New in 3.2:** an achievement page (F7) with how-to texts and the games' own unlock pop-ups, Friends 2.0.0 saves, menus that follow the window and Friends 1.0.0's tournament levels, Stella's ability, Space 1.1.0 gravity boxes, rings and background drift, the slingshot menu and Christmas tree slingshot in Friends 2.0.0, no stray debug console in Friends 2.0.0, Stella's level exit loop fixed, Angry Birds HD 1.4.2's level-selection back button, world achievements and frame-rate independent menu balloons, Seasons 4.1.0 for PC starting, achievements in the Android and Seasons 4.x PC data, Seasons 4.1.0 portals that teleport objects (and `extras/extra_scripts/12_portals.lua` for the other games), and the scripts of Angry Birds Seasons 6.6.2, whose start-up code now runs (the game is not playable yet).

**Not affiliated with, endorsed by or connected to Rovio Entertainment.** "Angry Birds" and everything in the game belong to their owners. This repository contains no game files: no scripts, images, sounds, levels or executables. To run it you need your own legally obtained copy of the game.

## Supported games

| Game | Play | Level editor | Notes |
|---|---|---|---|
| Angry Birds 1.0.0 (PC) | Playable | Works | The backgrounds of the first five packs draw |
| Angry Birds 1.6.2 / 1.6.3.1 (PC) | Playable | Works | 1.6.3.1 has no editor in its scripts, the engine brings Rovio's 1.6.2 one |
| Angry Birds 2.0.0 (PC) | Playable, a few known visual gaps | Works ("Editor" on the main menu) | |
| Angry Birds Seasons 1.0.0 and 2.2.0 (PC) | Playable | Works | 2.2.0 (Year of the Dragon) has the theme menus with parallax and its own cursor |
| Angry Birds Seasons 4.1.0, South Hamerica (PC) | Starts (the start-up errors of 2.9 are fixed); not confirmed playable end to end | Not tested | Its scripts are split over `scripts_common` and need `requireFile` |
| Angry Birds Social (Flash, patched) | **Playable** (levels, editor, sharing, scores) in a Flash-capable browser against the bundled stand-in server (`social-server/`), not in the engine | Its own level editor | Comes with every release; the game's own files are not included, see [`social-server/README.txt`](social-server/README.txt). Social levels play in Classic through F12 |
| Angry Birds Rio 1.4.2 (PC) | Playable | Works | Physics follows the exe's own Box2D 2.2 solver; ice ("light") blocks are stable |
| Angry Birds Space 1.3.1 (PC) | Levels load and play (first theme tested) | Yes (F2) | Planet gravity, aiming aid and camera work; later themes, bosses and compound bodies are less tested |
| Angry Birds Star Wars 1.5.0 (PC) | Playable (Hoth, Tatooine and Endor levels load); contact filter, damage, water, kill timers, per-frame sync and the aiming aid follow the exe | Not tested | Known gaps below |
| Angry Birds 1.3.5 (Android `.apk`) | Playable: menus, episode and level select, levels with their tutorials | Not tested | Opened by dragging the `.apk` onto the exe; see Quick start |
| Angry Birds 2.1.0 (Android `.apk`) | Playable: menus, episode and level select, levels with their tutorials | Not tested | Same; the Birdday Party confetti keeps drawing after a tutorial closes |
| Angry Birds 3.3.0 (Android `.apk`) | Starts and plays: menus, episode select, Red's Mighty Feathers (both pages: the 15 classic levels and the 15 Egg Defender levels) | Not tested | Scripts split over `scripts` and `scripts_common`; later levels need earlier ones cleared, as in the game; the pause menu shows a local Rovio News card in its promo space |
| Angry Birds Seasons 2.3.0 (Android `.apk`) | Starts and plays: menus, Seasons 2012 / 2011 episodes, Cherry Blossom level 1 with its tutorials; the Mighty Dragon is drawn at its size and the point pop-ups stay while paused | Works (the engine's classic editor) | Opened by dragging the `.apk` onto the exe; the ad checks answer "no" |
| Angry Birds Free 1.0.0 (iPhone `.ipa`, the Lite game) | Playable: all levels, saves, the video at the end (its sound is mixed down to mono, as the game mixes in mono) | Opens levels | Opened by dragging the `.ipa` onto the exe; the sky textures are PVRTC, read by the engine |
| Angry Birds Seasons 2.4.1 (iPhone/iPad `.ipa`, with Piglantis) | Starts and plays; Piglantis: the water is drawn, scrolls and has buoyancy (compared with a recording of 1-1; the retina picture set is off unless `--retina`) | Not tested | iPad-sized data runs as `deviceModel = "ipad"`; the water tint and wave speeds are estimated |
| Angry Birds Star Wars 1.0.0 (iPhone `.ipa`) | Plays: menus, Tatooine levels, with the Star Wars contact rules (Luke's lightsaber cuts blocks) | Not tested | Opened by dragging the `.ipa` onto the exe |
| Angry Birds Rio HD 2.0.0 (iPad `.ipa`) | Plays: menus, Rio and Rio 2 chapters, levels, power-ups; wide windows use the 1024x768 pictures | Off (the build's editor is incomplete) | WebP pictures need Windows' "WebP Image Extensions" (installed with Windows 10 / 11) |
| Angry Birds HD 1.4.2 (iPad `.ipa`) | Playable at 1024x768 | Not tested | |
| Angry Birds Space 1.1.0 (iPhone `.ipa`) | Plays: main menu, episodes, levels, with the iPhone backgrounds (sky, moon, planets, clouds) | Yes (F2, the engine's) | |
| Angry Birds Hatchery Island (iPad `.ipa`) | Starts: menus, levels | Not tested | Its server clock is this computer's clock |
| Angry Birds Stella 1.0.0 (iPhone `.ipa`) | Starts; main menu, map intro, intro comic, level map; levels 1 to 4 play (aim, shoot, blocks break, Stella's hold-aim jump) | | Levels after 4 not checked; slow |
| Angry Birds Seasons 4.1.0 (iPhone `.ipa`) | Plays: main menu, episode and level select (the strip settles on an episode), levels (JSON sprite sheets, RVIO composites, JPEG splashes), Game Center banners | Not tested | Phone scripts; background layers follow the camera up and down; water and some collision rules are not right yet (see CHANGELOG) |
| Angry Birds Friends 1.0.0 (iPhone `.ipa`) | Plays: the tutorial, Power-up Practice and the Weekly Tournament against the Red Bird (three-star scores) and Yellow Bird (two-star scores) bots, with a local stand-in for the server (login, weekly levels and results, Bird Coins, the power-up shop, daily rewards) | Not tested | No real friends; the shop prices and rewards are made up |
| Angry Birds Friends 2.0.0 (Android `.apk`) | Plays: the tutorial (Tutorial Tournament with the Red and Chuck bots), and "Play Tournament" as a guest on a local stand-in server: the Weekly Tournament on level files you add (docs/USAGE.md), score lists against Red (three-star scores) and Chuck (two-star scores), weekly results with coin prizes and trophies, coins for stars, the power-up and slingshot shop, the daily wheel | Not tested | Leagues (Glass to Diamond, bots, weekly promotion and prizes); no Facebook; the `.apk` has no tournament levels (Friends 1.0.0's are used when its `.ipa` is found; your own in `data\levels\tournament` replace them); menus follow a resized window; prices and prizes are made up; flight path dots and the Sling Scope path are drawn |
| Angry Birds 1.0 (iPhone `.ipa`) | Starts: menus, level list, level 1-1 (birds launch, blocks and pigs react) | Not tested | Flat data folder, no `loadlist.lua`, boxes given by half sizes; background layer speeds are estimates, later levels and sounds not compared yet |
| Angry Birds Rio 1.4.2 (Android `.apk`) | Starts and plays; the title music (a zipped mp3 in the apk) plays | Not tested | Opened by dragging the `.apk` onto the exe |

## Quick start

1. **Build it** (Windows, Visual Studio and CMake; see [Build](#build)) or take the exe from a release zip (`AngryBirdsEngine-v3.7.3.1.zip`, made by `make_release.bat`).
2. **Start it from inside the game's folder**, the one that holds `config.lua`:

       cd /d "C:\Program Files (x86)\Rovio\Angry Birds"
       C:\path\to\AngryBirdsEngine.exe

   It works the same for every supported PC game, from its own folder. For an Android `.apk` or an iPhone `.ipa` give the file instead: drag it onto the exe, or run `AngryBirdsEngine.exe C:\path\AngryBirds_2.1.0.apk` (no game folder needed; the data is unpacked once into `%LOCALAPPDATA%\AngryBirdsEngine\apk`). Do not name the exe `angrybirds.exe`: Windows treats that as the original's name and would overwrite it.
3. Saves go to `%APPDATA%\<publisher>\<product>` and are shared with the original game; `--userdata .` keeps them next to the engine instead.

More in [`docs/USAGE.md`](docs/USAGE.md): the command line, controls, the typed console, debug keys, the level editors and the plain-text `dec` folder.

## What works

- The original scripts and levels, including the encrypted ones (AES), run unmodified.
- Box2D physics with each exe's own settings (2.1 for Classic and Seasons, 2.2 for Rio, Space and Star Wars), the original collision and damage rules and the fixed frame update; Star Wars additionally has its own contact filter, damage, water and kill-timer rules.
- Level editors in the games that have one, saving over the original level file.
- Sprite sheets, bitmap fonts, particles (including level and menu particle layers and parallax), OpenGL 1.x drawing with scaling, rotation, transparency, tint and blend modes.
- Audio (WAV, MP3), video cutscenes (H.264 in MP4), the game's loops.
- Menus, level select, tutorials, pause, restart and level-complete flows in all supported versions.
- Saves shared with the original game (encrypted and plain format).
- A DPI-aware resizable window (the scripts' `resolutionChanged` runs), smoothed frame times, a typed console and debug tools.
- Since 3.3 the engine exe can take the place of the game's own exe: drag the game's `.exe` onto the engine (the original is saved as `<name>.exe.original`), drag it on again to put the original back (`--replace-exe`, `--restore-exe`; `docs/USAGE.md`); since 3.9 the replaced exe carries the original's icons, the replace asks whether the command prompt and the debug tools stay on, and dropping the saved `<name>.exe.original` on the engine puts it back too.
- Rewind: `rewind(frames)` in Lua or `rewind [frames]` in the console puts the physics objects back up to 600 frames (since 3.3 the history is readable and its length settable, and the `motion` library plays it back as a movement with any easing, tweens and teleports objects and lets a Lua function decide the movement: `docs/SCRIPTING.md`, "The history and the `motion` library"); files dropped on the window play as a level (spawn into the level when one is running) or run as a script (`onFileDropped` lets a script decide); the iOS games show a Game Center banner for each achievement, and F7 (or the game's Game Center button, or HD 1.4.2's Crystal button) opens a scrolling page listing every achievement, how to get it and which are unlocked; unlocks show in the game's own pop-up.
- Android and iPhone: drag an `.apk` or `.ipa` onto the exe (or open it with the exe) and it runs the game's data, see [`docs/USAGE.md`](docs/USAGE.md#opening-an-android-apk-or-iphone-ipa).
- Mods for any game: drag one or more `.lua` files onto the exe together with the `.apk` / `.ipa` (or on their own for a PC game) and they are loaded once the game scripts are up, like `extra_scripts.lua` is for 1.6.2. `extras/extra_scripts.lua` with its `extras/extra_scripts/` folder (screen wipe, aiming aid with silhouettes of the bird) works this way with 1.3.5 and the Angry Birds Free `.ipa`.
- For mod makers: nearly everything can be changed from Lua. The `engine` table (originals of every native, events, rule hooks `engine.shouldCollide` / `engine.force` / `engine.damage` / `engine.strengthChange` / `engine.drawObject` / `engine.drawSprite`, so a script can change the force, damage and drawing of every hit and every sprite), the `tuning` table (about 40 built-in constants of the physics, damage, water, wobble, zoom, particles and backgrounds), theme layers as data (`getThemeLayers` / `setThemeLayer`, `getCamera`, `drawBackground` / `drawGame` events, so a script can do sine-wave parallax), plus the extra script functions (collider types, alpha, silhouettes, collision prediction, per-object gravity, audio and graphics controls). The compiled-in remainder (Box2D's own code, the OpenGL quad drawing) is listed in [`docs/SCRIPTING.md`](docs/SCRIPTING.md#what-can-still-not-be-reached-from-lua).

## Documentation

| File | What is in it |
|---|---|
| [`docs/USAGE.md`](docs/USAGE.md) | Running the engine, command line options, controls, debug keys and logging, the console, environment variables, the `dec` folder |
| [`docs/SCRIPTING.md`](docs/SCRIPTING.md) | Everything for script writers and modders: the functions the engine adds, the full native function reference, the `engine` table and hooks for changing the engine from Lua, Star Wars parameters and callbacks |
| [`social-server/`](social-server/README.txt) | A stand-in server for the dead Angry Birds Social (Node.js): sign-in, level editor and sharing, high scores, a Players page, the link to Classic levels; [`HOSTING.txt`](social-server/HOSTING.txt) for running it for other players. It holds no game files: bring your own copy of the game |
| [`CHANGELOG.md`](CHANGELOG.md) | What changed in each version |
| [`docs/DEVELOPMENT.md`](docs/DEVELOPMENT.md) | Research notes with exe addresses and the guesses still to check |

## Known gaps

- Editors: the Seasons editors start with the camera zoomed out on an empty "new level" page; a level that has no birds crashes when playtested (Shift+P), as it would in the original. Ctrl+S writes into the game's `data/levels` folder, so a game installed in `C:\Program Files (x86)` needs the engine started as administrator (or the game copied elsewhere).
- Rio: Smuggler's Plane 11-10 and the rest of Rio's physics were checked against the retail game and behave the same. The physics was matched against the decompiled code, not retail recordings (see "Physics: how closely it follows the exes" in `CHANGELOG.md`).
- Angry Birds Space: levels of the first theme load and play; the other themes, bosses and compound bodies are untested.
- 2.2: Mauro's early score points and Golden Beachball 5 were not reproduced in the test harness.
- Not done yet in Space: the credits level's text placement and hitboxes, the particle limits, the level-select scrolling force, 1:1 graphics functions and the planet level-file parameters are still being compared with the retail exe.
- Since 3.3 `extras/extra_scripts.lua` (Classic 1.6.2 loads it by itself) also holds the laser mod: tap while a Big Brother Bird (RedBigBird; the Red Bird's until 4.1.2) flies for slow motion and a piercing laser, the laser is an octagon the size of the bird (a new shape cast, `rayCast(..., shape)`) that eases in to the cursor position it was fired at, breaks ice and glass at once, throws everything else and is stopped by rock and immovable blocks, every bird turns to face its flight (the gravity zone does not stop it), a GLSL heat-wave shimmer on the whole background (sky included) and an anti-gravity zone in front of the slingshot that a right click moves; the aiming aid bends through the zone like the real flight, and the restart button first moves the objects back to where the level began, then restarts without the screen wipe (the entrance wipe stays), and, since 3.4, three new wood blocks (star, wedge, chevron; `shapeBlocks`) made possible by concave polygon physics; switches and numbers are in the `laserMod` table (see `CHANGELOG.md`, 3.3).
- Since 3.3 you can write your own shaders (GLSL, files in the `shaders` folder with live reload; the presets are editable too; see `docs/SCRIPTING.md`, "Shaders") when the graphics driver has OpenGL 2.0 shaders; the CPU test renderer cannot run them. The natively drawn backgrounds, foregrounds, trajectory dots and aiming aid can be styled through the targets `"background"`, `"foreground"`, `"trajectory"` and `"particles"`, and since 3.3 their layout too (`setOffset`, `setLayoutScale`, `setMirror`).
- A few natives are not implemented (for example the colour table behind `drawBoxNative` and `setupCompoObject`).
- Windows only so far; the code is plain SDL2 and should port, but only Windows is tested.
- Angry Birds Star Wars: the space-theme backgrounds of Hoth are not right yet; leaving a level through the level selection can crash on some saves (deathstar_1). Logs for these (`AB_DRAWDBG=1`, see `docs/USAGE.md`) are the most useful thing to send. The Star Wars level editor is untested, `renderGravityVisualsNative` draws nothing in the game's own scripts (as in the exe), and the `STREAM_1` editor block is untested.

## Build

    cd /d C:\path\to\engine
    cmake -S . -B build -A Win32
    cmake --build build --config Release
    ctest --test-dir build -C Release

(Use `-A x64` for a 64-bit build.) SDL2 is downloaded and built on the first configure if CMake cannot find it (internet needed). The program is `build\Release\AngryBirdsEngine.exe` (`Debug` for a debug build).


The build also makes `AngryBirdsEngine.gdf`, the game definition file the Windows Games Explorer reads (name, description, version, genre, the exe to start, thumbnail and icon). It is made from `extras/gdf` (`game.gdf.xml`, `thumbnail.png`, `icon.ico`): edit them and rebuild. Configure with `-DAB_GDF_RETAIL=ON` to get `Angry Birds.gdf` with the original game's ID instead; put it, with `AngryBirdsEngine.exe`, in the game's folder in place of the original `Angry Birds.gdf` (keep a copy of that one), and the game's Games Explorer entry starts the engine.
`make_release.bat v4.1` builds a clean release exe and zips it with the licences into `AngryBirdsEngine-v4.1.zip` (`make_release.bat v4.1 publish` also makes the GitHub release). `publish.bat v3.5 "what changed"` does it all in one go: build, tests, a check for personal names, commit, push and the GitHub release. The whole routine, from a change to a published release, with the one-time setup, is in [`docs/RELEASING.md`](docs/RELEASING.md).

## How it works

The original executable embeds a Lua 5.1 interpreter and about 130 native functions. The scripts call these for drawing, physics, audio, files and input. This project reimplements those natives, working from the decompiled exe, so that everything above them, the actual game, is the original code.

| Folder | What it holds |
|---|---|
| `src/lua/` | Script host, the registered natives (`lua_api`), the save states (`save_states.cpp`), the AES script/level/save decryption, the Lua side of the frame update |
| `src/game/` | Collision and damage rules, the per-frame update (exe 0x40b670, 0x408980) |
| `src/physics/` | Box2D world, bodies, joints and the exe's collision filter |
| `src/engine/` | `GamePlatform`: level loading, objects, particles, sprite sheets, fonts, input, drawing |
| `src/audio/` | Mixer for WAV and MP3 |
| `src/window/` | SDL2 window, OpenGL backend, command line |
| `third_party/` | Lua 5.1 (float numbers), Box2D 2.1.1 and 2.2.0 with the exe's tuned constants, minimp3 |
| `tests/` | Unit tests and the script boot / level / render test programs |

The research behind the code, with the exe addresses and the guesses still to check, is in [`docs/DEVELOPMENT.md`](docs/DEVELOPMENT.md).

## Tests

    cmake --build build --config Debug
    ctest --test-dir build -C Debug

The physics tests cover Box2D 2.1.1 and 2.2.0, the Rio and Star Wars rules (contact filter, water, kill timers, line shapes) and the frame update.

## Contributing

Bug reports and findings from the original executables are welcome as issues. Please do not attach game files. For a drawing or physics bug, say which game and level and attach the last lines of the debug output (see `docs/USAGE.md`).

## Licence

The code in this repository is MIT licensed (`LICENSE`). Lua, Box2D, minimp3 and h264bsd in `third_party/` keep their own licences, see the `LICENSE` files in their folders.
