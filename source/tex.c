// Texture loader: reads the repo's native DS texture files from the NitroFS and puts them in VRAM exactly as the GPU expects.
#include "hw.h"
#include "tex.h"
#include "texdec.h"
#include "audio.h"
#include "assets.h"

Tex tex[TEX_COUNT];
u16 icon_px[ICON_COUNT][32 * 32]; u8 icon_w[ICON_COUNT], icon_h[ICON_COUNT];
u16 img_sky[3][256 * 192]; u16 img_pause[256 * 192]; u8 btn_corner[64], btn_fill_a;
u16 spd_col[3];
u16 img_logo[256 * 192]; u8 img_logo_a[256 * 192];

#define VRAM_TEX ((volatile u16*)0x06820000)     // bank B (LCD view) -> texture slot 0
#define VRAM_IDX ((volatile u16*)0x06860000)     // bank D (LCD view) -> texture slot 1 (4x4 compressed index data)
#define VRAM_PAL ((volatile u16*)0x06880000)     // bank E (LCD view) -> texture palettes

static u8 f_dat[65536 + 512] __attribute__((aligned(4)));
static u8 f_idx[16384 + 512] __attribute__((aligned(4)));
static u8 f_pal[2048] __attribute__((aligned(4)));
static u8 f_nsb[8192] __attribute__((aligned(4)));
static u32 tex_off, pal_off;

static void vput(volatile u16 *dst, const void *src, u32 bytes) { const u16 *s = src; for (u32 i = 0; i < bytes / 2; i++) dst[i] = s[i]; }
static int lg(int v) { int n = 0; while ((8 << n) < v) n++; return n; }

// upload one texture (data/idx/pal already in RAM) and describe it for the GPU
static void upload(int id, const TexSrc *s, u32 palbytes, int repeatT) {
    u32 db = tex_bytes(s->fmt, s->w, s->h); tex_off = (tex_off + 31) & ~31u; pal_off = (pal_off + 15) & ~15u;
    u32 to = tex_off, po = pal_off;
    vput(VRAM_TEX + to / 2, s->data, db); tex_off += db;
    if (s->fmt == TF_COMP) vput(VRAM_IDX + to / 4, s->idx, db / 2);         // index data lives at (texel offset / 2) in slot 1
    if (s->fmt != TF_DIRECT) { vput(VRAM_PAL + po / 2, s->pal, palbytes); pal_off += palbytes; }
    tex[id].w = s->w; tex[id].h = s->h;
    tex[id].param = (to >> 3) | (1u << 16) | ((repeatT ? 1u : 0u) << 17) | ((u32)lg(s->w) << 20) | ((u32)lg(s->h) << 23) | ((u32)s->fmt << 26) | ((u32)(s->c0 ? 1 : 0) << 29);
    tex[id].pal = (s->fmt == TF_4COL) ? (po >> 3) : (po >> 4);
}
// <base>.ntft (+ .ntfp palette, + .ntfi for 4x4 compressed). The raw files carry no header, so the format/size are known here.
static int load_ntf(const char *base, int fmt, int w, int h, int c0, TexSrc *s, u32 *palbytes) {
    char p[96]; int n = 0; while (base[n]) { p[n] = base[n]; n++; }
    #define EXT(e) do { p[n] = '.'; p[n+1] = 'n'; p[n+2] = 't'; p[n+3] = e[0]; p[n+4] = e[1]; p[n+5] = 0; } while (0)
    s->fmt = fmt; s->w = w; s->h = h; s->c0 = c0; s->idx = 0; s->pal = 0; *palbytes = 0;
    EXT("ft"); if (!nfs_load(p, f_dat, sizeof f_dat)) return 0; s->data = f_dat;
    EXT("fp"); *palbytes = nfs_load(p, f_pal, sizeof f_pal); s->pal = (const u16*)f_pal;
    if (fmt == TF_COMP) { EXT("fi"); if (!nfs_load(p, f_idx, sizeof f_idx)) return 0; s->idx = f_idx; }
    return 1;
}
u8 icon_al[ICON_COUNT][32 * 32];
static void to_icon(int icon, const TexSrc *s) {
    icon_w[icon] = s->w; icon_h[icon] = s->h; tex_decode(s, icon_px[icon]);
    for (int i = 0; i < s->w * s->h; i++) {
        int a = (icon_px[icon][i] & 0x8000) ? 31 : 0;
        if (s->fmt == TF_A5I3) { a = s->data[i] >> 3; if (a) icon_px[icon][i] = (s->pal[s->data[i] & 7] & 0x7FFF) | 0x8000; }
        else if (s->fmt == TF_A3I5) { a = (s->data[i] >> 5) * 31 / 7; if (a) icon_px[icon][i] = (s->pal[s->data[i] & 31] & 0x7FFF) | 0x8000; }
        icon_al[icon][i] = a;
    }
}

void tex_init(void) {
    TexSrc s; u32 pb;
    if (load_ntf("Graphics/GamePlay/Block", TF_A5I3, 32, 32, 0, &s, &pb)) upload(TEX_BLOCK, &s, pb, 1);
    if (load_ntf("Graphics/GamePlay/BlockFill", TF_A5I3, 32, 32, 0, &s, &pb)) upload(TEX_BLOCKFILL, &s, pb, 1);
    if (load_ntf("Graphics/GamePlay/YellowGravPortal", TF_COMP, 32, 32, 0, &s, &pb)) upload(TEX_GRAVY, &s, pb, 1);
    if (load_ntf("Graphics/GamePlay/BlueGravPortal", TF_COMP, 32, 32, 0, &s, &pb)) upload(TEX_GRAVB, &s, pb, 1);
    if (load_ntf("Graphics/GamePlay/PracticeCheckPnt", TF_COMP, 16, 16, 0, &s, &pb)) { upload(TEX_CHECK, &s, pb, 1); to_icon(ICON_CHECK, &s); }
    if (load_ntf("Graphics/GamePlay/SpikeTexture", TF_COMP, 32, 32, 0, &s, &pb)) upload(TEX_SPIKE, &s, pb, 1);
    // the grounds are 256x192 4x4-compressed pictures: uploaded as 256x256 textures (rows 0..191 are valid), T never repeats
    static const char *const gname[3] = { "Graphics/Shared/Ground", "Graphics/Shared/Ground2", "Graphics/Shared/Ground3" };
    for (int g = 0; g < 3; g++) if (load_ntf(gname[g], TF_COMP, 256, 192, 0, &s, &pb)) {
        u32 db = tex_bytes(TF_COMP, 256, 192);
        tex_off = (tex_off + 31) & ~31u; pal_off = (pal_off + 15) & ~15u; u32 to = tex_off, po = pal_off;
        vput(VRAM_TEX + to / 2, s.data, db); vput(VRAM_IDX + to / 4, s.idx, db / 2); vput(VRAM_PAL + po / 2, s.pal, pb);
        tex_off += 256 * 256 / 4; pal_off += pb;
        tex[TEX_GROUND + g].w = 256; tex[TEX_GROUND + g].h = 192;
        tex[TEX_GROUND + g].param = (to >> 3) | (1u << 16) | (5u << 20) | (5u << 23) | ((u32)TF_COMP << 26);
        tex[TEX_GROUND + g].pal = po >> 4;
    }
    // sky box walls: 256x192 4-colour pictures uploaded as 256x256 textures (S repeats, T never does)
    static const char *const kname[3] = { "Graphics/Shared/SkyBox", "Graphics/Shared/SkyBox2", "Graphics/Shared/SkyBox3" };
    for (int k = 0; k < 3; k++) if (load_ntf(kname[k], TF_4COL, 256, 192, 0, &s, &pb)) {
        tex_off = (tex_off + 31) & ~31u; pal_off = (pal_off + 15) & ~15u; u32 to = tex_off, po = pal_off;
        vput(VRAM_TEX + to / 2, s.data, 256 * 192 / 4); vput(VRAM_PAL + po / 2, s.pal, pb);
        tex_off += 256 * 256 / 4; pal_off += pb;
        tex[TEX_SKY + k].w = 256; tex[TEX_SKY + k].h = 192;
        tex[TEX_SKY + k].param = (to >> 3) | (1u << 16) | (5u << 20) | (5u << 23) | ((u32)TF_4COL << 26);
        tex[TEX_SKY + k].pal = po >> 3;
    }
    // NSBTX archives
    u32 n = nfs_load("Graphics/GamePlay/OrbsAndPads/OrbAndPad.nsbtx", f_nsb, sizeof f_nsb);
    TexSrc t[8]; u32 pbs[8];
    int nt = n ? nsbtx_parse(f_nsb, n, t, pbs, 8) : 0;
    if (nt >= 3) {          // Orb (grey, recoloured with the vertex colour), Pad (same), Ring, Blackorb, Light (white shine spot)
        upload(TEX_ORB, &t[0], pbs[0], 1); upload(TEX_PAD, &t[1], pbs[1], 1); upload(TEX_RING, &t[2], pbs[2], 1);
        if (nt >= 4) upload(TEX_BLACKORB, &t[3], pbs[3], 1);
        if (nt >= 5) upload(TEX_LIGHT, &t[4], pbs[4], 1);
    }
    // speed portal colours = first palette entry of Graphics/GamePlay/{1,2,3}xSpeedPortal.ntfp
    { static const char *const sp[3] = { "Graphics/GamePlay/1xSpeedPortal.ntfp", "Graphics/GamePlay/2xSpeedPortal.ntfp", "Graphics/GamePlay/3xSpeedPortal.ntfp" };
      static const u16 def[3] = { 0x7F40, 0x03E0, 0x601F };
      for (int i = 0; i < 3; i++) { spd_col[i] = def[i]; if (nfs_load(sp[i], f_pal, sizeof f_pal) >= 2) spd_col[i] = *(const u16*)f_pal & 0x7FFF; } }
    n = nfs_load("Graphics/Shared/PlayerTextures.nsbtx", f_nsb, sizeof f_nsb);
    if (n && nsbtx_parse(f_nsb, n, t, pbs, 8) >= 1) { upload(TEX_PLAYER, &t[0], pbs[0], 1); to_icon(ICON_CUBE, &t[0]); if (nsbtx_parse(f_nsb, n, t, pbs, 8) >= 2) upload(TEX_PLAYER2, &t[1], pbs[1], 1); }
    n = nfs_load("Graphics/Menu/DifficultyFaces.nsbtx", f_nsb, sizeof f_nsb);
    if (n && nsbtx_parse(f_nsb, n, t, pbs, 8) >= 6) for (int i = 0; i < 6; i++) to_icon(ICON_FACE0 + i, &t[i]);
    // 2D interface pieces
    if (load_ntf("Graphics/Menu/Arrow", TF_A5I3, 16, 16, 0, &s, &pb)) to_icon(ICON_ARROW, &s);
    if (load_ntf("Graphics/Shared/Slider", TF_A5I3, 16, 16, 0, &s, &pb)) to_icon(ICON_SLIDER, &s);
    if (load_ntf("Graphics/Shared/SoundIcon", TF_COMP, 16, 16, 0, &s, &pb)) to_icon(ICON_SOUND, &s);
    if (load_ntf("Graphics/Shared/PauseScreen", TF_4COL, 256, 192, 0, &s, &pb)) tex_decode(&s, img_pause);
    if (load_ntf("Graphics/Menu/MenuButton/MenuButton1", TF_A5I3, 8, 8, 0, &s, &pb)) for (int i = 0; i < 64; i++) btn_corner[i] = f_dat[i] >> 3;   // alpha 0..31 of the rounded corner
    if (load_ntf("Graphics/Menu/MenuButton/MenuButton2", TF_A5I3, 8, 8, 0, &s, &pb)) btn_fill_a = f_dat[0] >> 3;
    for (int j = 0; j < 8; j++) for (int i = 0; i < 8; i++) { icon_px[ICON_EGG][j * 8 + i] = egg_px[j * 8 + i]; }
    icon_w[ICON_EGG] = icon_h[ICON_EGG] = 8;
    // 2D layers: SkyBox / SkyBox2 (tinted later), Logo
    static const char *const sname[3] = { "Graphics/Shared/SkyBox", "Graphics/Shared/SkyBox2", "Graphics/Shared/SkyBox3" };
    for (int k = 0; k < 3; k++) if (load_ntf(sname[k], TF_4COL, 256, 192, 0, &s, &pb)) tex_decode(&s, img_sky[k]);
    if (load_ntf("Graphics/Menu/Logo", TF_A3I5, 256, 192, 0, &s, &pb)) {
        { TexSrc ls = s; ls.data += 16 * 256; ls.h = 96; upload(TEX_LOGO, &ls, pb, 0); tex[TEX_LOGO].w = 256; tex[TEX_LOGO].h = 96; }   // only picture rows 16..111 hold the logo (saves VRAM)       // the logo is drawn as a real 3D texture (hardware alpha)
        tex_decode(&s, img_logo);
        for (int i = 0; i < 256 * 192; i++) img_logo_a[i] = f_dat[i] >> 5;
    }
}
void tex_tint(u16 *dst, const u16 *src, int n, int r5, int g5, int b5) {
    int fr = r5 * 8 + (r5 >> 2), fg = g5 * 8 + (g5 >> 2), fb = b5 * 8 + (b5 >> 2);      // 0..255
    for (int i = 0; i < n; i++) {
        u16 c = src[i];
        int r = ((c & 31) * (fr + 1)) >> 8, g = (((c >> 5) & 31) * (fg + 1)) >> 8, b = (((c >> 10) & 31) * (fb + 1)) >> 8;
        dst[i] = r | (g << 5) | (b << 10) | 0x8000;
    }
}
