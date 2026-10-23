// Decrypting the game's text strings.
// Code: src/lib/StringDecrypt.cpp

#pragma once

#include "typedefs.h"


extern u8 decrypt_sub_a(u8 a, u32 b);
extern u8 decrypt_sub_b(u8 a, u32 b);
extern void decrypt_func_a(u8* key, u8 a, u16 b);
extern void decrypt_ofunc_2(u8* data, u8* key, s16 length);
extern void decrypt_func_b(u8* data, u8* key, s16 length);
extern u8 * Ofunc_decrypt(u8 *text, u8 a, u16 b, s16 length);
extern char * decrypt_string(char *text, u8 a, u16 b, s16 length);