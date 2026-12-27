// What does not change during a frame, for every pass of the model scene.
module model_frame;

import aged;
import air_near;
import cloud_shade;
import gbuffer;
import motion;
import rain_data;
import water;

// Must match FrameData in model_frame.h.
public struct FrameData {
    public float4x4 view_proj;
    public ViewRays view;
    public float4 to_sun;            // xyz: unit vector, w: the sun's apparent radius, as a tangent
    public float4 sun_light;         // rgb: light arriving from the sun, w: strength of the sky
    public uint4 options;            // x: debug view, y: shadow rays per pixel, z: deliberate mistake, w: another number, other random numbers
    public MotionCamera motion;
    public float4 jitter;            // xy: of view_proj and view, in pixels; z: added to the texture level; w: over how much of a pixel the shine of round things is spread, 0: not at all
    public float4 night_zenith, night_horizon, night_ground;   // rgb: SkyColours in night_sky.h, by night
    public Rain rain;
    public AgeRef age;               // how used things look
    public Water* water;             // the pool, if there is one:
    public uint2 pool;               // then x is 1
    public AirNear air;              // between the camera and what it sees
    public CloudShade shade;         // where clouds take the sun away
};
