# Put a "#nop" between a float compare (c.*) and its branch (bc1f/bc1t) when a label sits
# between them. SN's assembler always has a nop there (the branch must not come straight
# after the compare); GCC 2.95.2 only writes the "#nop" hint when no label is in between,
# which happens when two checks share one branch (appState_1 in game.cpp).
# (Tested: game.cpp 6/6, and no other finished file's .s changes).
# Usage: python3 fix_fpu_nop.py file.s   (edits the file)
import re
import sys

lines = open(sys.argv[1]).read().split('\n')
out = []
last = None   # mnemonic of the last real instruction
for line in lines:
    words = line.split()
    if line.startswith('\t') and words and not words[0].startswith(('.', '#')):
        if (words[0] in ('bc1f', 'bc1t', 'bc1fl', 'bc1tl') and last and last.startswith('c.')
                and out and not out[-1].strip().startswith('#nop')):
            # is there a label between the compare and this branch?
            j = len(out) - 1
            label = False
            while j >= 0 and (out[j].strip().startswith('.set') or re.match(r'^[.$\w]+:', out[j])):
                if re.match(r'^[.$\w]+:', out[j]):
                    label = True
                j -= 1
            if label:
                out.append('\t#nop')
        last = words[0]
    out.append(line)
open(sys.argv[1], 'w').write('\n'.join(out))
