# The skills: what the code does (N4 audit, 2026-10-30)

What each skill really does in the game's code, against what its in-game description says (the 18-line
"SkillDetails" string table shown by the skills popup, `WidgetItemDetail(CharSkills*, type)`). For the port's
SKILL DETAILS setting (Q14) and for the Reimagined redesign. Levels: base 0-10, modded up to 15 (potions, spells,
gear). "d100" is a 1-100 roll; "level" of a check is the game's ladder `gSkillCheck(margin)`: 1 below 26, 2 at
26-45, 3 at 46-61, 4 at 62-80, 5 at 81-95, then one more every 11 (up to 22).

Code: `src/gameclasses/Party.cpp` (the skill functions), `src/combat/CombatEntity.cpp` (combat), `src/world/Wander.cpp`
(stealth), `src/gameclasses/Entity.cpp` (the "can do it" checks). Dialogue skill checks (`CheckPartySkill`, command 25)
are used by 75 lines in all: 45 Diplomat, 26 Loremaster, 4 Troubadour, nothing else.

| Skill | What the description says | What the code does | True? |
|---|---|---|---|
| Alchemist | manufacture potions | Brewing: needs skill >= the recipe's Alchemist level (15 recipes); success INT x 3 + skill x 6 vs d100; the ingredients are used up either way | Yes (the odds and the recipe levels unsaid) |
| Diplomat | people friendlier, more information | Dialogue checks: best INT x 3 + the whole party's Diplomat x 10 + 50 vs d100, level by the margin; **the result is never below 2** (`Party::SkillCheck`), so the lines written for outcomes 0 and 1 never play (45 checks). Charisma potion +3 | Yes; the floor is hidden |
| Healer | lay on hands; herbs heal more | Lay on hands: skill x 2 + 5 HP for 3 Stamina (offered only with 11 - skill Stamina). Herbs: INT x 4 + skill x 11 vs d100, 4 HP per level, costs 5 - skill Stamina (min 1) and a herb even on failure. Restoring a drained stat with a herb: INT x 2 + skill x 5 vs d100, 2 points per level, 15 - skill Stamina | Yes (numbers unsaid) |
| Loremaster | find information in writings | Dialogue checks: best INT x 3 + the party's Loremaster x 6 vs d100 (fails at roll >= target: no +50 as Diplomat). Clarity potion +3. Flags `FLAG_SkillLoreA` mark the level reached (for scripts) | Yes |
| Mechanic | detect and disarm traps; make armour and shields | Disarm: the best Mechanic with 10 - skill Stamina, INT x 4 + skill x 10 vs d100, the level must reach the trap's; failure: the trap goes off. Armour crafting: needs skill >= the recipe's, (skill x 5 + INT + DEX) x 2 vs d100, 5 - skill Stamina | Yes ("detect" is the trap menu appearing: every trap is detected) |
| Merchant | better prices; appraise items | Prices: (shopkeeper's Merchant - the party's best) x 5 percent (floored at -30 by the port, K5), buying list x (1 + b), selling list x (1 - b) / 2; costs 15 - skill Stamina when the shop opens, else the shop's full markup. Appraise (C-up): INT + skill x 6 sets how close the price word gets | Yes |
| Ranger | more herbs, gems, spices harvested; camouflage the camp | Harvest: `HarvestSkill` = (INT + skill x 7) x d100 / 100 **clamped to 1.0**: with any INT above 10 it is 1.0 on nearly every roll, so the skill changes nothing (a plant gives its fixed amount). Camp: the ambush chance is the terrain's risk x (15 - skill) / 15 (skill 10: a third); if ambushed, INT x 3 + skill x 10 vs d100 for the outcome. Wandering monster counts: a good Ranger makes them exact (the random +-100/50/25% shrinks with the check's level) | **Half false: the harvest bonus is dead** |
| Stealth | sneak past monsters | While sneaking (Z) or standing still a monster's sight is x (1 - 0.8 x skill / 10): Stealth 10 cuts it to a fifth. Walking and running: no effect. Armour lowers it (its stealth figure), the Stealth spell adds level x 6, the potion +3. The dialogue check always fails (unused) | Yes |
| Thief | pick locks; hit and damage from behind; climb walls | Locks: the best Thief's skill must exceed the lock's level (locks 10+ never), 10 - skill Stamina. Secret doors: best INT x 3 + skill x 10 vs d100 against the door's difficulty. Combat: **+10 percent to hit per level on every melee attack, from any side** (`TheifBackstabMod`: the skill term is not multiplied by the backstab flag); damage +2 x skill only from behind. "Climb walls": no code reads the skill for it (dialogue checks don't use Thief) | **Suspect: the hit bonus ignores "from behind"**; climbing not found |
| Troubadour | play and sing: party better, enemies worse | Combat action Play Music: (skill x 5 + INT) x 2 percent to succeed, 3 Stamina; the song's level is the margin's ladder level (1-22); while it lasts the party's hit chances (melee, missile, thrown, spells) x (1.05 + level / 100) and the enemies' x (0.95 - level / 100); ends when the singer is hit or acts. Dialogue checks (4): skill + DEX x 3 vs d100 | Yes (the size unsaid) |
| Warrior | fighting and defences; critical hits | To hit +2 per level; protection + skill / 5; block + skill (+ shield DEF x shield skill); criticals: a roll of at most min(skill, chance / 5) hits again for extra margin (damage grows with the margin's level) | Yes |
| Wizard | cast spells better, harder spells, critical spells | Book spells are cast at min(the spell's level, Wizard skill); learning a scroll needs Wizard >= the spell's requirement; the cast chance is (INT x 4 + cast level x 6 + LV) x the moon / day factor (the skill counts through the cast level only); criticals as Warrior's with the Wizard skill | Yes |
| Hafted / Missile / Pole / Sword / Thrown | hit chances with that class | +6 to hit per level (melee, ranged and thrown alike); practice raises them (a chance per attack, more for beginners) | Yes |
| Shield | defences with a shield | Block + the shield's DEF x shield skill | Yes |

## Found on the way (not fixed; Jeremy's call)
1. **Thief's hit bonus** (+10 percent per level on every melee attack) ignores the "from behind" the description
   promises; only the damage bonus (+2 x skill) is backstab-only. Possibly a bug (`TheifBackstabMod(chance, backstab, 1,
   20)` adds `skill * 10` outside the `backstab` factor), possibly design. A Thief 5 hits 50 points more often.
2. **Ranger's harvest** is dead code in effect: `HarvestSkill` is clamped to 1.0 and `(INT + skill x 7) x d100 / 100`
   passes 1.0 on nearly every roll once INT is above 10; `get_loot_reagent` then gives the plant's fixed amount. The
   skill was meant to scale it.
3. **Eight dialogue skill checks are inverted** (`AlchemistCheck`, `HealerCheck`, `MechanicCheck`, `MerchantCheck`,
   `RangerCheck`, `ThiefCheck`, `WarriorCheck`, `WizardCheck` return `gSkillCheck(roll - target)`: a bad roll scores
   higher); harmless, since no dialogue uses them (only Diplomat, Loremaster and Troubadour are checked, and those
   are the right way round).
4. **Diplomat never fails**: `SkillCheck` returns at least 2 for Diplomat, so the 45 checks' lines for 0 and 1 are
   unreachable.
5. The "can do it" gates disagree with the costs: lay on hands is offered with 11 - skill Stamina but costs 3;
   Play Music is offered with 3 - skill but costs 3.
6. The Thief's "climb certain walls" has no code behind it that reads the skill.
