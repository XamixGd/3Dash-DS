#include "levelconv.h"
static unsigned char grid_d[LV_MAXW * LVL_H];
static unsigned char grid_r[LV_MAXW * LVL_H];
#define MAXCHG 96
static unsigned short chg_x[MAXCHG], chg_c[MAXCHG]; static unsigned char chg_w[MAXCHG];

void level_build(const LevelData *ld, Level *out) {
    int maxx = 0, nchg = 0;
    for (int i = 0; i < LV_MAXW * LVL_H; i++) { grid_d[i] = 0; grid_r[i] = 0; }
    for (int i = 0; i < ld->objectCount; i++) {
        const LevelObject *o = &ld->objects[i];
        if (o->type == 0 || o->x >= LV_MAXW || o->y >= LVL_H) continue;
        if (o->type == OBJ_BG_CHANGER || o->type == OBJ_GROUND_CHANGER) {     // invisible colour triggers (colour in 'rotation')
            if (nchg < MAXCHG) { chg_x[nchg] = o->x; chg_w[nchg] = o->type == OBJ_GROUND_CHANGER; chg_c[nchg] = (unsigned short)o->rotation & 0x7FFF; nchg++; }
            if (o->x > maxx) maxx = o->x;
            continue;
        }
        int idx = o->x * LVL_H + o->y;
        int rot = ((o->rotation % 360) + 360) % 360;
        grid_d[idx] = o->type;
        grid_r[idx] = (unsigned char)(((rot + 45) / 90) & 3);
        if (o->x > maxx) maxx = o->x;
    }
    for (int i = 1; i < nchg; i++) {                                            // keep the triggers sorted by x
        unsigned short x = chg_x[i], cc = chg_c[i]; unsigned char w = chg_w[i]; int j = i - 1;
        while (j >= 0 && chg_x[j] > x) { chg_x[j + 1] = chg_x[j]; chg_c[j + 1] = chg_c[j]; chg_w[j + 1] = chg_w[j]; j--; }
        chg_x[j + 1] = x; chg_c[j + 1] = cc; chg_w[j + 1] = w;
    }
    out->nchg = nchg; out->chg_x = chg_x; out->chg_w = chg_w; out->chg_c = chg_c;
    int endx = ld->endLineX ? ld->endLineX : maxx + 4;
    int w = (maxx > endx ? maxx : endx) + 8;
    if (w > LV_MAXW) w = LV_MAXW;
    out->d = grid_d; out->r = grid_r; out->w = w; out->endx = endx;
}

int level_difficulty(const LevelData *ld) {
    int score = 0, endx = ld->endLineX ? ld->endLineX : 1;
    for (int i = 0; i < ld->objectCount; i++) {
        switch (ld->objects[i].type) {
        case OBJ_SPIKE: score += 4; break;
        case OBJ_SAW: case OBJ_FARAFLUID_SAW: score += 6; break;
        case OBJ_GROUND_SPIKE: score += 3; break;
        case OBJ_ORB_YELLOW: case OBJ_ORB_BLUE: case OBJ_ORB_GREEN: case OBJ_ORB_PINK: score += 6; break;
        case OBJ_PAD_YELLOW: case OBJ_PAD_BLUE: case OBJ_PAD_RED: case OBJ_PAD_PINK: score += 2; break;
        case OBJ_PORTAL_SHIP: case OBJ_GRAV_YELLOW: score += 1; break;
        case OBJ_PORTAL_WAVE: score += 4; break;
        default: break;
        }
    }
    int d = score * 10 / (endx > 20 ? endx : 20);       // "danger per 10 blocks"
    return d < 6 ? 0 : d < 10 ? 1 : d < 14 ? 2 : d < 18 ? 3 : d < 24 ? 4 : 5;
}
