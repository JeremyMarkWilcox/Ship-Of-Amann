# scripts/: setting up, building and checking

All scripts run in WSL/Linux from the checkout. Each file's first lines say more; `docs/BUILD.md` explains how
the build works, `README.md` how to set it up.

## Setup (once)
| Script | What it does |
|---|---|
| `setup.sh [<rom>] [<gcc-2.95.2.tar.gz>]` | checks the host tools, the ROM, the compiler, the Python packages and the submodule; makes the function list |
| `setup/check_rom.py <rom> [<dest>]` | is this the USA Rev 1 ROM? (size, byte order, game code, region, revision, CRCs, SHA-1/MD5); copies it as `.z64` |
| `setup/check_pkgs.py requirements.txt` | are the pinned Python packages installed? |
| `setup/make_funcs.sh` | the ROM's function list (`build/funcs.csv`) with spimdisasm; checks its checksum |

## The checks (what everyone runs)
| Script | What it does |
|---|---|
| `eg291.sh` | compile one file with GCC 2.95.2 and compare each function with the ROM (`F=<system>/<Name> START=<rom hex>`) |
| `eg291_all.sh` | the same for every finished file (`// BUILD:` line); last line `RESULT: OK`. Also prints `HEADERS:` |
| `build_rom.sh` | rebuild the whole ROM with our C++ in place of splat's asm; last line `IDENTICAL ROM`; result `build/rom.z64` |
| `header_check.sh` | every header in `include/` compiles on its own (included twice); last line `HEADERS: OK` |
| `rebuild_asm_only.sh` | rebuild the ROM from splat's asm alone, without our C++ (the first milestone) |
| `MODDED=1 build_rom.sh` | build a ROM from changed code (`docs/MODDING.md`): `mod_layout.py` keeps each file in its slot, `objsyms.py --layout` links by name, `n64crc.py --fix` repairs the header checksum |

## Inside the build (called by the checks)
| Script | What it does |
|---|---|
| `env.sh` | paths and settings (`AIDYN_*` variables, `aidyn.local.sh`); mirrors a checkout on `/mnt/*` to the Linux side |
| `compile_all.sh` | compiles the finished files several at once, and reuses the last results when nothing changed |
| `done_list.py` | lists the finished files from their `// BUILD:` lines |
| `modern-asn64.py` (+ `.LICENSE`), `fix_fpu_nop.py` | our SN-style assembler front end, and its float-compare nop fix |
| `patch_gbi.py`, `patch_gbi_extra.py` | make the build's copy of libultra's gbi.h give F3DEX2 commands, like the ROM |
| `fcmp.py` | compares an object with the ROM function by function, and checks each call goes to the right function |
| `parked_rom.py`, `parked_patch.py`, `attempt_rodata.py` | parked functions: use the ROM's own bytes (`include/include_rom.h`); none are parked now |
| `make_splat_syms.py` | the symbol file splat reads, made from `symbol_addrs.rev1.txt` (`decompiled_names.txt`: an old name list, empty now) |
| `fix_splat_asm.py` | small fixes to splat's asm so modern GNU tools give the original bytes |
| `objsyms.py`, `objrodata.py`, `syms_clash.py` | place our objects' code, constants and outside symbols at the ROM's addresses; stop on a clash |
| `fix_data_syms.py` | keeps data addresses in splat's symbol file in step with our objects |
| `mod_layout.py` | `write`: the identical build's layout (`build/layout.txt`: file slots, function and symbol addresses); `plan`: checks a MODDED build's objects against it |
| `n64crc.py` | the N64 header checksum: check it, or `--fix` it in a modified ROM (CIC-6102 and the other common boot codes) |

## Names and the symbol file
| Script | What it does |
|---|---|
| `rename_func.py` | give an address-named function (`FUN_...`) a real name everywhere at once (queues the symbol-file line in `build/renames_pending.txt`) |
| `apply_renames.py` | puts queued renames into `symbol_addrs.rev1.txt` with the address read from a built `rom.elf` |
| `sym_names.py` | after a build: symbol-file names that differ from our C++, and our functions and vtables with no line |
| `check_syms_notes.py` | finds symbol-file lines splat would stop on (a `word:` or `::` in a note, or not exactly one `;`) |

Not included here: the private project's experiment scripts for the ruled-out compilers (SN GCC 2.7.2/2.8.1,
EGCS 1.1.2; they need proprietary tools), the one-time v1.0-to-Rev-1 mapping scripts, the team's merge
scripts, the libgcc build (SN toolchain) and the optional ultralib step.
