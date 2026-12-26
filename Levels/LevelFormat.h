// Shared level format used by every Levels/*.c file (exported by the 3Dash-DS Level Editor).
#ifndef LEVEL_FORMAT_H
#define LEVEL_FORMAT_H
#include <stdint.h>
#include "AudioDatabase.h"

typedef struct {
    uint8_t type;
    uint16_t x;
    uint8_t y;          // 0 = bottom row
    int16_t rotation;   // degrees, per object
} LevelObject;

typedef struct {
    const char *name;
    AudioID audioId;
    uint16_t bgColor16;     // 16-bit RGB555
    uint16_t groundColor16; // 16-bit RGB555
    uint16_t endLineX;      // derived from END_LINE object; 0 = infinite
    const char *bgTexture;
    const char *groundTexture;
    uint16_t objectCount;
    const LevelObject *objects;
} LevelData;

// object type ids (same numbers as the editor)
enum {
    OBJ_BLOCK = 1, OBJ_BLOCKFILL, OBJ_SPIKE, OBJ_GRAV_BLUE, OBJ_GRAV_YELLOW, OBJ_PORTAL_CUBE, OBJ_PORTAL_SHIP,
    OBJ_ORB_YELLOW, OBJ_ORB_BLUE, OBJ_ORB_GREEN, OBJ_ORB_PINK,
    OBJ_PAD_YELLOW, OBJ_PAD_BLUE, OBJ_PAD_RED, OBJ_PAD_PINK, OBJ_END_LINE,
    OBJ_SAW = 17, OBJ_FARAFLUID_SAW, OBJ_CHAIN, OBJ_GROUND_SPIKE,
    OBJ_BG_CHANGER = 21,       // trigger: when the cube passes it the sky tint fades to the colour stored in 'rotation' (RGB555)
    OBJ_GROUND_CHANGER = 22,   // same for the ground tint
    OBJ_PORTAL_WAVE = 23, OBJ_PORTAL_MINI, OBJ_PORTAL_NORMAL,    // wave mode / mini size / back to normal size
    OBJ_SPEED_1X = 26, OBJ_SPEED_2X, OBJ_SPEED_3X,               // speed portals
    OBJ_SLAB = 30,
    OBJ_ORB_BLACK = 29                                           // black orb: slams the cube downwards
};
#endif
