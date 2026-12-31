// For each scene, in the order of Scene (then the first egg's film, the phoenix and Go Back): thousands of particles beyond which it gains nothing or loses
// its look (sheets at 600 and 2400 thousand, 2026-12-25). 1200: a picture made of grains one should still see, or mostly light that is no particles;
// 900: things one sees one by one (paper, sparks), which would crowd; 2400: lines, nets and spirals, which only get finer.
constexpr float kMost[Pace::kPlaces] = {
    1200, 1200, 1200, 2400, 1800, 2400, 2400, 2400, 2400, 2400, 1800,  900, // form drift shatter arch sand threads bowl strings rings dome fountain confetti
    1200, 1200, 1200, 1200, 1200, 1200, 1200, 1200, 2400, 1200,  800, 1200, // plumes mark stars beams nebula speakers orbs eye land lamps screens warp
    1800, 1800, 2400, 1800, 1200, 1200, 2400, 1200, 2400,  900, 2400, 2400, // halo hole galaxy burst aurora feathers rope nodes current shell field arcs
    600, 600, 600, 600, 600, 600, 600, 600, 600, 600, 600, 600, 600, 600, 600, // gate vault giant bolt pillars cocoon gates crater silk lantern planets neon nave fire portal: their own grains, this number says how many of them
    600, 600, 600};
// Most scenes share one light among all their particles. In these each has its own, so with more of them each is given less (their number to this power).
constexpr float kDims[kScenes] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -0.1f,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0.5f, 0.8f, 0.1f, 0.95f, 1.f, 0.35f, 1.f,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
