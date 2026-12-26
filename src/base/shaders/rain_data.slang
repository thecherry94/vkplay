// What shaders are told about the rain, and where it can fall. For the streaks
// (rain.slang) and the rings on puddles (rain_rings.slang).
module rain_data;

// Must match RainSquare in base/rain_map.h.
public struct RainSquare {
    public float height;        // of the highest surface over it
    public uint packed;         // shelter: 16 bits, foot: 8, lid: 8, see there
};
public float square_shelter(RainSquare s) { return float(s.packed & 0xffff) * (1.5 / 65535); }
public float square_foot(RainSquare s) { return float(s.packed >> 16 & 0xff) * (0.4 / 255); }
// The height of what keeps rain out below the roof: of a lintel, or of the
// ceiling of a room, which no gust gets into.
public float square_lid(RainSquare s) { return s.height - float(s.packed >> 24 & 0x7f) * 0.1; }
public bool square_indoors(RainSquare s) { return s.packed >> 31 != 0; }
// Must match RainData in base/rain_data.h.
public struct Rain {
    public float amount;        // 0: none, 1: heavy
    public float clock;         // seconds; starts again after 256
    public uint mistake;
    public uint parts;          // of what falls: 1 streaks, 2 splashes, 4 drips (rain.slang)
    public float2 corner;       // the map from above (base/rain_map.h): x and z of its first square
    public float per_metre;     // squares per metre
    public float wet;           // surfaces that rain reaches: 0: dry, 1: soaked (wet.slang)
    public uint2 size;          // squares along x and z
    public RainSquare* squares; // rows along x, one after the other
};

// Whether a drop is still falling at this place, or has met something above it.
public bool open_to_sky(Rain r, float3 at)
{
    const float2 place = (at.xz - r.corner) * r.per_metre;
    if (!(all(place >= 0) && all(place < float2(r.size)))) return false;
    const uint2 square = min(uint2(place), r.size - 1);
    return at.y > r.squares[square.y * r.size.x + square.x].height - 0.03;
}

// Whether daylight gets there without much in its way: nothing is above, or one stands less than a metre deep under an edge and not in a room. Where the
// map ends there are no houses.
public bool mostly_open(Rain r, float3 at)
{
    const float2 place = (at.xz - r.corner) * r.per_metre;
    if (r.size.x == 0 || !(all(place >= 0) && all(place < float2(r.size)))) return true;
    const uint2 square = min(uint2(place), r.size - 1);
    const RainSquare s = r.squares[square.y * r.size.x + square.x];
    return at.y > s.height - 0.3 || (square_shelter(s) < 1 && !(square_indoors(s) && at.y < square_lid(s)));
}

// How high the highest thing is there; far below everything if there is none.
public float highest_at(Rain r, float2 at)
{
    const float2 place = (at - r.corner) * r.per_metre;
    if (!(all(place >= 0) && all(place < float2(r.size)))) return -1e9;
    const uint2 square = min(uint2(place), r.size - 1);
    return r.squares[square.y * r.size.x + square.x].height;
}

// 32 random bits for a square of the ground and a number, or three random numbers
// from 0 to 1. From whole numbers only, so that every GPU finds the same.
public uint rain_bits(int2 square, uint number)
{
    uint h = uint(square.x) * 0x8da6b343u ^ uint(square.y) * 0xd8163841u ^ number * 0xcb1ab31fu;
    h = (h ^ (h >> 15)) * 0x2c1b3c6du;
    h = (h ^ (h >> 12)) * 0x297a2d39u;
    return h ^ h >> 15;
}
public float3 rain_random(int2 square, uint number)
{
    const uint h = rain_bits(square, number);
    return float3(h & 2047, h >> 11 & 2047, h >> 22) * float3(1.0 / 2048, 1.0 / 2048, 1.0 / 1024);
}
