# Print the finished source files for build_rom.sh / eg291_all.sh, from their "// BUILD:" lines:
#   // BUILD: <yaml file name> <ROM hex of the first function>
# Output: one "<yaml name>:<path under src/ without .cpp>:<rom hex>" per file, sorted by ROM start.
import os, re, sys
src = sys.argv[1]; out = []
for root, _, files in os.walk(src):
    for f in files:
        if not f.endswith('.cpp'): continue
        p = os.path.join(root, f)
        for l in open(p, encoding='utf-8'):
            m = re.match(r'//\s*BUILD:\s*(\S+)\s+([0-9a-fA-F]+)', l)
            if m:
                rel = os.path.relpath(p, src).replace(os.sep, '/')[:-4]
                out.append((int(m.group(2), 16), f'{m.group(1)}:{rel}:{m.group(2).lower()}'))
                break
print(' '.join(x for _, x in sorted(out)))
