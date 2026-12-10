# lib/: small libraries

General-purpose helpers that the rest of the game uses but that have nothing
to do with Aidyn itself: string functions, sorting, checksums, decompression
and text unscrambling. Two of them (LZ01 and LZB) unpack the cartridge's data:
MIT-licensed code (see THIRD_PARTY.md) for the formats the game packs it in.

## The files

| File | What it does |
|---|---|
| `String.cpp` | the game's own `strcpy`, `strcmp`, `memset`... (it uses no C library); the `i` versions ignore upper/lower case |
| `Quicksort.cpp` | sorts any array with a compare function (inventories, shop lists, menus) |
| `CRC.cpp` | CRC-32 checksums for the save data (set and check a block's checksum) |
| `CRCTable.cpp` | builds and frees the 256-entry CRC-32 table |
| `LZ01.cpp` | LZO1X decompression (from lzokay): the text tables and captions |
| `LZB.cpp` | NRV2B decompression (from RetDec); most of the game's art is packed with it |
| `StringDecrypt.cpp` | unscrambles text stored scrambled in the cartridge (rom strings, theatre texts) |
| `PureVirtual.cpp` | `__pure_virtual`, the C++ runtime's empty "pure virtual called" function |
| `globals/*.cpp` | global variables of these files that can't be built yet (`gQuicksortSeed`, the CRC table pointer) |

## Key headers

`include/lib/stringN64.h` (string functions, `CLEAR`), `quicksort.h` (the
`QSort()` macro), `CRC.h`, `decompress.h` (LZ01/LZB), `stringDecrypt.h`.

## Still parked

Built from the ROM's own bytes for now (see the maintainers' STUCK notes (not in this repository)):

- `StringDecrypt.cpp` `decrypt_sub_a`: the first two instructions in the other order.
