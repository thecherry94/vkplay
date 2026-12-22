// What does not change during a frame, for every pass of the model scene.
module model_frame;

import gbuffer;

// Must match FrameData in model_scene.cpp.
public struct FrameData {
    public float4x4 view_proj;
    public ViewRays view;
    public float4 to_sun;            // xyz: unit vector, w: the sun's apparent radius, as a tangent
    public float4 sun_light;         // rgb: light arriving from the sun, w: strength of the sky
    public uint4 options;            // x: debug view, y: shadow rays per pixel, z: deliberate mistake
};
