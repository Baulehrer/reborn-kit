// ScaleFX by Sp00kyFox, 2016-03-30, step 2 of 4, adapted to GLSL 3.30.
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
#define SFX_CLR   0.60
const float THR = 1.0 - SFX_CLR;

// corner strength
vec4 str(vec4 crn, vec4 ort){
    vec4 tmp;
    tmp.x = (crn.x > THR) ? max(2.0*crn.x - (ort.x + ort.w), 0.0) : 0.0;
    tmp.y = (crn.y > THR) ? max(2.0*crn.y - (ort.y + ort.x), 0.0) : 0.0;
    tmp.z = (crn.z > THR) ? max(2.0*crn.z - (ort.z + ort.y), 0.0) : 0.0;
    tmp.w = (crn.w > THR) ? max(2.0*crn.w - (ort.w + ort.z), 0.0) : 0.0;

    return tmp;
}

// corner dominance at junctions
vec4 dom(vec3 strx, vec3 stry, vec3 strz, vec3 strw){
    vec4 res;
    res.x = max(2.0*strx.y - (strx.x + strx.z), 0.0);
    res.y = max(2.0*stry.y - (stry.x + stry.z), 0.0);
    res.z = max(2.0*strz.y - (strz.x + strz.z), 0.0);
    res.w = max(2.0*strw.y - (strw.x + strw.z), 0.0);
    return res;
}

// necessary but not sufficient junction condition for orthogonal edges
bool clear(vec2 crn, vec4 ort){
    bvec4 tmp;
    tmp.x = (crn.x <= THR || crn.x <= ort.x || crn.x <= ort.w);
    tmp.y = (crn.y <= THR || crn.y <= ort.y || crn.y <= ort.x);
    tmp.z = (crn.x <= THR || crn.x <= ort.z || crn.x <= ort.y);
    tmp.w = (crn.y <= THR || crn.y <= ort.w || crn.y <= ort.z);

    return (tmp.x && tmp.y && tmp.z && tmp.w);
}

void main()
{
    /*    grid        metric        pattern

        M A B C P    x y z        x y
        N D E F Q      o w        w z
        O G H I R
          J K L
    */

    // metric data
    vec4 A = at(-1, -1), B = at(0, -1), C = at(1, -1);
    vec4 D = at(-1, 0), E = at(0, 0), F = at(1, 0);
    vec4 G = at(-1, 1), H = at(0, 1), I = at(1, 1);
    vec4 J = at(-1, 2), K = at(0, 2), L = at(1, 2);
    vec4 M = at(-2, -1), N = at(-2, 0), O = at(-2, 1);
    vec4 P = at(2, -1), Q = at(2, 0), R = at(2, 1);

    // corner strength
    vec4 As = str(vec4(M.z, B.x, D.zx), vec4(A.yw, D.y, M.w));
    vec4 Bs = str(vec4(A.z, C.x, E.zx), vec4(B.yw, E.y, A.w));
    vec4 Cs = str(vec4(B.z, P.x, F.zx), vec4(C.yw, F.y, B.w));
    vec4 Ds = str(vec4(N.z, E.x, G.zx), vec4(D.yw, G.y, N.w));
    vec4 Es = str(vec4(D.z, F.x, H.zx), vec4(E.yw, H.y, D.w));
    vec4 Fs = str(vec4(E.z, Q.x, I.zx), vec4(F.yw, I.y, E.w));
    vec4 Gs = str(vec4(O.z, H.x, J.zx), vec4(G.yw, J.y, O.w));
    vec4 Hs = str(vec4(G.z, I.x, K.zx), vec4(H.yw, K.y, G.w));
    vec4 Is = str(vec4(H.z, R.x, L.zx), vec4(I.yw, L.y, H.w));

    // strength & dominance junctions
    vec4 jSx = vec4(As.z, Bs.w, Es.x, Ds.y), jDx = dom(As.yzw, Bs.zwx, Es.wxy, Ds.xyz);
    vec4 jSy = vec4(Bs.z, Cs.w, Fs.x, Es.y), jDy = dom(Bs.yzw, Cs.zwx, Fs.wxy, Es.xyz);
    vec4 jSz = vec4(Es.z, Fs.w, Is.x, Hs.y), jDz = dom(Es.yzw, Fs.zwx, Is.wxy, Hs.xyz);
    vec4 jSw = vec4(Ds.z, Es.w, Hs.x, Gs.y), jDw = dom(Ds.yzw, Es.zwx, Hs.wxy, Gs.xyz);

    // majority vote for ambiguous dominance junctions
    bvec4 jx;
    jx.x = jDx.x != 0.0 && jDx.x + jDx.z > jDx.y + jDx.w;
    jx.y = jDx.y != 0.0 && jDx.y + jDx.w > jDx.z + jDx.x;
    jx.z = jDx.z != 0.0 && jDx.z + jDx.x > jDx.w + jDx.y;
    jx.w = jDx.w != 0.0 && jDx.w + jDx.y > jDx.x + jDx.z;

    bvec4 jy;
    jy.x = jDy.x != 0.0 && jDy.x + jDy.z > jDy.y + jDy.w;
    jy.y = jDy.y != 0.0 && jDy.y + jDy.w > jDy.z + jDy.x;
    jy.z = jDy.z != 0.0 && jDy.z + jDy.x > jDy.w + jDy.y;
    jy.w = jDy.w != 0.0 && jDy.w + jDy.y > jDy.x + jDy.z;

    bvec4 jz;
    jz.x = jDz.x != 0.0 && jDz.x + jDz.z > jDz.y + jDz.w;
    jz.y = jDz.y != 0.0 && jDz.y + jDz.w > jDz.z + jDz.x;
    jz.z = jDz.z != 0.0 && jDz.z + jDz.x > jDz.w + jDz.y;
    jz.w = jDz.w != 0.0 && jDz.w + jDz.y > jDz.x + jDz.z;

    bvec4 jw;
    jw.x = jDw.x != 0.0 && jDw.x + jDw.z > jDw.y + jDw.w;
    jw.y = jDw.y != 0.0 && jDw.y + jDw.w > jDw.z + jDw.x;
    jw.z = jDw.z != 0.0 && jDw.z + jDw.x > jDw.w + jDw.y;
    jw.w = jDw.w != 0.0 && jDw.w + jDw.y > jDw.x + jDw.z;

    // inject strength without creating new contradictions
    bvec4 res;
    res.x = jx.z || !(jx.y || jx.w) && (jSx.z != 0.0 && (jx.x || jSx.x + jSx.z > jSx.y + jSx.w));
    res.y = jy.w || !(jy.z || jy.x) && (jSy.w != 0.0 && (jy.y || jSy.y + jSy.w > jSy.x + jSy.z));
    res.z = jz.x || !(jz.w || jz.y) && (jSz.x != 0.0 && (jz.z || jSz.x + jSz.z > jSz.y + jSz.w));
    res.w = jw.y || !(jw.x || jw.z) && (jSw.y != 0.0 && (jw.w || jSw.y + jSw.w > jSw.x + jSw.z));

    // single pixel & end of line detection
    res.x = res.x && ((jx.z) || !(res.w && res.y));
    res.y = res.y && ((jy.w) || !(res.x && res.z));
    res.z = res.z && ((jz.x) || !(res.y && res.w));
    res.w = res.w && ((jw.y) || !(res.z && res.x));

    // output
    bvec4 clr;
    clr.x = clear(vec2(D.z, E.x), vec4(A.w, E.y, D.wy));
    clr.y = clear(vec2(E.z, F.x), vec4(B.w, F.y, E.wy));
    clr.z = clear(vec2(H.z, I.x), vec4(E.w, I.y, H.wy));
    clr.w = clear(vec2(G.z, H.x), vec4(D.w, H.y, G.wy));

    vec4 low = max(vec4(E.yw, H.y, D.w), THR);

    bvec4 hori;
    hori.x = (low.x < max(D.w, A.w)) && clr.x;    // horizontal edges
    hori.y = (low.x < max(E.w, B.w)) && clr.y;    // horizontal edges
    hori.z = (low.z < max(E.w, H.w)) && clr.z;    // horizontal edges
    hori.w = (low.z < max(D.w, G.w)) && clr.w;    // horizontal edges

    bvec4 vert;
    vert.x = (low.w < max(E.y, D.y)) && clr.x;    // vertical edges
    vert.y = (low.y < max(E.y, F.y)) && clr.y;    // vertical edges
    vert.z = (low.y < max(H.y, I.y)) && clr.z;    // vertical edges
    vert.w = (low.w < max(H.y, G.y)) && clr.w;    // vertical edges

    bvec4 orient   = bvec4(A.w < D.y, B.w <= F.y, H.w < I.y, G.w <= G.y);    // orientation

    result = (vec4(res) + 2.0 * vec4(hori) + 4.0 * vec4(vert) + 8.0 * vec4(orient)) / 15.0;
}
