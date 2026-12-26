// What the passes of base/realtime_paths.h are told about a frame.
module realtime_frame;

import pathtrace;       // PathFrame
import ways;

// Must match RealtimeFrame in realtime_paths.cpp.
public struct RealtimeFrame {
    public PathFrame paths;     // options.x: surfaces a path touches at most, limits.x: most light it may bring,
                                // z: looks aside of a mirror, w: look through mirrors
    public uint4 options;       // x: number of the frame, y: a sky ray from the visible surface, z: from later ones too,
                                // w: points on lamps that later surfaces look at; the visible one: paths.lights.candidates
    public uint4 show;          // x: debug view, y: number of pictures in the sum, 0: none is wanted. For cs_paths and cs_mirrors z: 1: two shaders
                                // share the pixels, see others_business
    public WaysRef ways;        // if things move
};

// Deliberate mistakes (--set break=N) of the passes here; 64 to 69 are in
// denoise.slang. None changes what memory is read or how long a loop runs.
public static const uint kColorForgotten = 60, kFrozenNoise = 61, kSunByPathToo = 62, kSkyTwice = 63, kKeptAlone = 140,
                         kEndedUnpaid = 142,     // 141: lights.slang
                         kPaneAdds = 195,        // what a pane mirrors is added, and nothing taken from behind it (196: denoise.slang)
                         kLaterForget = 197,     // only the eye sees panes, no later ray does
                         kRingsBlurred = 206,    // rings are softened by neighbours who look elsewhere
                         kLooksAtOnePixel = 177, // a look aside reads one pixel, whatever it stands for
                         kLooksReachBack = 178,  // or so many that those far out reach back over the middle
                         kNobodysPixel = 853,    // of two shaders that share the picture neither takes what lies under the open sky
                         kNoAirInMirrors = 1000, // the way from a mirror to what it shows leads through nothing
                         kLampInItsOwnLight = 223;   // a lamp that moves is said to cast a shadow wherever its far side was asked for light
