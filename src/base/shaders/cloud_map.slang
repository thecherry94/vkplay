// Where a direction lies on the map of the clouds (base/clouds.h). The map is a square: its middle is straight up, its whole edge the horizon. Clouds are smallest
// near the horizon, and there the map is finest. With rows and columns, as on a globe, most of the texels would lie overhead. (Gran Turismo 7, 2023.)
// base/clouds.cpp has both functions in C++: change them together.
module cloud_map;

static const float PI = 3.14159265358979;
static const float FINER = 1.5;           // 1: rings evenly far apart; 2: all of it for the horizon, and coarse overhead

// book-begin: square
// From direction to place, both from 0 to 1. d need not have length 1; d.y >= 0.
public float2 cloud_map_place(float3 d)
{
    const float around = length(d.xz), ring = pow(atan2(around, max(d.y, 0)) / (0.5 * PI), FINER);
    const float turn = around > 0 ? atan2(d.x, -d.z) / (0.5 * PI) : 0, side = round(turn), along = 2 * (turn - side);     // which of the four sides, and where on it: -1 to 1
    const float2 p = float2(along, -1) * ring;
    const int quarter = (int(side) + 4) & 3;
    return 0.5 + 0.5 * (quarter == 0 ? p : quarter == 1 ? float2(-p.y, p.x) : quarter == 2 ? -p : float2(p.y, -p.x));
}
// And back.
public float3 cloud_map_direction(float2 place)
{
    const float2 p = 2 * place - 1, a = abs(p);
    const float ring = max(max(a.x, a.y), 1e-6);
    const float turn = a.x > a.y ? (p.x > 0 ? 1 + 0.5 * p.y / ring : -1 - 0.5 * p.y / ring) : (p.y < 0 ? 0.5 * p.x / ring : 2 - 0.5 * p.x / ring);
    const float down = 0.5 * PI * pow(ring, 1 / FINER), bearing = 0.5 * PI * turn;
    return float3(sin(down) * sin(bearing), cos(down), -sin(down) * cos(bearing));
}
// book-end: square
