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
    float beat[4] = {0, 9, 0, 0};    // the beat: how strong just now, how long since it struck, how hard it struck
};
