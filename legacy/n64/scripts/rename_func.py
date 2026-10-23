# Give a function with an address name (FUN_8006193c, Ofunc_8009f4e0, ...) a real name, everywhere at once.
# usage (Windows python or WSL, from the checkout's top folder):
#   WHO=<your name> python3 scripts/rename_func.py FUN_8006193c ChooseTarget [OLD NEW ...]
# What it does, for each OLD NEW pair:
#   - replaces OLD with NEW in src/ and include/: definition, header, every C++ caller, and the mangled
#     form in PARKED / INCLUDE_ROM lines (FUN_8009f060__FP9SceneData... -> NEW__FP9SceneData...).
#     src_pseudo/ (blackgamma7's, not built) is left alone.
#   - refuses if NEW is already used anywhere there (two functions must never share a name)
#   - adds "OLD NEW <who>" to build/renames_pending.txt (or $RENAMES_FILE). scripts/apply_renames.py puts NEW into
#     symbol_addrs.rev1.txt (protected file) at the function's Rev 1 address, read from the built objects.
#     (The address inside a FUN_ name comes from another build of the game; it is NOT the Rev 1 address.)
#     Until then the build is fine anyway: our objects connect to the rest of the ROM by address, not by
#     name (scripts/objsyms.py).
# Only rename when the code shows what the function does. It's a pure rename: eg291_all must still say
# RESULT: OK and build_rom IDENTICAL. Callers in other helpers' files change too, so post the list in
# requests.md first (like a header field rename).
import os, re, sys

ROOTS = ['src', 'include']
PENDING = os.environ.get('RENAMES_FILE', os.path.join('build', 'renames_pending.txt'))
WHO = os.environ.get('WHO', '?')

def sources():
    for top in ROOTS:
        for d, _, fs in os.walk(top):
            for f in fs:
                if f.endswith(('.cpp', '.c', '.h', '.inc')):
                    yield os.path.join(d, f)

def read(p):
    return open(p, encoding='utf-8', errors='surrogateescape', newline='').read()

def word(name):
    # the name itself, or the start of its mangled form (name__F..., name__13Class)
    return re.compile(r'\b' + re.escape(name) + r'(?=__|\b)')

args = sys.argv[1:]
if not args or len(args) % 2:
    sys.exit('usage: rename_func.py OLD NEW [OLD NEW ...]')
texts = {p: read(p) for p in sources()}
for old, new in zip(args[0::2], args[1::2]):
    if not re.fullmatch(r'[A-Za-z_]\w*', new):
        sys.exit(f'{new}: not a valid C++ name')
    used = [p for p, t in texts.items() if word(new).search(t)]
    if used:
        sys.exit(f'{new} is already used in {used[0]} (and {len(used) - 1} more): pick another name')
    changed = 0
    for p, t in texts.items():
        t2, n = word(old).subn(new, t)
        if n:
            texts[p] = t2
            changed += 1
            open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(t2)
    if not changed:
        sys.exit(f'{old}: not found in src/ or include/')
    os.makedirs(os.path.dirname(PENDING), exist_ok=True)
    with open(PENDING, 'a', encoding='utf-8') as f:
        f.write(f'{old} {new} {WHO}\n')
    print(f'{old} -> {new}: {changed} files')
