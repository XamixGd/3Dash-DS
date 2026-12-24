// secret: reached with the easter egg in the level select (hidden from the list)
// difficulty: 0
#include "LevelFormat.h"

static const LevelObject Secret_objects[] = {
    { 3 /* SPIKE */, 14, 0, 0 },
    { 3 /* SPIKE */, 22, 0, 0 },
    { 3 /* SPIKE */, 23, 0, 0 },
    { 1 /* BLOCK */, 31, 0, 0 },
    { 1 /* BLOCK */, 32, 0, 0 },
    { 1 /* BLOCK */, 33, 0, 0 },
    { 3 /* SPIKE */, 38, 0, 0 },
    { 3 /* SPIKE */, 45, 0, 0 },
    { 3 /* SPIKE */, 46, 0, 0 },
    { 3 /* SPIKE */, 47, 0, 0 },
    { 1 /* BLOCK */, 56, 0, 0 },
    { 1 /* BLOCK */, 57, 0, 0 },
    { 3 /* SPIKE */, 62, 0, 0 },
    { 16 /* END_LINE */, 74, 4, 90 },
};

const LevelData SusConfusion = {
    .name = "Sus Confusion",
    .audioId = AUDIO_SUS_CONFUSION,
    .bgColor16 = 0x6BE2,
    .groundColor16 = 0x4EC1,
    .endLineX = 74,
    .bgTexture = "3Dash-DS/Graphics/SkyBox3.png",
    .groundTexture = "3Dash-DS/Graphics/Ground2.png",
    .objectCount = 14,
    .objects = Secret_objects
};
