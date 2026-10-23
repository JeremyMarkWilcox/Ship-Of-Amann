# lib/: small libraries

General-purpose helpers that the rest of the game uses but that have nothing
to do with Aidyn itself: string functions, sorting, checksums, decompression
and text unscrambling. Two of them (LZ01 and LZB) are well-known compression
libraries by Markus Oberhumer that the developers built into the game.

## The files

| File | What it does |
|---|---|
| `String.cpp` | the game's own `strcpy`, `strcmp`, `memset`... (it uses no C library); the `i` versions ignore upper/lower case |
| `Quicksort.cpp` | sorts any array with a compare function (inventories, shop lists, menus) |
| `CRC.cpp` | CRC-32 checksums for the save data (set and check a block's checksum) |
| `CRCTable.cpp` | builds and frees the 256-entry CRC-32 table |
| `LZ01.cpp` | miniLZO 1.06: LZO1X compression (the game only unpacks; the packer and self test are unused) |
| `LZB.cpp` | NRV2B decompression (from the UCL library); most of the game's art is packed with it |
| `StringDecrypt.cpp` | unscrambles text stored scrambled in the cartridge (rom strings, theatre texts) |
| `PureVirtual.cpp` | `__pure_virtual`, the C++ runtime's empty "pure virtual called" function |
| `globals/*.cpp` | global variables of these files that can't be built yet (`gQuicksortSeed`, the CRC table pointer) |

## Key headers

`include/lib/stringN64.h` (string functions, `CLEAR`), `quicksort.h` (the
`QSort()` macro), `CRC.h`, `decompress.h` (LZ01/LZB), `stringDecrypt.h`.

## Still parked

Built from the ROM's own bytes for now (see the maintainers' STUCK notes (not in this repository)):

- `StringDecrypt.cpp` `decrypt_sub_a`: the first two instructions in the other order.
