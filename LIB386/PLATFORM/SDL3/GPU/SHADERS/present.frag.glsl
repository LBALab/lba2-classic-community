#version 450
layout(set = 2, binding = 0) uniform sampler2D uTex;
layout(set = 2, binding = 1) uniform sampler2D uPalette;
layout(std140, set = 3, binding = 0) uniform PresentParams {
    int   uIndexed;   /* 0 = ARGB staging, 1 = R8 palette indices */
    int   uLinear;    /* 0 = nearest, 1 = bilinear (R8: 4 taps + LUT) */
    float uOpaqueX0;  /* modal full-2D UI rect, engine pixels */
    float uOpaqueY0;
    float uOpaqueX1;  /* x1 <= x0 or y1 <= y0 → inactive */
    float uOpaqueY1;
    float uSizeX;     /* present texture size in engine pixels */
    float uSizeY;
    float uBarsTop;    /* cutscene bars: rows above this one */
    float uBarsBottom; /* and from this one on */
};
layout(location = 0) in vec2 vTexCoord;
layout(location = 0) out vec4 FragColor;

vec4 paletteLookup(float idx) {
    return texture(uPalette, vec2((idx + 0.5) / 256.0, 0.5));
}

/* Where index 0 / alpha 0 presents opaque black, as on software: the modal
   full-2D UI rect, and the cutscene bars' rows. */
bool opaqueAt(vec2 p) {
    return (uOpaqueX1 > uOpaqueX0 && uOpaqueY1 > uOpaqueY0 &&
            p.x >= uOpaqueX0 && p.x < uOpaqueX1 &&
            p.y >= uOpaqueY0 && p.y < uOpaqueY1) ||
           p.y < uBarsTop || p.y >= uBarsBottom;
}

/* One texel of the R8 index page, resolved through the LUT, then the opaque
   rule: index 0 / alpha 0 inside the rect or the bars presents opaque black
   like the software present (patch-then-filter, matching a CPU patch of the
   ARGB staging before hardware bilinear). */
vec4 indexedTexel(ivec2 p) {
    /* texelFetch ignores the sampler's clamp, and the bilinear taps reach one
       texel past each edge: clamp first, as GL's indexedTexel does. */
    p = clamp(p, ivec2(0), ivec2(int(uSizeX), int(uSizeY)) - 1);
    float idx = texelFetch(uTex, p, 0).r * 255.0;
    vec4 color = paletteLookup(idx);
    if (color.a == 0.0 && opaqueAt(vec2(p)))
        return vec4(0.0, 0.0, 0.0, 1.0);
    return color;
}

void main() {
    vec4 color;
    if (uIndexed == 0) {
        color = texture(uTex, vTexCoord);
        /* ARGB path: the opaque rule is applied here, so the console/touch
           frame still gets opaque black on alpha 0 before the blend (nearest
           path; bilinear ARGB still filters first — that path is the rare
           needsArgb fallback). */
        vec2 pixel = vTexCoord * vec2(uSizeX, uSizeY);
        if (color.a < 1.0 && opaqueAt(pixel))
            color = vec4(color.rgb * color.a, 1.0);
    } else if (uLinear != 0) {
        vec2 texel = vTexCoord * vec2(uSizeX, uSizeY) - 0.5;
        ivec2 base = ivec2(floor(texel));
        vec2 f = fract(texel);
        vec4 c00 = indexedTexel(base);
        vec4 c10 = indexedTexel(base + ivec2(1, 0));
        vec4 c01 = indexedTexel(base + ivec2(0, 1));
        vec4 c11 = indexedTexel(base + ivec2(1, 1));
        color = mix(mix(c00, c10, f.x), mix(c01, c11, f.x), f.y);
    } else {
        ivec2 p = ivec2(floor(vTexCoord * vec2(uSizeX, uSizeY)));
        color = indexedTexel(p);
    }
    FragColor = color;
}
