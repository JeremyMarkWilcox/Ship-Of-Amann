# game/ — the game loop, game states, the trek and the title

This folder is the "conductor" of the game: it decides each frame **which
part of the game runs** (title screen, walking around, combat, pause menu,
dialogue, cinematics, credits...), starts and ends those parts, and keeps
the story progress (event flags). The parts themselves live in other folders
(combat/, world/, dialogue/, ui/...).

## Two levels of state

**1. The app state** (`gGlobals.appstate`, in `src/engine/App.cpp`). Each
frame the app runs the free and load queues (see `src/borg/README.md`), then
one app state:

| App state | Function | File |
|---|---|---|
| 0 | intro music and splash screens | title/IntroMusic.cpp (calls title/TitleSplash.cpp) |
| 1 | the game itself | Game.cpp (`appState_1`) |
| 2 | Controller Pak manager | save/contpak/ |
| 3, 5 | Controller Pak check, region/controller check at boot | engine/App.cpp |
| 4 | (other app state) | engine/App.cpp |

**2. The game state** (`gGlobals.gameStateA`, the `GameStateA` enum in
`include/globals.h`). Inside app state 1, `appState_1` in **Game.cpp**:

- on the first frame, loads all the game databases (`init_DBs`)
- every frame, moves the screen fade one step and hands the frame to the
  current game state

Each game state function returns the next game state:

| Game state | Function | File |
|---|---|---|
| `GameStateA_Initalize` | the title screen with the flying camera | title/TitleFlycam.cpp (`gameStart`) |
| `GameStateA_1`, `_9` | the trek: walking around on a map | GameTrek.cpp (`Trek_GameState`) |
| `GameStateA_Combat` | a battle | combat/ (`Combat_GameState`) |
| `GameStateA_Pause`, `_5`..`_8` | pause menu, shops, trainers, barter, loot | PauseMenu.cpp (`Pause_GameState`) |
| `GameStateA_Dialog` | a conversation | dialogue/ (`Dialog_GameState`) |
| `GameStateA_Cinematic` | a cutscene | dialogue/ (`Cinematic::Tick`) |
| `GameStateA_ContPak` | Controller Pak menu | save/contpak/ |
| `GameStateA_Credits` | the end credits | Game.cpp (`Credits_GameState`) |
| `GameStateA_0` | quit: free everything and go back to the title | Game.cpp |

**The trek's own sub-state.** While walking, the trek has a second state
(`gameStateB`, the `GameStateB` enum in `include/gameclasses/PlayerData.h`)
that says what to switch to next: combat, camping, a shop, help, loot, a
cinematic, the credits... `Trek_GameState` checks it every frame.

## The files

**The frame and the flow**

- **Game.cpp**: `appState_1` (above), loading and freeing the databases,
  and the credits state.
- **GameTrek.cpp**: the trek state:
  - draws the world, sky and HUD, and lets game time pass
  - reads the controller for the player and the open menus
  - takes the "snapshot" picture that the pause menu shows
  - flies the title camera across map cells
- **TrekInit.cpp**: sets up the map view when the player arrives on a map
  (HUD, wandering monsters, the zone engine, the player's actor, the camera),
  and frees it again when they leave.
- **PauseMenu.cpp**: the pause state:
  - darkens the last frame's picture slowly
  - opens the big pause menu over it
  - goes back to the map, combat or the title screen when it closes

**Story progress (event flags)**

- **GameStateFunnel.cpp**: the big table of numbered event flags (story
  progress and world state), loaded from the ROM at start. It also keeps some
  flag groups in step with the game: time of day, calendar, weather, terrain,
  and the party's best stat and skill values (so dialogue can test them).
- **GameStateLib.cpp**: the rules for computed flags ("set when 3 of these
  are set", "set when all of these are set"). `ProcessGameStates`
  re-checks them until nothing changes any more.

**Other game events**

- **Camp.cpp**: making camp. First it checks for an ambush, then plays a
  campfire scene or a story talk.
- **Gameover.cpp**: when Alaron dies, he wakes up in a dream and a scene
  plays; he is healed.
- **CheatCodes.cpp**: the secret words for the name entry screen (big heads,
  flea mode, gold...).
- **Globals.cpp**: small shared helpers:
  - dice and random numbers
  - the skill-check table
  - setting up random battles and camp ambushes
  - `AppendText`
  - the minimap on/off switches

**Text tables**

- **RomStrings.cpp**: loads a compressed, encrypted string table from the
  cartridge and unpacks and decrypts it.
- **CommonStrings.cpp**: loads the shared texts (item names, weekdays,
  messages...) once, and points many label lists into them.

**title/**

- **IntroMusic.cpp**: game state 0. It starts the intro music, then runs the
  splash screens.
- **TitleSplash.cpp**: the screens before the title, in this order:
  Expansion Pak note, copyright, the spinning N64 logo, the THQ logo, the
  H2O logo. Each one fades in, stays a while, then fades out.
- **TitleFlycam.cpp**: the title screen state. It opens the title menu and
  flies the camera through one of six real map scenes behind it, then starts
  a new or loaded game.

**globals/**

This folder's global variables, with their data, waiting for the real file
they belong to (not compiled yet).

## Key structs and headers

- `gGlobals` (`include/globals.h`): the one big structure for the game:
  - `appstate` and `gameStateA`
  - `gameVars`: the map, the player handler, particles
  - `pause` (`PauseVars`) and the title variables
  - the screen fade, `delta` (time this frame) and the text buffer
- `include/game/game.h`, `gameover.h`, `cheats.h`
- `include/game/eventFlag.h`, `Flagindecies.h`: the event flag functions and
  the flag numbers
- `include/game/romstring.h`, `commonstrings.h`: the string tables and
  their entry numbers
- `include/game/title/titleScreen.h`, `titlesplash.h`

## What is still parked (2026-10-13)

These are built from the ROM's own bytes for now; the reason is above each
one in its file.

- **GameStateFunnel.cpp**: `Event_flag_stat`, `event_flag_skill`.
- **GameTrek.cpp**: `Flycam_UpdateCamera`.
- **TrekInit.cpp**: `clear_HUD_elements`.
- **CommonStrings.cpp**: `Free` (2 instructions in another order; 72 source
  orders tried).
- **Globals.cpp**: `make_enemy_encounter`, `get_enemy_avg_lv`,
  `load_camp_ambush`.
- **title/TitleFlycam.cpp**: `flycam_func` (the ROM adds the table's base
  before the index: 4 instructions).

Everything else in this folder matches the ROM byte for byte.
