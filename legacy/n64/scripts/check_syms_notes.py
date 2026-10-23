# Check symbol_addrs.rev1.txt before splat reads it: in the comment after a symbol, splat takes every
# "word:" as a setting, and an unknown one (or a "::" in a note, e.g. "was Widget::unk3") stops it with
# "Too many ':'s". This finds such lines first and names them, so the build fails with a clear message.
# Lines that are only a comment (start with //) are fine: splat skips them.
# Usage: python3 check_syms_notes.py symbol_addrs.rev1.txt   (exit 1 and the bad lines if any)
import re, sys

# the settings splat knows (splat's symbol attribute names); we use rom, type, filename and size
KNOWN = {'rom', 'type', 'size', 'filename', 'segment', 'name_end', 'defined', 'extract', 'force_migration',
         'force_not_migration', 'allow_addend', 'dont_allow_addend', 'allow_duplicated', 'align', 'visibility'}
bad = []
for n, line in enumerate(open(sys.argv[1], encoding='utf-8', errors='replace'), 1):
    if line.lstrip().startswith('//') or not line.strip():
        continue
    # splat also needs exactly one ";" per symbol line ("Line must contain a single semi-colon")
    if line.count(';') != 1:
        bad.append(f'  line {n}: {line.count(";")} semicolons (splat needs exactly 1; write "," in a note): {line.strip()[:140]}')
        continue
    if '//' not in line:
        continue
    note = line.split('//', 1)[1]
    for word in re.findall(r'(\S*?):', note):
        if word not in KNOWN:
            bad.append(f'  line {n}: "{word}:" in the comment: {line.strip()[:140]}')
            break
if bad:
    print(f'symbol file lines splat would stop on ({len(bad)}); in a note write "." instead of ":" and "," instead of ";":')
    print('\n'.join(bad[:20]))
    sys.exit(1)
