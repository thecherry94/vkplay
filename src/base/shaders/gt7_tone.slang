// The tone curve of Gran Turismo 7, for a normal screen. Kenichiro Yasutomi, Kentaro Suzuki and Hajime Uchimura, "Driving Toward
// Reality", SIGGRAPH 2025 (https://blog.selfshadow.com/publications/s2025-shading-course/). Shortened from their sample code, which
// comes with this licence:
//
// MIT License. Copyright (c) 2025 Polyphony Digital Inc.
// Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation
// files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify,
// merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished
// to do so, subject to the following conditions: The above copyright notice and this permission notice shall be included in all copies
// or substantial portions of the Software. THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED,
// INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT
// SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT
// OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
module gt7_tone;

// They count light in hundreds of candela per square metre and take white paper on a normal screen for 250. Our 1 is that paper.
static const float kPeak = 2.5;
static const float kPeakIntensity = 0.602559;        // of a white this bright: `intensity` below

// From the colours of our screens to the wider ones in which the curve works, and back.
static const float3x3 kToWide = float3x3(0.627404, 0.329283, 0.043313, 0.069097, 0.919540, 0.011362, 0.016391, 0.088013, 0.895595);
static const float3x3 kFromWide = float3x3(1.660490, -0.587641, -0.072850, -0.124550, 1.132900, -0.008349, -0.018150, -0.100579, 1.118730);
// To what the three kinds of cones in an eye see, and back (ITU-R BT.2100).
static const float3x3 kToCones = float3x3(1688, 2146, 262, 683, 2951, 462, 99, 309, 3688) / 4096;
static const float3x3 kFromCones = float3x3(3.43661, -2.50645, 0.0698454, -0.79133, 1.9836, -0.192271, -0.0259499, -0.0989137, 1.12486);

// Light to a number whose equal steps look equally large, and back (SMPTE ST 2084, up to 10000 candela).
float3 to_steps(float3 light)
{
    const float3 m = pow(max(light, 0) / 100, 0.1593017578125);
    return pow((0.8359375 + 18.8515625 * m) / (1 + 18.6875 * m), 78.84375);
}
float3 from_steps(float3 steps)
{
    const float3 p = pow(saturate(steps), 1 / 78.84375);
    return 100 * pow(max(p - 0.8359375, 0) / (18.8515625 - 18.6875 * p), 1 / 0.1593017578125);
}
float3 cones(float3 wide) { return to_steps(mul(kToCones, wide)); }

// book-begin: gt7
// Straight in the middle, a toe that darkens the shadows a little, and from 0.444 of the peak on a shoulder that never quite gets there.
float3 bend_each(float3 c)
{
    const float middle = 0.538, k = 0.741333;
    const float3 t = saturate(c / middle), straight = t * t * (3 - 2 * t);
    const float3 toe = middle * pow(c / middle, 1.28);
    const float3 shoulder = kPeak * (0.444 + k - k * exp(0.444 / k - c / (k * kPeak)));
    return select(c < 0.444 * kPeak, lerp(toe, c, straight), shoulder);
}

// Two pictures are mixed. In one red, green and blue bend each by itself: a fire turns yellow, as on film. The other takes only its
// brightness from that and keeps the hue, until it is so bright that all colour has to go.
public float3 gran_turismo(float3 c)
{
    const float3 wide = max(mul(kToWide, min(c, 1000) * kPeak), 0);
    const float3 each = bend_each(wide);
    const float3 seen = cones(wide), bent = cones(each);
    const float before = 0.5 * (seen.x + seen.y), intensity = 0.5 * (bent.x + bent.y);
    const float colour = 1 - smoothstep(0.98, 1.16, before / kPeakIntensity);
    const float t = colour * dot(seen, float3(6610, -13613, 7003)) / 4096, p = colour * dot(seen, float3(17933, -17390, -543)) / 4096;
    const float3 same_hue = max(mul(kFromCones, from_steps(intensity + float3(0.00860904 * t + 0.11103 * p, -0.00860904 * t - 0.11103 * p, 0.560031 * t - 0.320627 * p))), 0);
    return mul(kFromWide, min(lerp(each, same_hue, 0.6), kPeak)) / kPeak;
}
// book-end: gt7
