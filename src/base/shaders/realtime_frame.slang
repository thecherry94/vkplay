// What the passes of base/realtime_paths.h are told about a frame.
module realtime_frame;

import pathtrace;       // PathFrame

// Must match RealtimeFrame in realtime_paths.cpp.
public struct RealtimeFrame {
    public PathFrame paths;     // options.x: surfaces a path touches at most, limits.x: most light it may bring
    public uint4 options;       // x: number of the frame, y: random numbers (NoisePattern), z: a sky ray from
                                //   the visible surface, w: rays to the lights from each later surface
    public uint4 show;          // x: debug view, y: number of pictures in the sum, 0: none is wanted
};

// Deliberate mistakes (--set break=N) of the passes here; 64 to 69 are in
// denoise.slang. None changes what memory is read or how long a loop runs.
public static const uint kColorForgotten = 60, kFrozenNoise = 61, kSunByPathToo = 62, kSkyTwice = 63;
