# Ship Of Amann: what's changed from the N64 game

Ship Of Amann plays Aidyn Chronicles: The First Mage exactly as it shipped on the N64, minus its bugs, with every other change optional and off by default.

It is a native PC version built on libultraship, the way Ship of Harkinian is: you supply your own copy of the US N64 ROM, and the game itself doesn't ship with it. Two rules shape every change below:

- **Broken things are fixed outright.** A crash, a lost item or a skill that did nothing is a bug, not the game's character.
- **Everything else is a setting, and its first choice is ORIGINAL** (the game as it shipped). Where the original behaviour is itself a bug, its help line says so.

## Highlights

The biggest changes. Each is described in full further down.

**Settings that help you follow the game** (Enhancements; each starts at ORIGINAL):
- **QUEST GUIDE:** what to do next, from the story so far and without spoilers: in the journal, as a mark on the compass, and on the maps.
- **GEAR COMPARE:** an item's details compare it with what the member wears now, and say who can equip it (or why not).
- **CART TRAVEL:** a carter by the road into each town you have reached rides you to the others, for a fare.
- **BATTLE TEXT:** an attack's message says why it missed or what the hit did, with the dice if you like.
- **TURN ORDER:** the coming turns as the fighters' portraits along the top of the battle screen, the one acting now first.
- **AIM INFO:** while you choose a target, the battle's box names it and how hurt it is, with its hit points and your chance to hit if you like; aiming an area spell lists who it would hit, your own side marked.

**New on the menus:**
- **HUNT** under CAMP: a camp that always finds a battle, without an ambush's disadvantage. Win it and you rest. If your best Ranger's roll works (it costs them Stamina, as in an ambush), you creep up on the monsters and they start the fight facing away.
- **Continue** on the title loads your newest save; **Quit Game** is on the title and in the pause menu.
- **Play on after the ending:** after the credits, Continue puts you back just before the last battle, with everything you had. Turn round, travel, train, and come back stronger.
- **The controls panel:** View on the pad or Tab on the keyboard shows the current screen's controls, with your bindings.

**Controls and camera:**
- **Indoors the camera stays yours.** Rooms no longer take it over with their fixed angles, and it stays inside the walls. It glides in and out past pillars and trees instead of jumping, keeps moving with Alaron as he runs away from a wall instead of hanging back and then rushing after him, glides rather than snaps when it changes direction, passes through crates, tables and other things lower than Alaron, and it stays where you turn it: the N64's one-stick camera swung itself round behind Alaron whenever you let go of the stick or turned him.
- **The right stick in battle** turns the camera; press it in for the C buttons.
- **Alaron runs faster** (RUN SPEED, on by default; ORIGINAL puts it back): half as fast again, 2.5 times the N64's pace when sprinting, and the camera keeps up.
- **Aiming** a bow, a thrown weapon or a flask steps from target to target.

**The menus' art** is redrawn: Jeremy Wilcox's lettering, page titles, icons and arrows, at four times the N64's size or more, with the calendar page and the title card cleaned up. It comes as one mod file; take it out of the `mods` folder to see the game's own.

**The stone portals** tell you what they're doing. A portal only works once you've touched both it and its twin, and the game never said so: walking into a portal now shows "Portal found" (and whether its twin is found too), and standing in one that works asks "Travel through the portal?". Pressing A at it still travels at once, as before.

**98 bug fixes**, most found by running every map cell, door, battle, spell, item, conversation, shop and save in the game by script, and by a program that played it at random for over 1,200 hours: battles that froze (Escape, Wraith Touch, hold spells), getting stuck for good in the hills, the Chaos Isle tower's ladder, conversations that crashed or never ended, saves that lost a potion or the weather, and wrong prices, ranges and descriptions. The table below lists them all.

## Bug fixes

98 of the N64 game's bugs are fixed outright, with no setting to turn them back on; the last three rows point to fixes you choose. The ID is the bug's row in the project's tracker; "port" marks bugs found while building the port.

| ID | The bug | What happens now |
| --- | --- | --- |
| B01 | Sholeh's Intelligence drops to 3 after saving and loading | Stats above 31 survive a save and load |
| B02 | Controller Pak saves get corrupted, or the whole pak is erased | Every save is written safely, the previous file is kept as a backup, and a damaged file is restored from it at start-up |
| B06 | The ending cinematic never unlocks in the Theatre | Each cinematic is unlocked the moment you see it |
| B10 | Sholeh can't be recruited if the party was full when you first met her | Her "Will you join me?" works later |
| B11 | The gate cutscene plays after you have already passed the gate | It no longer plays once you are through |
| B13 | Falling through the ground resets you to the start, sometimes forever | You are put back on the nearest solid ground, or, if you fall on from there, on the last level ground you stood on |
| B14 | A palm tree floats above the sand | It stands on the ground |
| B17 | Wands show 0, 5 or 10 charges; a Wall of Bones wand equipped before first use has 0 | Each wand keeps its own charges, equipped or in the pack |
| B20 | The Lighthouse Scroll asks for Wizard 11 (unreachable) or shows 0 | Scrolls without a spell no longer show a requirement |
| B21 | Tamberlain never appears in Terminor except in the inn cutscene | He is at the inn after the troll bridge |
| B22 | Negative gold hangs any conversation that checks money | Gold checks read the real amount |
| B23 | Saving in a glitchy spot (past the world's edge) corrupts the save | You are held inside the map, and such a save loads |
| B24 | Crash in Terminor | The always-open shop's room no longer crashes as it is drawn (its model asks for parts it doesn't have) |
| B25 | Sholeh still appears in the desert after she joins (and can join twice) | She is hidden while she is in the party |
| B26 | Some chests are already open on a new game | Each chest has its own opened mark |
| B27 | Becan stays at the Erromon inn instead of his shop | He returns to his shop |
| B29 | The Mirror spell's protection never wears off | It ends with the spell |
| B32 | Spirit and Starlight Shield leave lasting protection when they end | They take back all they gave |
| B33 | The Stamina spell lowers Stamina instead of raising it | It raises it, and takes it back when it ends |
| E02 | Some shops buy items back for more than they sell them | Haggling tops out at 30% off, so selling back never makes money |
| E04 | An equipped wand refills its charges at the start of every battle | It keeps the charges it has |
| E05 | Four treasures refill every time you come back | They are taken for good (monsters and plants still return, as designed) |
| E07 | Strength potions and spells let you equip weapons you are too weak for | Requirements are checked against your trained stats |
| Q29 | Thin sky-coloured lines along ground edges and up cliffs | The map's pieces are joined, so the lines are gone |
| port | Lugash's scene in the Barrow shows Dougal, Sholeh, Baird and Donovan even when they aren't in the party | Only the members with you appear |
| port | An enemy whose way is blocked steps onto the blocked square, on top of another fighter | It stops on the last free square |
| port | Merging with the Shadow never raises Alaron's Shield skill | It rises like his other skills |
| port | A Weakness that takes Endurance down to 1 gives back more than it took when it ends | It gives back what it took |
| port | Cradawgh's Body reveals the Eastern Beach on the pause map | Map 13 does, as the other maps reveal theirs |
| port | Haste adds 1 movement per rank (its description: 2) | 2 per rank |
| port | Stellar Gravity never stops a target (its description: at zero he cannot move) | It can hold a target in place |
| port | The Charisma Potion takes 2 Gemstones (its description: 1) | 1 Gemstone |
| port | Descriptions: the shield spells say 1 Protection per rank (they give 2), the Tap Stamina scroll says "Tap Strength", Oriana's Scroll has a placeholder, two items have each other's names | The texts say what the items and spells do |
| port | Sense Aura calls a weakness "Resistant" (Trolls to fire, Skeletons to smashing) | "Vulnerable to ..." |
| port | An item that makes you take more damage shows it as a negative resistance ("Resists: Fire -50" on the Ice Stiletto) | "Vulnerable: Fire +50" |
| port | The armor panel's "Total Protection" and "Total Defense" count only the armor and shield | Named "Armor Protection" and "Shield Defense" |
| port | The Throwing Iron throws as far as a bow (the other plain throws reach 10) | Range 10, as the Throwing Knife |
| port | The Chaos Shield (the best shield sold) is priced under weaker ones (1,000) | 2,500 |
| port | After taking off a piece of gear that isn't the last one, a second piece of the same kind can be worn (two pairs of boots, three rings), and that piece's resistance is ignored | Each kind is worn once, and every piece counts |
| port | Taking Endurance gear (the Ring of Healing, the Haste Amulet, ...) on and off while wounded raises max HP each time | Max HP stays as it was |
| port | Saving while wounded with +Endurance gear on loads at full health with hidden extra hit points | You load as hurt as you saved |
| port | Gear spells that last for ever (Boots of Speed's Haste) get an 87-hour timer after a load | They last as long as the gear is worn |
| port | Two Goblin Camp chests share one trap mark: when one explodes, the other vanishes untouched | Each chest has its own |
| port | Fire and Inferno Flasks ignore resistances (they hurt the fire-immune Fire Elemental in full) | Fire resistances and weaknesses count, as for weapons and spells; a target immune to fire is "... immune: no damage" |
| port | With two holding spells on one target (Wall of Bones, Frozen Doom, Web of Starlight), the first to end frees it | It stays held until the last ends |
| port | Items priced above 65,535 gold cost almost nothing (Boots of Speed at Tamberlain: as little as 2,847) | They cost 65,535, the most a price holds |
| port | The Acid Flask's description promises continuous damage; it lowers Protection instead | The description says what it does |
| port | A hit on a target immune to the weapon reads as a dodge | "... is immune: no damage" |
| port | Experience above 16,777,215 wraps around when saved and lowers the level | It stops there, so a save keeps it |
| port | Trahern's Sword can be sold before you return it, and then his quest can't finish | Shops won't take it |
| port | The desert party of Skeleton Archers and Wights south of the desert gate is often a single Skeleton, and beating it removes the real party for good | The whole party is always there |
| port | Some monster parties never field their last enemy (a Bandit Boss never joins his bandits; one of two Human Bandits never comes) | Every enemy listed is there |
| port | Heal With Herbs (and restoring a stat with a herb) uses up the herb even when the healer is too tired to try | The herb is kept when the healer can't try |
| port | With no gold at all, the traders' spice on the forest road and the sailor's legend in Port Saiid (1 gold each) come free | With no gold they say no |
| port | A trap's message shows the rolled damage even when the "never below 1 Endurance" rule took less | It shows what was taken |
| port | A potion drunk on the map (Strength, Dexterity, Defence, Clarity, Charisma, Stealth) is lost by saving and loading | A save keeps it, with its time left |
| port | A save made in a storm or in fog loads with a calm wind, so ranged attacks lose the weather's penalty | A save keeps the wind |
| port | Loading a save reorders each character's spell list | The list keeps the order you learned the spells in |
| port | Merging with the Shadow gives Alaron +5 protection that is gone after the next load | A load keeps it |
| port | A companion who leaves while a Strength or Dexterity Potion is on him comes back with its +10 for good (until a load) | His potions end as he leaves |
| port | Using a disarmed trapped door crashes the game | Doors work through every path |
| port | Climbing the ladder to the third floor of the Chaos Isle tower stops the game (the camera ends up inside Alaron) | The camera goes behind him |
| port | Four doors leave the camera inside a wall, a pillar or a house when you come through, so Alaron can't be seen: the two doors out of the farmhouse near Talewok, the weapon trainer's door in Ugarit and the Apprentice's Quarters door in Jundar's school | Alaron arrives where the camera can see him |
| port | Some enemies start a battle past the edge of the battle grid and stand still the whole battle (eleven battlefields; on one, terrain 18, nobody can move) | The grid covers the whole battlefield: everyone can move |
| port | A rare crash as a battle ends ("FreePlayer: Invalid Free") | Fixed |
| port | A battle freezes for good after a hold spell (a Gorgon's Frozen Doom, Web of Starlight) lands on Alaron | The battle goes on; a lone Alaron held loses the battle, as the game intends |
| port | A battle that ends while someone is still held by a spell can crash as it closes | Fixed |
| port | Big monsters (Dracoverns, Manticores, Sand Worms) start a battle standing inside each other | Each starts on the nearest free spot |
| port | Casting Escape freezes the battle for good | The caster leaves the battle and it goes on without them (a party with nobody left is beaten, as the game intends) |
| port | Wraith Touch stops the game when its spell hits | The spell plays and hits |
| port | Detect Moon Phase or Detect Sun Phase cast in a battle stops the game | They cast; the phase shows on the sundial only on the map, as before |
| port | Talking to a shopkeeper or townsperson before the story has reached them can crash the game (their talk ends before it starts) | Nothing happens, as the game intends |
| port | Stepping on an unwritten scene in Erromon (an empty spot in the town's north) stops the game | The spot does nothing |
| port | Putting a library book back ("Return this Book") can crash the game | Fixed |
| port | Baird's rhyming contest stops the game on two of its three answers ("No Free Cameras!") | The scene plays; a camera that has run its course makes room |
| port | A conversation answer is read after it was deleted (a crash on some PCs) | Fixed |
| port | The shop's value line overflows on large prices | It fits any price |
| port | Moving textures leak memory every time they load | Freed properly |
| port | Unequipping gear with a spell leaks memory every time | Freed properly |
| port | Swapping party members leaks a little memory | Freed properly |
| port | Some animations read random memory when loaded twice | Each loads cleanly |
| port | A song started with 1 or 2 Stamina takes the rest of its cost from Endurance, then stops at the round's end | A song needs its 3 Stamina to start |
| port | In battle Lay On Hands is only offered with 11 - Healer Stamina (10 at Healer 1), though it costs 3 | It is offered at 3, as in the Healer menu |
| port | A trap goes off when nobody has the Stamina to try disarming it, as if the try had failed | "Too tired to disarm the trap", and it stays |
| port | A locked chest or door, or a trap, stays shut when the best Thief or Mechanic is too tired, though another member could do it | The best one tries; if they're too tired, you pick another who can |
| port | Haggling stops when the best Merchant is too tired, though another member could haggle | The next best Merchant who can haggles instead |
| port | Pressing A to talk to Captain Amann, Edur, or Keelin in Terminor can crash the game; Godric's talk can play somewhere far away | The talk plays where they stand |
| port | Keelin's first talk, at Port Saiid's inn, stops for good if Dougal is in the party | It goes on, and she can join |
| port | Casting a spell on yourself in a battle's first turn can crash the game | Fixed |
| port | With two of the same ring or scroll equipped, taking one off can crash the game | Each has its own row in the list |
| port | Loading a save can crash the game when too many sounds play at once | The sounds there is no room for stay silent |
| port | You can get stuck for good in a corner of steep ground, running in place | You can walk out, or are put back on the last level ground you stood on |
| port | An Endurance spell that ends on a wounded member leaves extra maximum hit points until the next load; Exhaustion on someone with little Stamina raises their maximum to 90 | Both end where they began |
| port | Taking off one of two Rings of Healing stops the other one's healing too | The other goes on healing |
| port | Camping where the desert begins, on the way to Ugarit, can crash the game | You meet the desert's monsters there |
| port | The last flask of its kind does nothing when it hits: no flight, no burst, and the flask is gone | It bursts like any other |
| port | The sound and music volumes sink a little with every save | They stay where you set them |
| port | A new game begun after a Game Over shows the map rooms the last game had explored | A new game's maps start unexplored |
| port | Thief's hit bonus applies from any side (its description says from behind) | A fix you can turn on (Enhancements below) |
| port | The Ranger's harvest skill does nothing | A fix you can turn on (Enhancements below) |
| port | No autosave: a crash loses everything since your last save | Autosaves (Saving below) |

These don't happen on PC, because they came from the N64's 4 MB of memory or its controller: **B03** the Giant Rat battle crash, **B04** the freeze on first entering the bog, **B05** random lock-ups, **Q07** saves only working from controller 1.

## Enhancements

Twenty-three settings change how the game plays or what it shows; each starts at ORIGINAL, and each game keeps its own choices.

- **Before a new game:** after you name the hero, three pages set what the new game starts with: BATTLE, RULES and HELPERS (C-left / C-right flips between them). Press A on BEGIN, which is on every page, or Start, to begin. Your choices are remembered for the next new game.
- **During a game:** the pause menu's Options, the same three pages (BATTLE / RULES / HELPERS: THIS GAME). Changes apply to this game only and are stored in its saves, so two play styles never overwrite each other.
- **All at once:** on any of the three pages, C-up (or a click on the line above the help) sets every setting there to ORIGINAL, then everything on (POTION PRICES at FAIR), then back to your own choices.
- **Loading a save** brings back that game's own choices. Saves made before this feature take your new-game choices.

| Setting | Choices (first = default) | What the other choices do |
| --- | --- | --- |
| POTION PRICES | ORIGINAL, GENEROUS, FAIR, STRICT | Shipped, a potion sells for far more than its ingredients cost. The others cap it at 2x, 1x or 0.5x the ingredients |
| REVIVAL | ORIGINAL, AFTER BATTLE | Shipped, a fallen member is gone for good (the revival was cut). AFTER BATTLE: they get up with 1 HP once the battle is won |
| IF ALARON FALLS | ORIGINAL, FIGHT ON | Shipped, the game ends. FIGHT ON: the others fight on and he gets up with 1 HP if they win (not in the goblin ambush or against the Shadow) |
| SAPPHIRE GEM | ORIGINAL, LIFE CRYSTAL | Shipped, the gem does nothing. LIFE CRYSTAL: a gem in the pack breaks to save a member from a fatal blow, once each per battle |
| ENEMY TURNS | ORIGINAL, FAST, FASTER | Enemies' turns and the pauses between turns at 1.5x or 2x |
| BATTLE FADES | ORIGINAL, SHORT | The fades into and out of battle at 3x |
| CUTSCENE SPEED | ORIGINAL, FAST, FASTER | A scene's camera pans, gestures and walks at 1.5x or 2x; reading time unchanged |
| ONE-WAY WARNING | ORIGINAL, WARN | Asks before Shamsuk's Tower and the voyages from Port Saiid, places you can't come back from, and before the last battle, which ends the story |
| PRICE DETAILS | ORIGINAL, SHOWN | A line under a shop's price says what your Merchant skill did (or that you're too tired to haggle) |
| SKILL DETAILS | ORIGINAL, WITH NUMBERS | Each skill's description shows what it actually does, with the numbers |
| THIEF HIT BONUS | ORIGINAL, FROM BEHIND | A bug fix: the bonus applies only when striking from behind, as its description says |
| RANGER HARVEST | ORIGINAL, SCALED | A bug fix: the skill increases what you harvest (shipped, it changes nothing) |
| SPELL DETAILS | ORIGINAL, WITH NUMBERS | Battle messages show the rolls: why a spell failed or was resisted, and how strong it landed |
| BATTLE INFO | ORIGINAL, SHOWN | Stamina shown as a pale green slice of each battle health bar, and marked on the party page's rope (HP to the mark's left, Stamina to its right; Stamina is part of your hit points, and damage takes it first; with the redrawn art the mark is an iron ring, broken when no Stamina is left); the battle menu shows what each spell, Lay On Hands, Heal With Herbs and Perform costs, and a choice you can't pay now is dimmed and refused instead of failing after you aim it; a heal or a song in battle says "(-3 Stamina)" |
| STAMINA COSTS | ORIGINAL, SHOWN | Outside battle, every Stamina cost shown as "-N Stamina": haggling when a shop opens (a note at the top of the screen, as "Rheda haggled: -14 Stamina"), picking a lock, disarming a trap (the menu names who would try), the Healer menu and armour crafting; "needs N Stamina" when too tired. Whatever this is set to, the descriptions of the seven skills that cost Stamina say so, and the Stamina stat's says what spends it |
| MOVEMENT EDGE | ORIGINAL, DENSE, RING | More markers around a fighter's movement area, or a line at its true edge |
| QUEST GUIDE | ORIGINAL, NEXT STEP, + COMPASS, + MAPS | For when you're lost: what to do next, from the story so far, without spoilers. The journal lists the next step and side things you can do, in the journal's ink, each marked with a diamond and "Main:" in gold or "Side:" in blue; a line at the bottom of the screen shows it when it changes, and on D-pad Up. + COMPASS also puts a gold mark on the compass toward the next step, or toward the door that leads there (indoors, a gold dot on the corner map instead); + MAPS adds gold and blue marks on the world map |
| GEAR COMPARE | ORIGINAL, SHOWN | An item's details (hold C-down on it, in the party menu or a shop) compare it with what the chosen member wears: his numbers now and (with it), green if better, red if worse; whether he can equip it, or why not ("Needs STR 18", "No Shield skill"); who else in the party can. Shipped, only armour and shields showed two such lines |
| CART TRAVEL | ORIGINAL, ON | A carter and his cart stand by the road into each town you have reached (Gwernia's, the home town's, from the start): Gwernia, Erromon, Talewok, Port Saiid, Terminor and Ugarit. Talk to him to ride to another of them: 10 gold for each map cell of the way, 5 percent less for each point of the party's best Merchant skill (at most 30 percent, as in shops; PRICE DETAILS shows it), and an hour of the day for each 4 cells; potions and spells wear off over those hours, as they would on foot (the first time you ask a carter with one running, a message says so). A town you can't afford is grey. Turned on, the carts appear when you next enter a town's cell; turned off, they go at once |
| BATTLE TEXT | ORIGINAL, DESCRIBED, WITH NUMBERS | An attack's result line says why it missed (a dodge, a parry, a shield, a near miss, a wild swing; for arrows and thrown weapons the dark, the weather, a moving target or the range) or what the hit did (a critical, a blow from behind, immune, a big resistance or weakness, armor that took most of it, the weapon's enchantment, or a light, solid or heavy hit), worded for the weapon, then "N damage." WITH NUMBERS adds the roll against the chance, as "(62 vs 48)"; the damage and the numbers each stay on one row of the box. The dice are the game's: the line only describes what they decided. A described line stays up until there has been time to read it (ENEMY TURNS' speed still applies). Enemies' attacks get the same lines |
| AIM INFO | ORIGINAL, NAME, FULL | While you choose whom an attack, a shot, a flask or a one-target spell is for, the battle's box says "Aiming at <name>: <how hurt>" (unhurt, hurt, badly hurt, near death) instead of "<name> begins action"; FULL adds its hit points and, for a weapon or a flask, your chance to hit (the same number the attack then rolls against). Aiming an area spell, the box lists who the marker would hit, your own side marked. It follows the pad and the mouse alike; leaving the choice puts the box's own line back |
| TURN ORDER | ORIGINAL, PORTRAITS | The coming turns as the fighters' portraits along the top of the battle screen, in place of the portraits at the sides: the one acting now leftmost and a little bigger, each on a ragged rim in its side's colour (your party blue, enemies red) with its health bar (and, with BATTLE INFO, its stamina) at its right. When a turn ends the row slides left. At least five show: past the round's last turn comes the next round's order, drawn ahead of time, so a fighter who acts at the end of one round and the start of the next shows both turns. When the battle is won or lost the row closes. The order is the game's own; the row only shows it |

DRAW DISTANCE is the twenty-third, and is set for all games (see Picture and sound). Holding Start for a second and a half skips a conversation to its next question; it has no setting, since it changes nothing unless you hold the button.

**HUNT** stands under CAMP on the calendar page (JOURNAL is a line lower). It has no setting either: CAMP is as shipped, so nothing changes unless you pick HUNT. Hunting is camping that goes looking for a fight: always a battle with the creatures of the land (the same ones a camp ambush brings, by the land and the party's level, or a second group of the same strength the game had in its data but never used), met face to face rather than in your sleep, so the party isn't caught at a disadvantage and can flee. Win, and the camp goes on with its rest; flee, and there is no rest. It works where the party can camp, once the camp ambushes have begun (two companions chosen at Gwernia).

## Saving

You get 16 save slots instead of 4, autosaves that never touch your own saves, and a backup of every save file.

- **16 save slots.** The Controller Pak is a file next to the game (`saves/controller-pak-1.mpk`) with room for 16 saves. The Save page shows how many are free ("Create New Save: 12 of 16 free"), and "More Files" arrows page through them. An older or emulator pak is enlarged the first time it opens, and the original file is kept as `.bak`.
- **A backup on every write.** The previous pak is kept as `controller-pak-1.mpk.bak`. If the pak is missing or damaged at start-up, the backup is used, and a damaged file is kept as `.bad` for a bug report. To start with no saves at all, delete both files.
- **Autosaves.** After every battle, through every door, and at least every 10 minutes of play, the game saves to its own file, `saves/autosave-pak.mpk`. It keeps the last 5. They are never written into your own saves, so a bad autosave can't cost you a game. Load them from **Autosaves**, on the title screen after Load Game and in the pause menu after Save Game, newest first. AUTOSAVING shows in the top-right corner while it saves. It never saves mid-battle or mid-conversation, which the game can't do either. There is no setting: if you don't want them, don't load them.
- **Before the last battle.** The autosave made in the castle courtyard, just before the last battle, is also kept apart from the five, until a party stands there again. The castle gate is open, so you can travel on and come back later. The Autosaves page lists it last.
- **A sharp picture of each save.** The Load and Save pages show the whole screen as it was when you saved, sharp, instead of the N64's tiny blurred picture of its middle. The pictures are kept in `saves/pictures/`; the save files themselves are unchanged, and saves made before this version show their old picture.
- **Each game keeps its own settings**, as in Enhancements above.
- **Continue** starts the title's menu when you have a save: it loads your newest save, yours or an autosave. Saves made with this version record when they were made; older saves count as older than those.
- **Quit Game** ends the title's start menu and the pause menu (on the map and in battle). It asks first; in a game it reminds you that anything since your last save is lost.

## Picture and sound

The game draws at your screen's resolution and at 60 frames a second, filling the screen: the scene is wider, not stretched, and the HUD (portraits, sundial, compass, minimap, battle radar) sits at the screen's edges. The battle's message box puts its portrait and text at the left edge, as a conversation's does, and its text uses the extra width: a long message takes two lines where it took three. It starts full screen; **Alt+Enter** switches between full screen and a window (remembered). The settings below are for all games, under Options on the title screen or in the pause menu.

| Setting | Choices (first = default) | What it does |
| --- | --- | --- |
| 2D FILTER | UPSCALED, CRISP, SMOOTH | How menus, text and icons are drawn. UPSCALED (the default) enlarges each picture 4 times with a filter that keeps edges clean; CRISP shows the N64's pixels as blocks; SMOOTH blends them as the N64 did. A picture's first enlarging happens in the background, so a menu opens without a pause (it may look soft for a frame) |
| DRAW DISTANCE | ORIGINAL, FAR, FARTHER | Shipped, trees and scenery appear only 20 to 50 steps away. FAR draws them twice as far, with more of the land around you; FARTHER three times |
| MASTER, MUSIC, SFX, AMBIENCE | volume sliders | Four sliders where the N64 had two. Background sounds (water, wind) now have their own, and the double volume cut on sound effects is fixed (50% gave 25%) |

The thin sky-coloured lines along ground edges and cliffs (Q29) are gone in every setting.

**The redrawn art** is one file, `mods/00_Ship_Of_Amann_Art.o2r`: the main font, the page titles, the party page, the item, skill, spell and school icons drawn so far, the scroll arrows, the HitPoints rope with a red potion at its HP end, a green one at its Stamina end and an iron ring where they meet (across the battle's health bars too), the quest guide's crown and scroll, the calendar page and the title card. Pictures not redrawn yet are the N64's. Your own mods load after it, so theirs win; without the file every picture is the N64's.

**The splash screens** at the start can be skipped: a click, A, B or Start goes to the title.

The damage and healing numbers in battle are drawn in front of the fighters, so a model no longer cuts part of a number off (Q52).

A menu over the world (the pause menu, a shop, a trainer, a battle's pause) shows the scene behind it without the HUD: the sundial, portraits and compass no longer peek out around the scroll (Q62). After a battle the TRAIN and TREASURE pages have the battlefield, dimmed, at the window's sides instead of black bars; the middle stays black as on the N64 (Q64).

## Controls

Keyboard, mouse and any modern controller work out of the box (a note at the bottom of the screen says when one connects or disconnects). Every button can be rebound under Options, group Controls, and DEFAULTS puts them back.

| N64 button | Keyboard | Xbox-style controller |
| --- | --- | --- |
| Control stick | W A S D | Left stick |
| D-pad (moves through menus) | Arrow keys | D-pad |
| A | X, or a left click (in a menu: on the entry) | A |
| B | C | B |
| Start | Space | Start |
| Z | Z | Left trigger |
| L / R (page through menus) | Q / E | LB / RB |
| C buttons | I J K L, or right click for C-down | Right stick in menus (in battle: press the stick in and push); Y = C-up, X = C-down |
| Sprint (new) | Shift | Left stick click |

- **The camera** turns with the mouse or the right stick while you walk, and pulls in at walls. The N64 had no way to turn it. Conversations keep the developers' camera shots.
- **Indoors the camera stays yours.** Houses, shops and dungeons had fixed camera angles that took the camera over as you walked from one part of a room to the next (the N64 pad had no camera stick, so the room chose the view); they fought the right stick and the mouse, and each cut changed which way "forward" walked. While you walk they no longer take over: the camera follows you as it does outdoors, and stays inside the room (in a small one it comes in close and rises to look down over your head rather than pass through a wall, easing in and out as you turn). For the first second after a door they still place the camera, and conversations and scenes keep their shots.
- **The controls panel:** press **View** on the pad or **Tab** on the keyboard on any screen (the map, a battle, the menus, a shop, a conversation, the title) to see that screen's controls, with your own bindings, named for the pad or the keyboard (whichever you used last). The same button or B closes it.
- **Aiming a bow, a thrown weapon or a flask:** the stick or the D-pad (left, right) step from target to target, as when choosing an attack or a spell (the N64 moved a free marker with the stick).
- **The right stick in battle** turns the camera. To use it as the C buttons there (C-down the spells and skills, C-up the items), press the stick in and push it; Y and X stay C-up and C-down.
- **The mouse in menus:** whenever a menu is open (the title, the pause menu, the options, shops, trainers, crafting, the save list, question boxes, a battle's spell, item and skill menus, a conversation's answers) the pointer shows: point at an entry to highlight it, click it to choose it, roll the wheel to move through the list; a click on empty space does nothing. In a battle's spell and item menus, letting go picks the highlighted entry, and a left click picks it at once. The pointer comes back in the middle of the screen (in those menus, beside the highlighted entry) and stays inside the window during battles and conversations. Walking, during a conversation and in battle outside its menus the pointer hides and a click is A as before; it also hides while you play with a controller, and comes back when you move the mouse or the controller is turned off. Options, Controls, **MOUSE IN MENUS** decides whether the pointer stays in menus while you play with a controller (off: it hides until the mouse moves); with the mouse and keyboard it always works.
- **More of the game with the mouse:** the party pages' lists (items, spells, skills, stats), a shop's and a trainer's lists (a click on the other side of a shop goes there), the party page's portraits (a click goes straight to that member), its equipment figure (point at a slot to find the item in the list, click to take it off), the list's title (the next list), the page arrows (they light up), the calendar's CAMP, HUNT and JOURNAL, the name entry's keys (point at a letter, click to type it); drag a volume slider; in battle click an enemy to aim a spell or a shot at it, and click it again to confirm (the camera holds still while you aim; a sword or other close attack picks its target with the keys or the stick, and a click strikes), or point at the ground to place an area spell.
- **OLD CONTROLLERS** (Options, Controls; off by default): turn it on if an old or generic USB pad, or an N64-to-USB adapter, isn't recognised (it starts Windows' old DirectInput controller support; takes a restart). The game then knows the buttons of 874 older controllers, from the community's list, `gamecontrollerdb.txt` next to the game. Off, connecting or turning off a controller no longer makes the game stand still for a quarter of a second while every input device is scanned.
- **BUTTON ICONS** (Options, Controls; ORIGINAL by default): YOURS shows, wherever the game's text has an N64 button icon ("DETAILS" with the yellow C-down triangle), the button you press for it instead: the pad's (X, LT, MENU...) when you last used a pad or one has just been connected, or the key bound to it when you last used the keyboard. Simple letters for now, in the space of the original icon; proper icons will come with the UI repaint.
- **INVENTORY** (Options, Controls; SECTIONS by default): the party page's inventory has tabs over its title (with the C-up button's icon), ALL, WEAPONS, ARMOR (and shields, helmets, cloaks, gloves, belts, boots, rings, amulets), ITEMS (potions, scrolls, wands, herbs and the other materials) and KEY (keys, letters, maps). C-up (or a click on a tab) shows the next; Left and Right still go to the spells, skills and stats. Every list is grouped in that order, and a shop's sell list leaves out the key items it won't buy (a map it buys stays). ORIGINAL keeps the N64's single list.
- **Trainers say why:** a lesson you can't buy says so on the cost lines ("Can't learn this", "Can't train you further", "Already mastered", or for spells what's missing) instead of "XP Cost: 0", and the trainer's lessons you can't buy are faded.
- **Shop and lessons in one visit:** leaving the shop of someone who also trains (Becan) asks whether to train with them, and leaving their lessons asks whether to shop, so you don't have to talk to them again.
- **A way out of an offer:** when someone's only questions lead to a shop or a lesson, a last answer, "Nothing for now.", ends the talk.
- **Message boxes** close with a click anywhere.
- **Skills in sections:** with INVENTORY on SECTIONS, the skills list (the party page, a trainer's, after a battle) has tabs too: ALL, COMBAT (the weapons, the shield, Warrior) and OTHER; Y shows the next, and a trainer's list follows yours.
- **Sections in a shop:** with INVENTORY on SECTIONS, a shop's list has the same tabs (ALL, WEAPONS, ARMOR, ITEMS) at the bottom of its panel; Y (C-up) shows the next. Appraise is then Z on the shop's side ("Appraise (Z)" under the party's list says so). Your side goes by who has it: a tab per party member, then PACK (what nobody wears, the things you can sell); Y there shows the next.
- **Equipping in a shop:** buy gear the member shown at the top can wear and the shop asks whether to equip it now; or press Z on gear in your pack to put it on that member ("Equip (Z)" shows under your list when it can). What comes off goes into your pack, ready to sell. The N64 had no way to equip in a shop.
- **Party members in a shop:** C-left and C-right (the right stick, or J and L), or a click on a portrait, show another member while you shop, as on the party page; with GEAR COMPARE an item's details then compare it with that member's gear. The N64 kept you on one member in a shop.
- **Item details with the mouse:** a right click opens an item's details and they stay open; a second right click or B closes them (on the pad or keyboard, hold C-down / K as before).
- **Menus easier to read:** the chosen line on the options pages, shops, trainers, the save list and the other parchment menus pulses to a stronger colour instead of fading out, and every question box (a shop's, a trainer's, the loot left behind, Quit Game) has a dark fill so the page behind doesn't show through; the Quit Game boxes are centred. On the pause scroll the options pages are written in the same dark brown as its other lists (the game's red was hard to read on the parchment's darker patches), and their page arrows in a dark purple.
- **RUN SPEED** (Options, Controls; FASTER by default): Alaron runs half as fast again as on the N64, indoors and out, and the camera keeps up with him instead of trailing further behind. ORIGINAL runs at the game's own pace. Walking is unchanged.
- **SPRINT** (Options, Controls; on by default) gives a button that lengthens your stride: twice the game's pace, or 2.5 times when running with RUN SPEED on FASTER. Press it again to stop; a note at the top right says which (SPRINT ON / SPRINT OFF).
- **Skipping conversations:** hold Start for a second and a half and a conversation runs on to its next question or its end. A bar fills while you hold, and letting go early cancels it.

## When something goes wrong: reports

Every crash, every freeze and every F11 press writes a report folder next to the game. Sending that folder is the most useful bug report you can make: zip it and send it to **jeremymarkwilcox@gmail.com** or on Discord to **jerichoblack**.

| What happened | Where the report goes | What you see |
| --- | --- | --- |
| The game crashes | `crashes/<date-time>/` | The game steps aside and a box says where the report is and who to send it to; OK opens the folder |
| The game freezes for 10 seconds | `crashes/<date-time>/` (a "freeze report") | A box saying where the report is. Close the game or wait: if it comes back, it carries on |
| You press F11 while playing | `reports/<date-time>/`, with a screenshot, the story flags set at that moment (`flags.txt`) and, when you are walking on a map, a save of that moment (`save.sav`) | A note at the top of the screen for 10 seconds: the folder's name and who to send it to. The game carries on; the reports folder opens when you quit |

Each folder holds `report.txt` (what happened, where you were on the map, your party and their stats, your settings, the code's stack at that moment and the last lines of the log), plus a copy of the full log and your settings file. An F11 report's `save.sav` lets whoever reads the report stand where you stood (`ship-of-amann --load-save <the path of save.sav>`, on a throwaway save file: your own saves aren't touched). After F11 a box asks what happened: a type (Bug, Feel, UI, Art, Text, Idea), how bad (1 polish, 2 a player would complain, 3 blocks play) and a line of words; Enter adds it to the report, Escape skips. F11 is the way to name a spot: a hole in the floor, a wall you walk through, a floating object. Press it standing right there. F12 takes a plain screenshot into `screens/`.

**Mods:** `.o2r` files dropped in the `mods` folder (made the first time the game runs) replace the game's maps, models or pictures. They load in order of their file names, or in the order `mods/load-order.txt` gives (one file name a line); when two mods replace the same file, the later one wins. The game's log (`logs/ship-of-amann-port.txt`) lists each mod with its name, version, author and what it replaces, and any file two mods both replace. A mod made for another game (its `amann/mod.json` says which) is listed but not loaded.

**Checked and not bugs:** B15, B19 and B28 behave the same on the N64.

**Not found yet:** B12 (walking through walls) and B31 (a hole in the sky, a wall with a wrong texture). If you hit either, press F11 right there and send the `reports/` folder.
