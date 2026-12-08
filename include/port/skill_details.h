// PORT (stage N4, Q14): SKILL DETAILS. Code: src/port/skill_details.cpp.
//
// The skills popup (WidgetItemDetail(CharSkills*, type)) shows a line of the ROM's SkillDetails table (12 skills,
// 5 weapon classes, the shield): what a skill is for, never how much. With the row WITH NUMBERS the popup shows
// this file's text instead, written from the code (docs/SKILLS.md: the audit) with the numbers; a skill whose
// behaviour another row changes (THIEF HIT BONUS, RANGER HARVEST) says what the current setting does. The panel
// holds about twelve lines of the narrow font (25 characters each): a text stays under 280 characters.
#pragma once
// The text for SkillDetails line `line` (0-17), or NULL for the game's own (ORIGINAL, or a line we don't cover).
const char* Port_SkillDetailsText(int line);
// (U104) Always: the sentence added to the game's own description of a skill that costs Stamina (NULL for the others),
// and the text the popup shows: WITH NUMBERS' text, or the game's `original` with that sentence.
const char* Port_SkillStaminaNote(int line);
const char* Port_SkillDescription(int line, const char* original);
