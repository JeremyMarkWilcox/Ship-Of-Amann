// =============================================================================
// Library: the cipher for the game's text strings
//
// Some text in the cartridge (the rom strings, the theatre texts) is stored
// scrambled. A 16-byte key is made from a fixed key and two numbers
// (decrypt_func_a), then each byte of the text is mixed with three key bytes,
// and the key changes as it goes (decrypt_func_b undoes the scrambling,
// decrypt_ofunc_2 does it, unused).
//
// Used by: RomString::Load (game/RomStrings), the theatre menu.
//
// ROM: 0xCC260-0xCC6F0 (Rev 1); yaml name "other/stringDecrypt"
// Data: the fixed key (0x800D69A0).
// BUILD: other/stringDecrypt cc260
// All 7 functions match.
// =============================================================================

#include "typedefs.h"
#include "lib/stringDecrypt.h"

// The fixed key, stored with every byte xored with 0x7F
struct DecryptKey {
    u8 bytes[16];
};
static const DecryptKey sStringKey = {
    {0x5F, 0x35, 0x3A, 0x2C, 0x2A, 0x2C, 0x5F, 0x36, 0x2C, 0x5F, 0x33, 0x30, 0x2D, 0x3B, 0x5E, 0x7F}};

// The first number mixed into the key.
u8 decrypt_sub_a(u8 a, u32 b) {
    u16 value = b;   // written this way to match the original: the caller's number is 16 bits
    u8 hi = value >> 8;
    u8 sum = hi + a;
    return sum ^ 0x80;
}

// The second number mixed into the key.
u8 decrypt_sub_b(u8 a, u32 b) {
    u8 lo = b;
    u8 diff = lo - a;
    return diff ^ 2;
}

// Mix the two numbers into the key.
void decrypt_func_a(u8* key, u8 a, u16 b) {
    u8 x = decrypt_sub_a(a, b);
    u8 y = decrypt_sub_b(a, b);
    for (s16 i = 0; i < 16; i++) {
        switch (i % 2) {
            case 0:
                key[i] = y ^ (x + key[i]);
                break;
            case 1:
                key[i] = x ^ (key[i] - y);
                break;
        }
    }
}

// (unused) Scramble `length` bytes with the key.
void decrypt_ofunc_2(u8* data, u8* key, s16 length) {
    s16 i = 0;
    while (length-- != 0) {
        *data += key[i % 16];
        *data -= key[(i + 1) % 16];
        *data ^= key[(i + 2) % 16];
        key[(i + 1) % 16] ^= *data;
        key[(i + 2) % 16] ^= i;
        data++;
        i++;
    }
}

// Unscramble `length` bytes with the key.
void decrypt_func_b(u8* data, u8* key, s16 length) {
    s16 i = 0;
    while (length-- != 0) {
        u8 c = *data;
        *data ^= key[(i + 2) % 16];
        *data += key[(i + 1) % 16];
        *data -= key[i % 16];
        key[(i + 1) % 16] ^= c;
        key[(i + 2) % 16] ^= i;
        data++;
        i++;
    }
}

// (unused) Scramble a text of `length` bytes.
u8* Ofunc_decrypt(u8* text, u8 a, u16 b, s16 length) {
    DecryptKey key = sStringKey;
    STACK_PAD(key);
    for (u8 i = 0; i < 16; i++) key.bytes[i] ^= 0x7F;
    decrypt_func_a(key.bytes, a, b);
    decrypt_ofunc_2(text, key.bytes, length);
    return text;
}

// Unscramble a text of `length` bytes in place, with the key made from a and b.
char* decrypt_string(char* text, u8 a, u16 b, s16 length) {
    DecryptKey key = sStringKey;
    STACK_PAD(key);
    for (u8 i = 0; i < 16; i++) key.bytes[i] ^= 0x7F;
    decrypt_func_a(key.bytes, a, b);
    decrypt_func_b((u8*)text, key.bytes, length);
    return text;
}
