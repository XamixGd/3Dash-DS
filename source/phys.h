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
#define PAD_Y_V  6400      // yellow / blue / green pad (editor: 12.5 px/frame)
#define PAD_P_V  4350      // pink pad (editor: 8.5 px/frame)
#define SHIP_LIFT 266      // ship mode (added for the editor's ship portals)
#define SHIP_FALL 220
#define SHIP_MAX  3686
#define STEP_ASSIST 4096   // forgiveness when clipping the top of a block
#define HAZ      5734      // player hazard half-size (0.35 block)
#define START_X  (2*BLK+HB)

// tile ids == Level Editor object ids
enum { T_EMPTY=0, T_BLOCK=1, T_BLOCKFILL=2, T_SPIKE=3, T_GRAV_N=4, T_GRAV_F=5, T_PORTAL_CUBE=6, T_PORTAL_SHIP=7,
       T_ORB_Y=8, T_ORB_B=9, T_ORB_G=10, T_ORB_P=11, T_PAD_Y=12, T_PAD_B=13, T_PAD_G=14, T_PAD_P=15, T_END=16 };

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
} Player;

// d = tile id per cell (column-major, LVL_H rows), r = rotation class per cell (0 up,1 right,2 down,3 left)
typedef struct { const unsigned char *d; const unsigned char *r; int w; int endx; } Level;

static inline int is_solid(int t) { return t == T_BLOCK || t == T_BLOCKFILL; }
static inline int lv_tile(const Level *L, int tx, int ty) {
    if (ty < 0 || ty >= LVL_H) return T_BLOCK;     // floor and ceiling
    if (tx < 0 || tx >= L->w) return 0;
    return L->d[tx * LVL_H + ty];
}
static inline int lv_rot(const Level *L, int tx, int ty) {
    if (ty < 0 || ty >= LVL_H || tx < 0 || tx >= L->w) return 0;
    return L->r[tx * LVL_H + ty];
}
static inline int fl(int v) { return v >> 14; }

static inline void phys_init(Player *p) {
    p->x = START_X; p->y = HB; p->vy = 0; p->flip = 0; p->ship = 0; p->ground = 1;
    p->held = 0; p->lastOrb = -1; p->lastPad = -1; p->dead = 0; p->jumped = 0;
}

static inline int rect_hit(int ax0, int ax1, int ay0, int ay1, int bx0, int bx1, int by0, int by1) {
    return ax0 < bx1 && ax1 > bx0 && ay0 < by1 && ay1 > by0;
}

static inline int hazard_hit(const Level *L, const Player *p) {
    int x0 = p->x - HAZ, x1 = p->x + HAZ, y0 = p->y - HAZ, y1 = p->y + HAZ;
    for (int tx = fl(x0); tx <= fl(x1 - 1); tx++)
        for (int ty = fl(y0); ty <= fl(y1 - 1); ty++) {
            if (lv_tile(L, tx, ty) != T_SPIKE) continue;
            int bx = tx * BLK, by = ty * BLK;
            switch (lv_rot(L, tx, ty)) {
            case 0: if (rect_hit(x0, x1, y0, y1, bx + 5000, bx + BLK - 5000, by, by + 9000)) return 1; break;
            case 2: if (rect_hit(x0, x1, y0, y1, bx + 5000, bx + BLK - 5000, by + BLK - 9000, by + BLK)) return 1; break;
            case 1: if (rect_hit(x0, x1, y0, y1, bx, bx + 9000, by + 5000, by + BLK - 5000)) return 1; break;
            default: if (rect_hit(x0, x1, y0, y1, bx + BLK - 9000, bx + BLK, by + 5000, by + BLK - 5000)) return 1; break;
            }
        }
    return 0;
}

static inline void pad_launch(Player *p, int t) {
    int s;
    if (t == T_PAD_B) p->flip ^= 1;
    s = p->flip ? -1 : 1;
    p->vy = s * (t == T_PAD_P ? PAD_P_V : PAD_Y_V);
    p->ground = 0; p->jumped = 1;
}

// returns 1 if the player crashed this frame
static inline int phys_step(Player *p, const Level *L, int held) {
    int press = held && !p->held;
    p->held = held;
    p->jumped = 0;

    // --- orbs / portals (centre-based overlap tests)
    int orbHit = -1, orbType = 0;
    int cx = fl(p->x), cy = fl(p->y);
    for (int tx = cx - 1; tx <= cx + 1; tx++)
        for (int ty = cy - 1; ty <= cy + 1; ty++) {
            int t = lv_tile(L, tx, ty);
            if (t >= T_GRAV_N && t <= T_PORTAL_SHIP) {
                int dx = p->x - (tx*BLK + HB), dy = p->y - (ty*BLK + HB);
                if (dx > -HB-HB/2 && dx < HB+HB/2 && dy > -(HB+HB/2) && dy < HB+HB/2) {
                    if (t == T_GRAV_N) p->flip = 0; else if (t == T_GRAV_F) p->flip = 1;
                    else if (t == T_PORTAL_CUBE) p->ship = 0; else p->ship = 1;
                }
            } else if (t >= T_ORB_Y && t <= T_ORB_P && ty >= 0 && ty < LVL_H) {
                int dx = p->x - (tx*BLK + HB), dy = p->y - (ty*BLK + HB);
                if (dx > -10200 && dx < 10200 && dy > -10200 && dy < 10200) { orbHit = tx * LVL_H + ty; orbType = t; }
            }
        }
    if (orbHit < 0) p->lastOrb = -1;
    else if (press && orbHit != p->lastOrb) {
        int s = p->flip ? -1 : 1;
        p->lastOrb = orbHit; p->jumped = 1;
        if (orbType == T_ORB_Y) p->vy = s * JUMP_V;
        else if (orbType == T_ORB_P) p->vy = s * PINK_V;
        else if (orbType == T_ORB_B) { p->flip ^= 1; p->vy = (p->flip ? 1 : -1) * 1500; }
        else { p->flip ^= 1; p->vy = (p->flip ? 1 : -1) * (JUMP_V*3/4); }
        p->ground = 0;
    }

    if (p->ship) {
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
    p->x += SPEED;
    {
        int y0 = p->y - HB, y1 = p->y + HB;
        for (int tx = fl(p->x - HB); tx <= fl(p->x + HB - 1); tx++)
            for (int ty = fl(y0); ty <= fl(y1 - 1); ty++) {
                if (!is_solid(lv_tile(L, tx, ty))) continue;
                // vertical penetration along the gravity direction
                int depth = p->flip ? (p->y + HB) - ty*BLK : (ty*BLK + BLK) - (p->y - HB);
                if (depth > 0 && depth <= STEP_ASSIST) {
                    if (p->flip) p->y = ty*BLK - HB; else p->y = ty*BLK + BLK + HB;
                    p->vy = 0; p->ground = 1; y0 = p->y - HB; y1 = p->y + HB;
                } else return (p->dead = 1);
            }
    }

    // --- vertical move
    p->ground = 0;
    p->y += p->vy;
    {
        for (int tx = fl(p->x - HB); tx <= fl(p->x + HB - 1); tx++)
            for (int ty = fl(p->y - HB); ty <= fl(p->y + HB - 1); ty++) {
                if (!is_solid(lv_tile(L, tx, ty))) continue;
                if (p->vy < 0) { p->y = ty*BLK + BLK + HB; p->ground = !p->flip; }
                else           { p->y = ty*BLK - HB;       p->ground =  p->flip; }
                p->vy = 0;
                goto done;
            }
        done:;
    }
    if (hazard_hit(L, p)) return (p->dead = 1);

    // --- pads (checked after the move, like the editor)
    {
        int padHit = -1, padType = 0;
        int x0 = p->x - HAZ, x1 = p->x + HAZ, y0 = p->y - HAZ, y1 = p->y + HAZ;
        for (int tx = fl(x0); tx <= fl(x1 - 1); tx++)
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
