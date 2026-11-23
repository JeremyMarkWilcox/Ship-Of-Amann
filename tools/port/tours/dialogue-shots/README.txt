The dialogue tour's screenshot runs (sweep 5, step D, 2026-11-06): a Windows screenshot of each placed dialogue at its
first text box, region by region (dialogue-shots-<region>.txt, 19), and the retakes (dialogue-shots-again-<region>.txt,
16). The shots: dlg2-<dialogue>.png in the game's screenshots folder.

They are tours, not tests: their pressing-through lines fail now and then (the shot not taken is the finding), and on
Linux, which draws no frames, they always fail. So they live here, apart from tools/port/scripts, where every script
passes and is on check everything's list (moved 2026-11-23, the test audit: claude/SOA_TEST_AUDIT.md).

Windows: build\dev44\ship-of-amann.exe --script tools\port\tours\dialogue-shots\dialogue-shots-barrow.txt
