// Fonts and drawing text.
// Code: src/ui/Font.cpp

#pragma once
#include "borg/n64Borg.h"

/*Note on font: some ASCII characters are replaced with icons:
'<' Skull
'>' Heart
'|' Infinity
'_' Diamond
'\' ok
'`' X
'~' <<
'#', '[', ']' are ommitted and will not show
0x7f A Button
0x80 B Button
0x81 C-Left
0x82 C-Right
0x83 C-Up (PORT, U52b: as the font draws it; this list had C-Down here)
0x84 C-Down
0x85 Start Button
0x86 Directional Pad
0x87 Z Trigger
0x88 L Button (invisible on the N64: SetupBorg8 measured its cell's blank top row as 0 wide; the port measures it)
0x89 R Button (likewise)
*/

struct FontSubstruct{
    u32 borgIndex;
    Borg8Header* borgP;
    u16 charW;
    u16 charH;
    u16 borgW;
    u16 borgH;
    u16* rowsCols;
    u8 rows;
    u8 cols;
    u16 unk16; //align?
};

// PORT (U50, Q61): the font sheet cell of character `chara` (PORT_FONT_NO_CELL: none), for port/button_icons.h
int Port_FontCellOf(u8 chara);
#define PORT_FONT_NO_CELL 0x2b

struct FontStruct {
    FontSubstruct *substruct0;
    Borg8Header *currFont;
    u8 fontIndex;
    u8 fontsLoaded;
    u8 fontTotal;
    u8 unk0xb;
    u16 charW;
    u16 charH;
    u16 BorgW;
    u16 BorgH;
    float scale;
    u16 *kerning;
    Color32 col;
};
struct FontFace{
    u32 borg8;
    u8 rows;
    u8 cols;
    u16 align;
};
extern FontFace font_face[3];

// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct Font {
static void GetButtonColor(u8 x,u8 *r,u8 *g,u8 *b);
static bool Init(FontStruct *font, u8 faces);
static void Free(FontStruct *font);
static u8 LoadFace(FontStruct *font,u32 b8,u8 rows,u8 cols);
static u8 SetFace(FontStruct *font, u32 b8); // true if that font face is loaded (the ROM returns 1/0)
static void print800b44dc(FontStruct *font,Gfx **gg,char *txt,s32 x,s32 y);
static int printSimple(FontStruct *font,Gfx **gg,char *txt,int x,int y,float scalex,float scaley);
static int printUnused(FontStruct *fontP,Gfx **GG,char *txt,int x,int y,int left,int top,int right,int bottom);
static int PrintWapperA(FontStruct *fontP,Gfx **gg,char *txt,int posX,int posY,int left,int top,int right,int bottom,float scaleX,float scaleY); // ints: the ROM narrows them only for PrintMain (WidgetText::Render passes the clip box unmasked)
static int PrintWapperUnused(FontStruct *font, Gfx **gg, char *txt, int posX, int posY, s16 wrapLeft, s16 wrapRight, int clipX0, int clipY0, int clipX1, int clipY1);                       
static int PrintMain(FontStruct *font, Gfx **gg, char *txt, int x, int y, s16 wrapLeft, s16 wrapRight, int clipX0, int clipY0, int clipX1, int clipY1, float scaleX, float scaleY);
static void PrintCharaWapper(FontStruct *font, Gfx **gg, u32 chara, u32 x, int y, s16 clipX0, s16 clipY0, s16 clipX1, s16 clipY1);

static int PrintChara(FontStruct *fontP, Gfx **gg, u8 chara, s32 x, int y, s16 clipX0, s16 clipY0, s16 clipX1, s16 clipY1, float scaleX, float scaleY);
static int GetWidth(FontStruct *font,const char* str);
static int GetWidthScaled(FontStruct *font,const char* str,float scale);
static u16 GetCharWidth(FontStruct *font, u8 chara);
static int GetCharWidthScaled(FontStruct *font, char chara, float scale);
static int GetHeight(FontStruct *f,const char* str,int h,int w);
static int GetHeightScaled(FontStruct *font,const char* str,int h,int w,float scaleX,float scaleY);
static u8 SetupBorg8(FontStruct *font,Borg8Header *b8,u16* sizes,u16 rows,u16 cols);
};

// PORT: true to measure as the original (top row only: the L and R icons 0 wide); the data check's switch.
extern bool gPortFontTopRowOnly;

//switch to slightly smaller font for certain text
#define SlimFont Font::SetFace(gGlobals.scene.font,font_face[1].borg8)

//use "normal-sized" font
#define NormalFont Font::SetFace(gGlobals.scene.font,font_face[0].borg8)