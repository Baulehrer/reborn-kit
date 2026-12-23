// ScaleFX by Sp00kyFox, 2016-03-30, step 1 of 4, adapted to GLSL 3.30.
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
float eq(vec3 A, vec3 B)
    {
        float  r = 0.5 * (A.r + B.r);
        vec3 d = A - B;
        vec3 c = vec3(2.0 + r, 4.0, 3.0 - r);

        return 1.0 - sqrt(dot(c*d, d)) / 3.0;
    }
void main()
{
    /*    grid        metric

        A B C        x y z
          E F          o w
    */

    // read texels
    vec3 A = at(-1, -1).rgb;
    vec3 B = at(0, -1).rgb;
    vec3 C = at(1, -1).rgb;
    vec3 E = at(0, 0).rgb;
    vec3 F = at(1, 0).rgb;

    // output
    result = vec4(eq(E,A), eq(E,B), eq(E,C), eq(E,F));
}
