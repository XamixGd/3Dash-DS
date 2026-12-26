// Shared game physics (used by the DS build AND the native level verifier).
// Fixed point: 1 block = 16384 units. Pure integer math, no libc.
// The CUBE physics (speed, jump, gravity, orbs) are the original 3Dash DS ones and are unchanged.
#ifndef PHYS_H
#define PHYS_H

#define BLK      16384
#define HB       (BLK/2)
#define LVL_H    13
#define SPEED    2662      // 5.2 px/frame of the editor (1 block = 32 px) -> 9.7 blocks per second
#define JUMP_V   5325      // editor: 10.4 px/frame -> jump height ~2.7 blocks
#define GRAV     317       // editor: 0.62 px/frame^2
#define VMAX     9830
#define PINK_V   4350
#define PAD_B_V  6400      // blue pad
#define PAD_Y_V  7170      // yellow pad: exactly 1 block higher than before (v^2 + 2*GRAV*BLK)
#define BLACK_V  7500      // black orb: slams the player towards the ground (gravity side)
#define PAD_R_V  8300      // red pad: the strongest launch
#define PAD_P_V  4350      // pink pad (editor: 8.5 px/frame)
#define SHIP_LIFT 266      // ship mode (added for the editor's ship portals)
#define SHIP_FALL 220
#define SHIP_MAX  3686
#define STEP_ASSIST 4096   // forgiveness when clipping the top of a block
#define HAZ      5734      // player hazard half-size (0.35 block)
#define START_X  (2*BLK+HB)

// tile ids == Level Editor object ids
enum { T_EMPTY=0, T_BLOCK=1, T_BLOCKFILL=2, T_SPIKE=3, T_GRAV_N=4, T_GRAV_F=5, T_PORTAL_CUBE=6, T_PORTAL_SHIP=7,
       T_ORB_Y=8, T_ORB_B=9, T_ORB_G=10, T_ORB_P=11, T_PAD_Y=12, T_PAD_B=13, T_PAD_R=14, T_PAD_P=15, T_END=16,
       T_SAW=17, T_FSAW=18, T_CHAIN=19, T_GSPIKE=20, T_BGCHG=21, T_GNDCHG=22,
       T_ORB_K=29, T_SLAB=30, T_PORTAL_WAVE=23, T_PORTAL_MINI=24, T_PORTAL_NORMAL=25, T_SPD1=26, T_SPD2=27, T_SPD3=28 };

// speed portals: 1x / 2x / 3x (same ratios as the original game: 1.0, 1.243, 1.502)
static const int SPEED_TAB[3] = { SPEED, 3309, 3999 };

typedef struct {
    int x, y;        // centre of the cube
    int vy;
    int flip;        // 0 = normal gravity, 1 = upside-down
    int ship;        // 1 = ship mode
    int ground;
    int held;        // jump button state last frame
    int lastOrb;     // orb cell already used
    int lastPad;     // pad cell already used
    int dead;
    int jumped;      // set when a jump/orb/pad triggered this frame (for sfx)
    int wave;        // 1 = wave mode (45 degree diagonal flight)
    int mini;        // 1 = mini size (smaller hitbox)
    int spd;         // 0 / 1 / 2 = 1x / 2x / 3x speed
} Player;

// d = tile id per cell (column-major, LVL_H rows), r = rotation class per cell (0 up,1 right,2 down,3 left)
// chg_*: colour changer triggers (sorted by x): column, 0 = sky / 1 = ground, RGB555 colour
typedef struct { const unsigned char *d; const unsigned char *r; int w; int endx;
                 int nchg; const unsigned short *chg_x; const unsigned char *chg_w; const unsigned short *chg_c; } Level;

static inline int is_full(int t) { return t == T_BLOCK || t == T_BLOCKFILL; }
static inline int is_solid(int t) { return t == T_BLOCK || t == T_BLOCKFILL || t == T_SLAB; }
// half slab (T_SLAB): the upper half of the tile by default (the model is never rotated), the lower half when its rotation is 180
static inline int slab_top_half(const Level *L, int tx, int ty) { return L->r[tx * LVL_H + ty] != 2; }
static inline int lv_tile(const Level *L, int tx, int ty) {
    if (ty < 0 || ty >= LVL_H) return T_BLOCK;     // floor and ceiling
    if (tx < 0 || tx >= L->w) return 0;
    return L->d[tx * LVL_H + ty];
}
// vertical extent [lo,hi) of a solid tile (slabs are half a block high)
static inline void solid_span(const Level *L, int tx, int ty, int t, int *lo, int *hi) {
    *lo = ty * BLK; *hi = *lo + BLK;
    if (t == T_SLAB) { if (slab_top_half(L, tx, ty)) *lo += BLK / 2; else *hi -= BLK / 2; }
}
static inline int lv_rot(const Level *L, int tx, int ty) {
    if (ty < 0 || ty >= LVL_H || tx < 0 || tx >= L->w) return 0;
    return L->r[tx * LVL_H + ty];
}
static inline int fl(int v) { return v >> 14; }

static inline void phys_init(Player *p) {
    p->x = START_X; p->y = HB; p->vy = 0; p->flip = 0; p->ship = 0; p->ground = 1;
    p->held = 0; p->lastOrb = -1; p->lastPad = -1; p->dead = 0; p->jumped = 0; p->wave = 0; p->mini = 0; p->spd = 0;
}

// collision half-size (hb) and hazard half-size (hz) of the player: cube/ship, mini, wave, mini wave
static inline int p_hb(const Player *p) { return p->wave ? (p->mini ? 2200 : 3600) : (p->mini ? 4915 : HB); }
static inline int p_hz(const Player *p) { return p->wave ? (p->mini ? 1600 : 2600) : (p->mini ? 3440 : HAZ); }

static inline int rect_hit(int ax0, int ax1, int ay0, int ay1, int bx0, int bx1, int by0, int by1) {
    return ax0 < bx1 && ax1 > bx0 && ay0 < by1 && ay1 > by0;
}

// spike-like triangle/cone hazard: base on the side given by the rotation class; margin = how far the box is inset on the sides, h = height
static inline int spike_box(int rot, int bx, int by, int margin, int h, int x0, int x1, int y0, int y1) {
    switch (rot) {
    case 0: return rect_hit(x0, x1, y0, y1, bx + margin, bx + BLK - margin, by, by + h);
    case 2: return rect_hit(x0, x1, y0, y1, bx + margin, bx + BLK - margin, by + BLK - h, by + BLK);
    case 1: return rect_hit(x0, x1, y0, y1, bx, bx + h, by + margin, by + BLK - margin);
    default: return rect_hit(x0, x1, y0, y1, bx + BLK - h, bx + BLK, by + margin, by + BLK - margin);
    }
}
static inline int circle_box_hit(int cx, int cy, int r, int x0, int x1, int y0, int y1) {      // saw (circle) against the player's box
    int nx = cx < x0 ? x0 : cx > x1 ? x1 : cx, ny = cy < y0 ? y0 : cy > y1 ? y1 : cy;
    long long dx = cx - nx, dy = cy - ny; return dx * dx + dy * dy < (long long)r * r;
}
#define SAW_R   20500                // kill radius of the saw (the model is 3 blocks wide: radius 1.5 blocks = 24576)
#define FSAW_R  19000                // spiky ball (also 3 blocks wide)

static inline int hazard_hit(const Level *L, const Player *p) {
    int hz = p_hz(p);
    int x0 = p->x - hz, x1 = p->x + hz, y0 = p->y - hz, y1 = p->y + hz;
    for (int tx = fl(x0) - 3; tx <= fl(x1 - 1) + 3; tx++)                      // saws are 4 blocks wide: look 3 tiles around
        for (int ty = fl(y0) - 3; ty <= fl(y1 - 1) + 3; ty++) {
            int t = lv_tile(L, tx, ty);
            if (t < T_SPIKE || (t != T_SPIKE && t != T_SAW && t != T_FSAW && t != T_GSPIKE)) continue;
            if (ty < 0 || ty >= LVL_H) continue;
            int bx = tx * BLK, by = ty * BLK;
            if (t == T_SPIKE) { if (tx >= fl(x0) && tx <= fl(x1 - 1) && ty >= fl(y0) && ty <= fl(y1 - 1) && spike_box(lv_rot(L, tx, ty), bx, by, 5000, 9000, x0, x1, y0, y1)) return 1; }
            else if (t == T_GSPIKE) { if (spike_box(lv_rot(L, tx, ty), bx, by, 3000, 7500, x0, x1, y0, y1)) return 1; }
            else if (circle_box_hit(bx + HB, by + HB, t == T_SAW ? SAW_R : FSAW_R, x0, x1, y0, y1)) return 1;
        }
    return 0;
}

static inline int wave_skip(const Player *p, int a, int b) { return p->wave ? b : a; }   // the wave ignores pads (empty loop)

static inline void pad_launch(Player *p, int t) {
    int s;
    if (t == T_PAD_B) p->flip ^= 1;
    s = p->flip ? -1 : 1;
    p->vy = s * (t == T_PAD_P ? PAD_P_V : t == T_PAD_R ? PAD_R_V : t == T_PAD_B ? PAD_B_V : PAD_Y_V);
    p->ground = 0; p->jumped = 1;
}

// returns 1 if the player crashed this frame
static inline int phys_step(Player *p, const Level *L, int held) {
    int press = held && !p->held;
    p->held = held;
    p->jumped = 0;
    int hb = p_hb(p);

    // --- orbs / portals (centre-based overlap tests)
    int orbHit = -1, orbType = 0;
    int cx = fl(p->x), cy = fl(p->y);
    for (int tx = cx - 1; tx <= cx + 1; tx++)
        for (int ty = cy - 1; ty <= cy + 1; ty++) {
            int t = lv_tile(L, tx, ty);
            if ((t >= T_GRAV_N && t <= T_PORTAL_SHIP) || (t >= T_PORTAL_WAVE && t <= T_SPD3)) {
                int dx = p->x - (tx*BLK + HB), dy = p->y - (ty*BLK + HB);
                if (dx > -HB-HB/2 && dx < HB+HB/2 && dy > -(HB+HB/2) && dy < HB+HB/2) {
                    if (t == T_GRAV_N) p->flip = 0; else if (t == T_GRAV_F) p->flip = 1;
                    else if (t == T_PORTAL_CUBE) { p->ship = 0; p->wave = 0; }
                    else if (t == T_PORTAL_SHIP) { p->ship = 1; p->wave = 0; }
                    else if (t == T_PORTAL_WAVE) { p->wave = 1; p->ship = 0; }
                    else if (t == T_PORTAL_MINI) p->mini = 1;
                    else if (t == T_PORTAL_NORMAL) p->mini = 0;
                    else if (t >= T_SPD1) p->spd = t - T_SPD1;
                }
            } else if (((t >= T_ORB_Y && t <= T_ORB_P) || t == T_ORB_K) && ty >= 0 && ty < LVL_H) {
                int dx = p->x - (tx*BLK + HB), dy = p->y - (ty*BLK + HB);
                if (dx > -10200 && dx < 10200 && dy > -10200 && dy < 10200) { orbHit = tx * LVL_H + ty; orbType = t; }
            }
        }
    if (orbHit < 0) p->lastOrb = -1;
    else if (press && orbHit != p->lastOrb && !p->wave) {
        int s = p->flip ? -1 : 1;
        p->lastOrb = orbHit; p->jumped = 1;
        if (orbType == T_ORB_K) p->vy = -s * BLACK_V;
        else if (orbType == T_ORB_Y) p->vy = s * JUMP_V;
        else if (orbType == T_ORB_P) p->vy = s * PINK_V;
        else if (orbType == T_ORB_B) { p->flip ^= 1; p->vy = (p->flip ? 1 : -1) * 1500; }
        else { p->flip ^= 1; p->vy = (p->flip ? 1 : -1) * (JUMP_V*3/4); }
        p->ground = 0;
    }

    hb = p_hb(p);                                          // the size may have changed (mini / wave portal)
    if (p->wave) {
        int v = SPEED_TAB[p->spd], up = held ? v : -v;     // 45 degrees: vertical speed = horizontal speed
        p->vy = p->flip ? -up : up;
    } else if (p->ship) {
        int up = held ? SHIP_LIFT : -SHIP_FALL;           // relative to gravity
        p->vy += p->flip ? -up : up;
        if (p->vy >  SHIP_MAX) p->vy =  SHIP_MAX;
        if (p->vy < -SHIP_MAX) p->vy = -SHIP_MAX;
    } else {
        if (p->ground && held) { p->vy = p->flip ? -JUMP_V : JUMP_V; p->ground = 0; p->jumped = 1; }
        p->vy += p->flip ? GRAV : -GRAV;
        if (p->vy >  VMAX) p->vy =  VMAX;
        if (p->vy < -VMAX) p->vy = -VMAX;
    }

    // --- horizontal move + side collisions
    p->x += SPEED_TAB[p->spd];
    {
        int y0 = p->y - hb, y1 = p->y + hb;
        for (int tx = fl(p->x - hb); tx <= fl(p->x + hb - 1); tx++)
            for (int ty = fl(y0); ty <= fl(y1 - 1); ty++) {
                int st = lv_tile(L, tx, ty); if (!is_solid(st)) continue;
                int slo, shi; solid_span(L, tx, ty, st, &slo, &shi);
                if (y1 <= slo || y0 >= shi) continue;                 // slab: the player passes above / below its half
                // vertical penetration along the gravity direction
                int depth = p->flip ? (p->y + hb) - slo : shi - (p->y - hb);
                if (depth > 0 && depth <= STEP_ASSIST && !p->wave) {
                    if (p->flip) p->y = slo - hb; else p->y = shi + hb;
                    p->vy = 0; p->ground = 1; y0 = p->y - hb; y1 = p->y + hb;
                } else return (p->dead = 1);
            }
    }

    // --- vertical move
    p->ground = 0;
    p->y += p->vy;
    {
        for (int tx = fl(p->x - hb); tx <= fl(p->x + hb - 1); tx++)
            for (int ty = fl(p->y - hb); ty <= fl(p->y + hb - 1); ty++) {
                int st = lv_tile(L, tx, ty); if (!is_solid(st)) continue;
                int slo, shi; solid_span(L, tx, ty, st, &slo, &shi);
                if (p->y + hb <= slo || p->y - hb >= shi) continue;
                if (p->vy < 0) { p->y = shi + hb; p->ground = !p->flip; }
                else           { p->y = slo - hb; p->ground =  p->flip; }
                p->vy = 0;
                goto done;
            }
        done:;
    }
    if (hazard_hit(L, p)) return (p->dead = 1);

    // --- pads (checked after the move, like the editor)
    {
        int padHit = -1, padType = 0;
        int hz = p_hz(p);
        int x0 = p->x - hz, x1 = p->x + hz, y0 = p->y - hz, y1 = p->y + hz;
        for (int tx = wave_skip(p, fl(x0), fl(x1 - 1) + 1); tx <= fl(x1 - 1); tx++)
            for (int ty = fl(y0); ty <= fl(y1 - 1); ty++) {
                int t = lv_tile(L, tx, ty);
                if (t < T_PAD_Y || t > T_PAD_P) continue;
                int by = ty * BLK; int pyl = lv_rot(L, tx, ty) == 2 ? by + BLK - 6000 : by, pyh = lv_rot(L, tx, ty) == 2 ? by + BLK : by + 6000;
                if (rect_hit(x0, x1, y0, y1, tx*BLK + 2000, tx*BLK + BLK - 2000, pyl, pyh)) { padHit = tx * LVL_H + ty; padType = t; }
            }
        if (padHit < 0) p->lastPad = -1;
        else if (padHit != p->lastPad) { p->lastPad = padHit; pad_launch(p, padType); }
    }
    return 0;
}

#endif
