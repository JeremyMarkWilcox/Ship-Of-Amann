# tools/: the compiler (you supply it; nothing here is in git)

The build compiles with **GCC 2.95.2**, the game's compiler family, as a 32-bit x86 Linux build made by the
decompals project. It is free software (GPL), but it is not bundled here: download it yourself and let
`scripts/setup.sh` unpack and check it.

| What | Value |
|---|---|
| Release | decompals/old-gcc, GitHub release **0.17** |
| File | `gcc-2.95.2.tar.gz` (about 3.9 MB) |
| sha256 | `23da2192d39a6b829e8c5a26a1c8d211c4aa24849b71da088bc9a76e2e7ab781` |
| Goes to | `tools/gcc-2.95.2/` (the archive's files sit directly in it: `gcc`, `cc1`, `cc1plus`, `cpp`, `g++`) |
| Install | `bash scripts/setup.sh <rom> /path/to/gcc-2.95.2.tar.gz` (checks the sha256, unpacks, runs it once) |

The programs are static 32-bit x86 ELF files: they need an x86-64 Linux kernel with 32-bit support (WSL2
Ubuntu has it). They cannot read files on a Windows drive mounted in WSL (`/mnt/*`), which is why
`scripts/env.sh` mirrors such a checkout to the Linux side before building.

The assembler is not from this package: `scripts/modern-asn64.py` (our copy of RocketRet's modern-asn64,
Unlicense) drives the system's `mips-linux-gnu-as` (Ubuntu package `binutils-mips-linux-gnu`).

Optional: `tools/libgcc/{udivdi3,divdi3,umoddi3}.o`, the game's three 64-bit-division helpers built from
GCC's libgcc2.c with the original SN Systems toolchain. They are not provided (that toolchain is
proprietary); without them `build_rom.sh` keeps those three functions as the ROM's own code and the ROM is
still identical.

Everything else `env.sh` can point at (`AIDYN_TOOLS`) is documented at the top of `scripts/env.sh`.
