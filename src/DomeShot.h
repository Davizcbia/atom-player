#pragma once

// One picture's numbers; DomeDirector makes them out of the music.
struct DomeShot {
    enum Which { None, Gate, Vault, Giant, Bolt, Pillars, Cocoon, Gates, Crater, Silk, Lamps, Planets, Neon, Nave, Fire, Portal, Many };
    int which = None;
    double t = 0;
    float dt = 1 / 60.f;             // the picture before was so long ago
    float eye[3] = {}, turn[2] = {}; // how far the camera has gone from where the recordings were made; turned by hand (radians)
    float zoom = 1, horizon = 540;
    float aim[2] = {0, 14};          // the camera may go aside, but it looks at this: how far to the side, how far away. It stays in the middle of the picture
    float fx[8][4] = {};             // see shaders/dm_*.comp
    float tone[4][3] = {{1.f, .005f, .006f}, {1.f, .17f, .010f}, {1.f, .66f, .16f}, {1.f, .97f, 1.f}};
    float lamp[8][4] = {}, glow[8][4] = {};
    float haze[3] = {}, bloom = .10f, fade = 1, grains = 1;
    float gate[4] = {1, 1, 1, 0};    // what is lit: the solid lights, their light in the air, the grains (these follow a sixtieth of a second later); how white the grains are
    float pass = 0, dive = 0;        // it has just come out of another place without going black: what is left of that, from 1 to 0; how far that comes at us meanwhile
    float open = 1, over = 0;        // how far it has opened out of the middle (1: all of it); what is round it meanwhile: 0 black, 1 the scene before
    float hat = 0;                   // a hat: single grains flash up
    float beat2[4] = {9, 0, .06f, .21f}; // the drum before it: how long since, how hard; how long the grains take to fly out, and to come back
    float beat[4] = {0, 9, 0, 0};    // the beat: how strong just now, how long since it struck, how hard it struck
};
