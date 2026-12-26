#ifndef TEX_H
#define TEX_H
#include "hw.h"
// All graphics are loaded at boot from the NitroFS (Graphics/...) in the DS-native formats (.ntft/.ntfp/.ntfi/.nsbtx).
enum { TEX_BLOCK, TEX_BLOCKFILL, TEX_PLAYER, TEX_GRAVY, TEX_GRAVB, TEX_ORB, TEX_PAD, TEX_RING, TEX_BLACKORB, TEX_LIGHT, TEX_CHECK, TEX_SPIKE, TEX_GROUND, TEX_GROUND2, TEX_GROUND3, TEX_PLAYER2, TEX_SKY, TEX_SKY2, TEX_SKY3, TEX_LOGO, TEX_COUNT };
typedef struct { u32 param, pal; int w, h; } Tex;           // param/pal = TEXIMAGE_PARAM / PLTT_BASE values, w/h = texels
extern Tex tex[TEX_COUNT];
enum { ICON_FACE0, ICON_FACE1, ICON_FACE2, ICON_FACE3, ICON_FACE4, ICON_FACE5, ICON_CHECK, ICON_CUBE, ICON_ARROW, ICON_SLIDER, ICON_SOUND, ICON_EGG, ICON_COUNT };
extern u8 icon_al[ICON_COUNT][32 * 32];                    // alpha 0..31 of each icon pixel (A3I5 / A5I3 keep their translucent edges)
extern u16 icon_px[ICON_COUNT][32 * 32]; extern u8 icon_w[ICON_COUNT], icon_h[ICON_COUNT];   // RGBA5551 (bit 15 = opaque)
extern u16 spd_col[3];                                         // speed portal colours (RGB555) from Graphics/GamePlay/NxSpeedPortal.ntfp
extern u16 img_pause[256 * 192]; extern u8 btn_corner[64], btn_fill_a;   // PauseScreen picture, MenuButton1 corner alpha (0..31) and MenuButton2 fill alpha
extern u16 img_sky[3][256 * 192];                           // SkyBox / SkyBox2 / SkyBox3 decoded (grey, tint them with tex_tint)
extern u16 img_logo[256 * 192]; extern u8 img_logo_a[256 * 192];   // Logo (A3I5): colour + alpha 0..7
void tex_init(void);                                        // call with banks B, D, E mapped as LCD (0x80)
void tex_tint(u16 *dst, const u16 *src, int n, int r5, int g5, int b5);   // multiply by an RGB555 colour (scaled so 31 = unchanged)
#endif
