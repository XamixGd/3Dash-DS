#ifndef HW_H
#define HW_H
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32;
typedef signed char s8; typedef short s16; typedef int s32;
typedef unsigned long long u64;
#define R8(a)  (*(volatile u8*)(a))
#define R16(a) (*(volatile u16*)(a))
#define R32(a) (*(volatile u32*)(a))
#define REG_DISPCNT      R32(0x04000000)
#define REG_DISPSTAT     R16(0x04000004)
#define REG_VCOUNT       R16(0x04000006)
#define REG_BG0CNT       R16(0x04000008)
#define REG_BG3CNT       R16(0x0400000E)
#define REG_BG3PA        R16(0x04000030)
#define REG_BG3PB        R16(0x04000032)
#define REG_BG3PC        R16(0x04000034)
#define REG_BG3PD        R16(0x04000036)
#define REG_BG3X         R32(0x04000038)
#define REG_BG3Y         R32(0x0400003C)
#define REG_DISP3DCNT    R16(0x04000060)
#define REG_DISPCNT_SUB  R32(0x04001000)
#define REG_BG3CNT_SUB   R16(0x0400100E)
#define REG_BG3PA_SUB    R16(0x04001030)
#define REG_BG3PB_SUB    R16(0x04001032)
#define REG_BG3PC_SUB    R16(0x04001034)
#define REG_BG3PD_SUB    R16(0x04001036)
#define REG_BG3X_SUB     R32(0x04001038)
#define REG_BG3Y_SUB     R32(0x0400103C)
#define REG_IME          R32(0x04000208)
#define REG_EXMEMCNT     R16(0x04000204)
#define REG_VRAMCNT_A    R8(0x04000240)
#define REG_VRAMCNT_B    R8(0x04000241)
#define REG_VRAMCNT_C    R8(0x04000242)
#define REG_VRAMCNT_D    R8(0x04000243)
#define REG_VRAMCNT_E    R8(0x04000244)
#define REG_POWCNT1      R16(0x04000304)
#define REG_KEYINPUT     R16(0x04000130)
#define REG_AUXSPICNT    R16(0x040001A0)
#define REG_ROMCTRL      R32(0x040001A4)
#define REG_CARD_CMD(i)  R8(0x040001A8+(i))
#define REG_CARD_DATA    R32(0x04100010)
#define PAL_MAIN ((volatile u16*)0x05000000)
#define PAL_SUB  ((volatile u16*)0x05000400)
#define VRAM_MAIN_BG ((volatile u32*)0x06000000)
#define VRAM_SUB_BG  ((volatile u32*)0x06200000)
#define VRAM_B_LCD   ((volatile u16*)0x06820000)
// 3D geometry engine ports
#define GFX_CLEAR_COLOR  R32(0x04000350)
#define GFX_CLEAR_DEPTH  R16(0x04000354)
#define GFX_ALPHA_TEST   R16(0x04000340)
#define GFX_COLOR        R32(0x04000480)
#define GFX_TEX_COORD    R32(0x04000488)
#define GFX_VERTEX16     R32(0x0400048C)
#define GFX_POLY_FORMAT  R32(0x040004A4)
#define GFX_TEX_FORMAT   R32(0x040004A8)
#define GFX_PAL_FORMAT   R32(0x040004AC)
#define GFX_BEGIN        R32(0x04000500)
#define GFX_END          R32(0x04000504)
#define GFX_FLUSH        R32(0x04000540)
#define GFX_VIEWPORT     R32(0x04000580)
#define GFX_STATUS       R32(0x04000600)
#define MTX_CONTROL      R32(0x04000440)
#define MTX_PUSH         R32(0x04000444)
#define MTX_POP          R32(0x04000448)
#define MTX_IDENTITY     R32(0x04000454)
#define MTX_LOAD4x4      R32(0x04000458)
#define MTX_MULT4x4      R32(0x04000460)
#define MTX_MULT3x3      R32(0x04000468)
#define MTX_SCALE        R32(0x0400046C)
#define MTX_TRANSLATE    R32(0x04000470)
// keys
#define KEY_A 1
#define KEY_B 2
#define KEY_SELECT 4
#define KEY_START 8
#define KEY_RIGHT 16
#define KEY_LEFT 32
#define KEY_UP 64
#define KEY_DOWN 128
#define KEY_R 256
#define KEY_L 512
#define KEY_X 1024
#define KEY_Y 2048
// ARM9 <-> ARM7 mailbox (main RAM, no caches on either CPU)
#define MBOX ((volatile u32*)0x023FF800)
enum { MB_SEQ=0, MB_CMD=1, MB_ADDR=2, MB_BYTES=3, MB_RATE=4, MB_VOL=5, MB_XY=8, MB_ALIVE=9, MB_TOUCH=10, MB_PLAYED=11, MB_ACK=12 };   // MB_PLAYED: samples the ARM7 really played since the stream started; MB_ACK: counts CMD_STREAMs handled   // MB_TOUCH: bit31 = pen down, x<<8, y (screen pixels)
enum { CMD_NONE=0, CMD_STREAM=1, CMD_STOP=2, CMD_SFX=3, CMD_VOL=4 };
#endif
