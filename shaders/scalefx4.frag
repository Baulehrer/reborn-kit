// ScaleFX by Sp00kyFox, 2016-03-30, step 4 of 4, adapted to GLSL 3.30.
//
// Copyright (c) 2016 Sp00kyFox - ScaleFX@web.de
//
// Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated
// documentation files (the "Software"), to deal in the Software without restriction, including without limitation the
// rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to
// permit persons to whom the Software is furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all copies or substantial portions of the
// Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE
// WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
// COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
// OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
in vec2 uv;
out vec4 result;
uniform sampler2D source;
vec4 at(int x, int y) {
    ivec2 size = textureSize(source, 0);
    ivec2 cell = min(ivec2(uv * vec2(size)), size - 1);
    return texelFetch(source, clamp(cell + ivec2(x, y), ivec2(0), size - 1), 0);
}
uniform sampler2D original;
vec4 remainder_(vec4 a, float b)
{
    vec4 c = fract(abs(a/b))*abs(b);
    return sign(a)*c;
}

// extract corners
vec4 loadCrn(vec4 x){
    return floor(remainder_(x*80.0 + 0.5, 9.0));
}

// extract mids
vec4 loadMid(vec4 x){
    return floor(remainder_(x*8.888888 + 0.055555, 9.0));
}

void main()
{

    /*    grid        corners        mids

          B        x   y            x
        D E F                w   y
          H        w   z            z
    */

    // read data
    vec4 E = at(0, 0);

    // extract data
    vec4 crn = loadCrn(E);
    vec4 mid = loadMid(E);

    // determine subpixel
    vec2 fp = floor(3.0 * fract(uv * vec2(textureSize(source, 0))));
    float  sp = fp.y == 0.0 ? (fp.x == 0.0 ? crn.x : fp.x == 1.0 ? mid.x : crn.y) : (fp.y == 1.0 ? (fp.x == 0.0 ? mid.w : fp.x == 1.0 ? 0.0 : mid.y) : (fp.x == 0.0 ? crn.w : fp.x == 1.0 ? mid.z : crn.z));

    // 0 = E, 1 = D, 2 = D0, 3 = F, 4 = F0, 5 = B, 6 = B0, 7 = H, 8 = H0
    ivec2 step_ = sp == 0.0 ? ivec2(0, 0) : sp == 1.0 ? ivec2(-1, 0) : sp == 2.0 ? ivec2(-2, 0) : sp == 3.0 ? ivec2(1, 0)
                : sp == 4.0 ? ivec2(2, 0) : sp == 5.0 ? ivec2(0, -1) : sp == 6.0 ? ivec2(0, -2) : sp == 7.0 ? ivec2(0, 1)
                                                                                                         : ivec2(0, 2);
    ivec2 size = textureSize(original, 0);
    ivec2 cell = min(ivec2(uv * vec2(size)), size - 1);
    result = vec4(texelFetch(original, clamp(cell + step_, ivec2(0), size - 1), 0).rgb, 1.0);
}
