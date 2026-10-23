# Dialogue: conversations, cutscenes and cinematics

This folder runs everything the characters say: talking to someone on the map,
scripted scenes, signs and books, and the animated story cinematics with their
captions.

## Conversations

A conversation is a **Borg13 file**: a tree of lines. Each line has a text, up
to 4 script commands and up to 8 child lines. The files work together like
this:

| File | What it does |
|---|---|
| `DialogueMode.cpp` | The **dialogue game state**. `dialoug_func` starts a conversation; `Dialog_GameState` then runs every frame: controller, widgets, the map or a plain background behind the box, and at the end it frees everything and says which game state comes next (map, shop, battle, training, a cinematic, ...). What happens at each step depends on the conversation's kind (`start_func`): 0 = talking to someone on the map, 1 = a scripted scene on the map, 3 = a one-liner, 2 and 4 = scenes on a background. For each kind there is a table of step functions (`funcs0`..`funcs5`: start, every frame, a choice, ..., leave), e.g. `MapTalkStart`, `MapSceneTick`, `OneLinerEnd`. |
| `DialogNode.cpp` | **Runs the script** line by line. A line's type says how the next line is picked: a plain line, a yes/no check, a case (a value picks the children), or a tree of choices. Script commands go to three callbacks. |
| `DialogueActors.cpp` | **The three callbacks**: actor and camera commands (create an actor, turn it, move the camera), checks that give a value (party member, event flag, best skill, gold, ...) and actions (flags, gold, items, start a shop, a battle or training, add a member, ...). Also puts the hero's name into the texts. |
| `DialogueFuncs.cpp` | **The dialogue box** (`DialougeClass`): portrait, background, the line of text and a scroll menu of answers; the big full-screen boxes for books and plaques. |
| `DialogueButtons.cpp` | The box's **buttons**: the d-pad and A/B pick an answer. |
| `globals/dialoug.cpp` | The folder's global variables, waiting to be placed in their real source file (not built yet). |

So talking to someone goes: the map calls `dialoug_func` -> the game switches to
`Dialog_GameState` -> `DialogNode` reads the lines -> `DialogueActors` carries
out their commands -> `DialougeClass` shows the text and answers.

## Cinematics

| File | What it does |
|---|---|
| `Cinematic.cpp` | Plays a **cinematic** (the opening, Shadow, Roog, the ending): a list of Borg6 animated scenes with music, captions and coloured fades between them. `Cinematic::Load` starts one, `Cinematic::Tick` plays it, and at the end it sets the cinematic's event flag and picks the next game state. |
| `CinematicText.cpp` | The **captions**: a table in the ROM gives each scene's lines; each line is compressed and encrypted and starts with its start and end time. |
| `WidgetCinematicText.cpp` | The **caption box**: a black box with a gradient strip above it and one text inside. |

## Key structs

- `include/dialogue/dialoug.h`:
  - `dialougemode_struct` (`dialougemode_pointer`): the running conversation's
    state: kind and step tables, its `state` (0 start, 1 running, 2 fading out,
    3 leave), the actor talked to, the next game state.
  - `dialougeInstance`: the script's progress: the lines to show (`diags`) and
    the actors in the scene.
  - `DialougeClass`: the dialogue box.
- `include/dialogue/cinematics.h`: `CinematicStruct` (the playing cinematic),
  `cinematictext_struct` (the caption table and the current line) and
  `WidgetCinematicText` (the caption box).
- The Borg13 script format itself is in `include/borg/borg13.h`.

## Still parked

Nothing: every function in this folder is built from our C++. What was tried on the hard
ones is in the maintainers' STUCK notes (not in this repository).
