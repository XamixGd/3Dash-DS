// Level solvability checker: breadth-first search over every possible jump-button timing, using the
// exact same physics (source/phys.h) as the game.
//   verify <level.bin>   check one generated level
//   verify --all         check every level compiled from Levels/*.c (needs build/level_registry.c)
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "levelconv.h"
typedef struct { int x, y, vy, flip, ship, ground, held, lastOrb, lastPad, wave, mini, spd; } S;
#define MK(p) (S){ (p).x, (p).y, (p).vy, (p).flip, (p).ship, (p).ground, (p).held, (p).lastOrb, (p).lastPad, (p).wave, (p).mini, (p).spd }
static int cmp(const void *a, const void *b) { return memcmp(a, b, sizeof(S)); }
static int check(const Level *L, int *failx) {
    Player p0; phys_init(&p0);
    int cap = 1 << 20;
    S *cur = malloc(sizeof(S) * cap), *nxt = malloc(sizeof(S) * cap);
    int nc = 1, frame = 0, maxn = 0;
    memset(&cur[0], 0, sizeof(S));
    cur[0] = MK(p0);
    int endx = L->endx * BLK, bestx = 0;
    while (nc > 0) {
        for (int i = 0; i < nc; i++) { if (cur[i].x >= endx) { free(cur); free(nxt); return frame; } if (cur[i].x > bestx) bestx = cur[i].x; }
        int nn = 0;
        for (int i = 0; i < nc; i++)
            for (int h = 0; h < 2; h++) {
                Player p = { cur[i].x, cur[i].y, cur[i].vy, cur[i].flip, cur[i].ship, cur[i].ground, cur[i].held, cur[i].lastOrb, cur[i].lastPad, 0, 0, cur[i].wave, cur[i].mini, cur[i].spd };
                if (phys_step(&p, L, h)) continue;
                if (nn < cap) { memset(&nxt[nn], 0, sizeof(S)); nxt[nn++] = MK(p); }
            }
        qsort(nxt, nn, sizeof(S), cmp);
        int m = 0;
        for (int i = 0; i < nn; i++) if (i == 0 || memcmp(&nxt[i], &nxt[i-1], sizeof(S))) nxt[m++] = nxt[i];
        S *t = cur; cur = nxt; nxt = t; nc = m; if (m > maxn) maxn = m;
        frame++;
    }
    *failx = bestx / BLK; free(cur); free(nxt); return -1;
}
#ifdef VERIFY_REGISTRY
extern const LevelData *const g_levels[]; extern const int g_level_count;
#endif
int main(int argc, char **argv) {
#ifdef VERIFY_REGISTRY
    if (argc > 1 && !strcmp(argv[1], "--all")) {
        int bad = 0;
        for (int i = 0; i < g_level_count; i++) {
            Level L; level_build(g_levels[i], &L);
            int fx = 0, fr = check(&L, &fx);
            if (fr >= 0) printf("OK    %-14s width=%d  end=%d  difficulty~%d\n", g_levels[i]->name, L.w, L.endx, level_difficulty(g_levels[i]));
            else { printf("FAIL  %-14s no way past x=%d (end=%d)\n", g_levels[i]->name, fx, L.endx); bad++; }
        }
        return bad ? 1 : 0;
    }
#endif
    FILE *f = fopen(argv[1], "rb"); if (!f) return 2;
    unsigned char hdr[4]; fread(hdr, 1, 4, f);
    int w = hdr[0] | hdr[1] << 8, endx = hdr[2] | hdr[3] << 8;
    unsigned char *d = malloc(w * LVL_H), *r = malloc(w * LVL_H);
    fread(d, 1, w * LVL_H, f); fread(r, 1, w * LVL_H, f); fclose(f);
    Level L = { d, r, w, endx };
    int fx = 0, fr = check(&L, &fx);
    if (fr >= 0) { printf("OK frames=%d\n", fr); return 0; }
    printf("FAIL %d\n", fx); return 1;
}
