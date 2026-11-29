##ifdef GL_ES
#version 100
precision mediump float;
##endif
##ifdef GL_CORE
#version 110
##endif
##ifdef SDL3GPU
#version 450
/* Replicates the SW CLUT pipeline:
   1. Sample atlas  → 8-bit palette index (texel)
   2. CLUT lookup   → texel lit by gouraud intensity
   3. Palette lookup → ARGB color
   The CLUT is the full 64 KB fog table (256×256). SetCLUT selects a
   16-row block within it, but the gouraud value's high byte indexes
   into the correct rows directly. */
layout(set = 2, binding = 0) uniform sampler2D uAtlas;   /* 256×256 LUMINANCE */
layout(set = 2, binding = 1) uniform sampler2D uCLUT;    /* 256×256 LUMINANCE (fog table) */
layout(set = 2, binding = 2) uniform sampler2D uPalette; /* 256×1 ARGB (paletteLUT) */
layout(set = 2, binding = 3) uniform sampler2D uBlendSrcLog; /* full-screen RG8: R = walked source index, G = Log index */
layout(set = 2, binding = 4) uniform sampler2D uBlendDst;    /* per-sprite FBO rect copy, A = destination index */
layout(set = 2, binding = 5) uniform sampler2D uTransPal;    /* 256×256 R8 blend table: row = source, column = destination */
layout(std140, set = 3, binding = 0) uniform GpuParams {
    int   uPolyMode;      /* 0=texture 1=flat 2=gouraud 3=gouraudTable
                             4=textureNoCLUT 5=fogSmooth 6=sceneShadow
                             7=brickQuad 8=blendSprite */
    int   uAlphaMode;     /* 0=opaque 1=TRANS(semi) 2=TRAME(stipple) */
    float uFlatColor;     /* palette index (mode 1) / CLUT column (mode 3) */
    int   uBilinear;      /* 0=nearest 1=bilinear CLUT sampling */
    int   uPerspCorrect;  /* 1=perspective-correct UV/Z (types 16-24) */
    int   uChromaKey;     /* 0=off 1=discard palette index 0 (INCRUST) */
    float uCLUTBaseRow;   /* CLUT row offset for gouraud table (mode 3) */
    float uScaledFogNear; /* Fill_ScaledFogNear (fog-smooth distance, mode 5) */
    float uFogRowScale;   /* Fill_Fog_Factor / 65536 (fog-smooth, mode 5) */
    float uBrickW;        /* brick atlas width (mode 7) */
    float uBrickH;        /* brick atlas height (mode 7) */
    float uBrickPad;
    float uBlendLogW;     /* blend page width in pixels (mode 8) */
    float uBlendLogH;     /* blend page height in pixels (mode 8) */
    float uBlendDstW;     /* dst rect width in pixels (mode 8) */
    float uBlendDstH;     /* dst rect height in pixels (mode 8) */
    float uFlatRow;       /* mode 0: >= 0 pins the CLUT row, -1 = light-derived */
    float uFogRow;        /* modes 2, 4: the fog fillers' palette row, -1 = none */
    float uDither;        /* 1 = the dithered Gouraud types' ordered dither */
    float uTexOffset;     /* textured modes: the texture's start in its atlas page */
    float uGroundTile;    /* mode 0: the ground's tile size in texels, 0 = none */
};
layout(location = 0) in vec2 vTexCoord;
layout(location = 1) in vec2 vTexCoordOverW;
layout(location = 2) in float vInvW;
layout(location = 3) in float vLight;
layout(location = 4) in float vRepMask;
layout(location = 5) in float vZ;
layout(location = 6) in float vZOverW;
layout(location = 0) out vec4 FragColor;

/* Look up a palette index through the CLUT, returning the final RGBA
   color.  `palIdx` is the raw atlas texel (palette index) and
   `gouraudRow` the CLUT row selected by the gouraud intensity. */
/* The dithered Gouraud types' light row: a 4x4 ordered dither added before
   the row is taken, so a slope of light that the software's dithering
   fillers spread over neighbouring rows does not come out as hard bands. */
float bayer2(vec2 p) {
    float x = mod(p.x, 2.0);
    float y = mod(p.y, 2.0);
    return 2.0 * abs(x - y) + y;
}
float ditherAt(vec2 frag) {
    vec2 f = floor(frag);
    return (4.0 * bayer2(f) + bayer2(floor(f / 2.0)) + 0.5) / 16.0;
}
/* A texel of the polygon's texture: page[offset + wrapped index], the page
   uploaded whole and uTexOffset the texture's start in it, as the software
   reads PtrMap = page + offset. */
vec2 atlasTexel(vec2 wrapped) {
    float lin = uTexOffset + wrapped.y * 256.0 + wrapped.x;
    return vec2(mod(lin, 256.0), min(floor(lin / 256.0), 255.0));
}
/* A Gouraud light row added to `base` (a palette colour or a CLUT row): the
   software's rounding, or for the dithered types the dithered row, kept within
   the 16 the rounded one is in (a colour's ramp, a fog level's rows). */
float lightIndex(float base, float light) {
    float rounded = base + floor((light + 128.0) / 256.0);
    if (uDither < 0.5)
        return rounded;
    float dithered = base + floor((light + 128.0) / 256.0 + ditherAt(gl_FragCoord.xy));
    return min(dithered, floor(rounded / 16.0) * 16.0 + 15.0);
}
vec4 clutLookup(float palIdx, float gouraudRow) {
    vec2 cuv = vec2((palIdx + 0.5) / 256.0,
                    (gouraudRow + 0.5) / 256.0);
    float lit = texture(uCLUT, cuv).r * 255.0;
    return texture(uPalette, vec2((lit + 0.5) / 256.0, 0.5));
}
/* Bilinear CLUT sampling: sample 4 atlas texels, CLUT each one, then
   interpolate the resulting RGBA colors.  This avoids the artifact
   where hardware bilinear on palette indices produces garbage colors. */
vec4 bilinearCLUT(vec2 tc, float widthMask, float heightMask,
                  float gouraudRow) {
    float u = mod(tc.x, widthMask + 1.0);
    float v = mod(tc.y, heightMask + 1.0);
    float iu = floor(u);
    float iv = floor(v);
    float fu = u - iu;
    float fv = v - iv;
    /* The ground's texture is in tiles of uGroundTile texels, each a triangle's whole texture: the next texel is kept in its own tile (0: any other texture). */
    float iu1 = (uGroundTile > 0.5 && mod(iu, uGroundTile) > uGroundTile - 1.5) ? iu : iu + 1.0;
    float iv1 = (uGroundTile > 0.5 && mod(iv, uGroundTile) > uGroundTile - 1.5) ? iv : iv + 1.0;
    /* Wrap each of the 4 texel positions */
    vec2 p00 = vec2(mod(iu, widthMask + 1.0),
                    mod(iv, heightMask + 1.0));
    vec2 p10 = vec2(mod(iu1, widthMask + 1.0),
                    mod(iv, heightMask + 1.0));
    vec2 p01 = vec2(mod(iu, widthMask + 1.0),
                    mod(iv1, heightMask + 1.0));
    vec2 p11 = vec2(mod(iu1, widthMask + 1.0),
                    mod(iv1, heightMask + 1.0));
    /* Sample atlas → CLUT → palette for each texel */
    float t00 = texture(uAtlas, (atlasTexel(p00) + 0.5) / 256.0).r * 255.0;
    float t10 = texture(uAtlas, (atlasTexel(p10) + 0.5) / 256.0).r * 255.0;
    float t01 = texture(uAtlas, (atlasTexel(p01) + 0.5) / 256.0).r * 255.0;
    float t11 = texture(uAtlas, (atlasTexel(p11) + 0.5) / 256.0).r * 255.0;
    /* Chroma key: discard if nearest texel (p00) is index 0.
       Matches SW nearest-neighbor behaviour for INCRUST types. */
    if (uChromaKey != 0 && t00 < 0.5) discard;
    vec4 c00 = clutLookup(t00, gouraudRow);
    vec4 c10 = clutLookup(t10, gouraudRow);
    vec4 c01 = clutLookup(t01, gouraudRow);
    vec4 c11 = clutLookup(t11, gouraudRow);
    return mix(mix(c00, c10, fu), mix(c01, c11, fu), fv);
}
void main() {
    vec4 color;
    float alphaOverride = 0.0;
    /* Select perspective-corrected or affine texture/Z varyings.
       uPerspCorrect is 1 for Z-textured types (16-24), where the SW
       rasterizer divides MapU/MapV by W = 1/Z; types 8-15
       (SW POLYTEXT/POLYGTEX) interpolate affinely. The Z-buffer value
       is affine in every SW filler (Fill_ZBuf_XSlope steps it across
       the span), so vZ is never corrected. */
    vec2 tc = mix(vTexCoord, vTexCoordOverW / vInvW, float(uPerspCorrect));
    if (uPolyMode == 0) {
        /* Textured: atlas → CLUT → palette */
        tc = tc / 256.0;
        float widthMask = mod(vRepMask, 256.0);
        float heightMask = floor(vRepMask / 256.0);
        /* SW init: Fill_CurGouraudMin = (Pt_Light << 8) + 0x8000.
           The +128 (0x80) rounding bias shifts the CLUT row by 1 in some
           cases — same bias applied in polyMode 2. */
        float gouraudRow = lightIndex(uCLUTBaseRow, vLight);
        /* SW flat-textured fillers (Filler_TextureFlat / Filler_TextureZFlat)
           index the CLUT at the batch base row and never read Pt_Light, so
           uFlatRow >= 0 pins the row for those types. */
        if (uFlatRow >= 0.0) {
            gouraudRow = uFlatRow;
        }
        if (uBilinear != 0) {
            color = bilinearCLUT(tc, widthMask, heightMask, gouraudRow);
        } else {
            float wrappedU = mod(tc.x, widthMask + 1.0);
            float wrappedV = mod(tc.y, heightMask + 1.0);
            vec2 atlasUV = (atlasTexel(vec2(floor(wrappedU), floor(wrappedV))) + 0.5) / 256.0;
            float texel = texture(uAtlas, atlasUV).r * 255.0;
            /* Chroma key: atlas texel 0 = transparent (skipped by SW rasterizer
               at the Log buffer level).  Discard before CLUT so the fog table
               cannot remap index 0 to an opaque value.
               Only INCRUST types (12-15, 20-23) have chroma key; non-INCRUST
               types (8-11, 16-19, 24) write all texels including index 0. */
            if (uChromaKey != 0 && texel < 0.5) discard;
            color = clutLookup(texel, gouraudRow);
        }
    } else if (uPolyMode == 1) {
        /* Flat solid: single palette color */
        float palIdx = uFlatColor;
        color = texture(uPalette,
                 vec2((palIdx + 0.5) / 256.0, 0.5));
    } else if (uPolyMode == 2) {
        /* Gouraud (types 4/5): palette = (color + (light+128)/256).
           SW init: Fill_CurGouraudMin = (Pt_Light << 8) + 0x8000 + (color << 16).
           The +0x8000 rounding bias means the palette index is
           (color + (Pt_Light + 128) / 256), not (color + Pt_Light / 256). */
        float palIdx = mod(lightIndex(uFlatColor, vLight), 256.0);
        if (uFogRow >= 0.0)
            palIdx = floor(texture(uCLUT, vec2((palIdx + 0.5) / 256.0, (uFogRow + 0.5) / 256.0)).r * 255.0 + 0.5);
        color = texture(uPalette,
                 vec2((palIdx + 0.5) / 256.0, 0.5));
    } else if (uPolyMode == 4) {
        /* Texture without CLUT (types 8 and 12):
           SW Filler_Texture / Filler_TextureChromaKey writes texel as palette
           index directly (*line = texel).  No CLUT lookup — the atlas texel
           IS the palette index.  Chroma key controlled by uChromaKey. */
        tc = tc / 256.0;
        float widthMask = mod(vRepMask, 256.0);
        float heightMask = floor(vRepMask / 256.0);
        float wrappedU = mod(tc.x, widthMask + 1.0);
        float wrappedV = mod(tc.y, heightMask + 1.0);
        vec2 atlasUV = (atlasTexel(vec2(floor(wrappedU), floor(wrappedV))) + 0.5) / 256.0;
        float palIdx = texture(uAtlas, atlasUV).r * 255.0;
        /* Chroma key: atlas texel 0 = transparent.
           Only INCRUST types have chroma key. */
        if (uChromaKey != 0 && palIdx < 0.5) discard;
        if (uFogRow >= 0.0)
            palIdx = floor(texture(uCLUT, vec2((floor(palIdx + 0.5) + 0.5) / 256.0, (uFogRow + 0.5) / 256.0)).r * 255.0 + 0.5);
        color = texture(uPalette,
                 vec2((palIdx + 0.5) / 256.0, 0.5));
    } else if (uPolyMode == 5) {
        /* Texture Z Fog Smooth (type 24, e.g. sea/sky):
           SW Filler_TextureZFogSmoothZBuf / ...NZW use a fixed CLUT base
           (PtrCLUTFog + 12*256) plus a per-pixel distance-based fog row,
           IGNORING Pt_Light entirely.  Replicating the SW math:
           zBufVal = interpolated Pt_ZO (the batch aZ)
           fogDist = max(zBufVal - Fill_ScaledFogNear, 0)
           fogRow  = (fogDist * Fill_Fog_Factor) >> 8, masked & 0xF000
           CLUT index = PtrCLUTFog + 12*256 + fogRow + texel
           As a CLUT row: (12*256 + fogRow)/256 = 12 + fogRow/256, where
           fogRow/256 = ((fogDist * Fill_Fog_Factor) >> 16) & 0xF0.
           uFogRowScale = Fill_Fog_Factor / 65536, so
           floor(zDist * uFogRowScale) = (fogDist * Fill_Fog_Factor) >> 16. */
        tc = tc / 256.0;
        float widthMask = mod(vRepMask, 256.0);
        float heightMask = floor(vRepMask / 256.0);
        float wrappedU = mod(tc.x, widthMask + 1.0);
        float wrappedV = mod(tc.y, heightMask + 1.0);
        vec2 atlasUV = (atlasTexel(vec2(floor(wrappedU), floor(wrappedV))) + 0.5) / 256.0;
        float texel = texture(uAtlas, atlasUV).r * 255.0;
        /* Chroma key: type 24 is non-INCRUST (bit 2 clear), so index 0 is
           written unconditionally — no discard here. */
        float fogDist = max(vZ - uScaledFogNear, 0.0);
        float fogRow16 = floor(fogDist * uFogRowScale);
        float clutRow = 12.0 + floor(mod(fogRow16, 256.0) / 16.0) * 16.0;
        color = clutLookup(texel, clutRow);
    } else if (uPolyMode == 6) {
        /* Scene shadow span: flat black at uFlatColor alpha. The SW path
            darkens Log through PtrCLUGouraud to (15 - level)/15; alpha =
            level/15 under the alpha blend reproduces that as dst*(1-alpha). */
        color = vec4(0.0, 0.0, 0.0, uFlatColor);
    } else if (uPolyMode == 7) {
        /* Brick or sprite atlas (GpuScene): R8G8 page, R = palette index,
            G = valid. AffGraph RLE skips and raw color-0 leave G = 0 so the
            fragment is discarded and the FBO keeps whatever was there. The
            backend binds the brick or sprite page and feeds its size as
            uBrickSize. NEAREST only. The valid byte is 0 or 1 (not 0 or
            255), so after UNORM normalize the flag is 0.0 or 1/255 —
            compare against half a step, not 0.5, or every brick discards. */
        vec2 uv = vTexCoord / vec2(uBrickW, uBrickH);
        vec2 t = texture(uAtlas, uv).rg;
        if (t.y < (0.5 / 255.0)) discard;
        color = texture(uPalette, vec2((t.x * 255.0 + 0.5) / 256.0, 0.5));
    } else if (uPolyMode == 8) {
        /* Blend sprite (EXTRA_TRANSPARENT): integer ScaleSpriteTransp
            equivalent. vTexCoord is the local rect pixel coordinate; the CPU
            walk put the sampled source index (R) and the live Log index (G)
            in uBlendSrcLog, the scene's pre-draw destination index sits in
            uBlendDst.a (Log wins where the software path read Log), and
            uTransPal is the 64 KB transpTable (row = source, column =
            destination). Palette index 0 is skipped by the software walk —
            discard reproduces that. The result color's alpha carries the
            result index so a chained blend sprite sees it as destination. */
        vec2 px = floor(vTexCoord);
        vec4 sl = texture(uBlendSrcLog,
                          (px + 0.5) / vec2(uBlendLogW, uBlendLogH));
        float srcIdx = floor(sl.r * 255.0 + 0.5);
        if (srcIdx < 0.5) discard;
        float logIdx = floor(sl.g * 255.0 + 0.5);
        float dstIdx = floor(texture(uBlendDst,
                                     (px + 0.5) / vec2(uBlendDstW, uBlendDstH))
                                .a * 255.0 + 0.5);
        if (logIdx >= 0.5) dstIdx = logIdx;
        float result = floor(texture(uTransPal,
                                     vec2((dstIdx + 0.5) / 256.0,
                                          (srcIdx + 0.5) / 256.0))
                                 .r * 255.0 + 0.5);
        color = texture(uPalette, vec2((result + 0.5) / 256.0, 0.5));
        color.a = result / 255.0;
    } else {
        /* Gouraud table (types 6/7): CLUT lookup, color = column.
            Same +128 rounding bias as polyMode 0. */
        float gouraudRow = lightIndex(uCLUTBaseRow, vLight);
        vec2 clutUV = vec2((uFlatColor + 0.5) / 256.0,
                           (gouraudRow + 0.5) / 256.0);
        float palIdx = texture(uCLUT, clutUV).r * 255.0;
        color = texture(uPalette,
                 vec2((palIdx + 0.5) / 256.0, 0.5));
    }
    /* TRAME stipple: discard every other fragment (50% coverage) */
    if (uAlphaMode == 2) {
        if (mod(floor(gl_FragCoord.x) + floor(gl_FragCoord.y), 2.0) < 1.0)
            discard;
    }
    /* TRANS: half its colour over the target. TRAME's kept pixels are opaque,
       as the software's are. */
    if (uAlphaMode == 1) {
        color.a = 0.5;
    } else if (uAlphaMode == 2) {
        color.a = 1.0;
    }
    FragColor = color;
}
##else
/* Replicates the SW CLUT pipeline:
   1. Sample atlas  → 8-bit palette index (texel)
   2. CLUT lookup   → texel lit by gouraud intensity
   3. Palette lookup → ARGB color
   The CLUT is the full 64 KB fog table (256×256). SetCLUT selects a
   16-row block within it, but the gouraud value's high byte indexes
   into the correct rows directly. */
uniform sampler2D uAtlas;   /* 256×256 LUMINANCE */
uniform sampler2D uCLUT;    /* 256×256 LUMINANCE (fog table) */
uniform sampler2D uPalette; /* 256×1 BGRA (paletteLUT) */
uniform sampler2D uBlendSrcLog; /* full-screen RG8: R = walked source index, G = Log index */
uniform sampler2D uBlendDst;    /* per-sprite FBO rect copy, A = destination index */
uniform sampler2D uTransPal;    /* 256×256 R8 blend table: row = source, column = destination */
uniform int uPolyMode;      /* 0=texture 1=flat 2=gouraud 3=gouraudTable
                               4=textureNoCLUT 5=fogSmooth 6=sceneShadow
                               7=brickQuad 8=blendSprite */
uniform float uFlatColor;   /* palette index (mode 1) / CLUT column (mode 3) */
uniform float uCLUTBaseRow; /* CLUT row offset for gouraud table (mode 3) */
uniform float uScaledFogNear; /* Fill_ScaledFogNear (fog-smooth distance, mode 5) */
uniform float uFogRowScale;   /* Fill_Fog_Factor / 65536 (fog-smooth distance, mode 5) */
uniform float uBrickW;      /* brick atlas width (mode 7) */
uniform float uBrickH;      /* brick atlas height (mode 7) */
uniform float uBlendLogW;   /* blend page width in pixels (mode 8) */
uniform float uBlendLogH;   /* blend page height in pixels (mode 8) */
uniform float uBlendDstW;   /* dst rect width in pixels (mode 8) */
uniform float uBlendDstH;   /* dst rect height in pixels (mode 8) */
uniform int uAlphaMode;     /* 0=opaque 1=TRANS(semi) 2=TRAME(stipple) */
uniform int uBilinear;      /* 0=nearest 1=bilinear CLUT sampling */
uniform int uChromaKey;     /* 0=no chroma key 1=discard index 0 */
uniform int uPerspCorrect;  /* 1=perspective-correct UV/Z (types 16-24) */
varying vec2 vTexCoord;
varying vec2 vTexCoordOverW;
varying float vInvW;
varying float vLight;
varying float vRepMask;
varying float vZ;
varying float vZOverW;
/* Look up a palette index through the CLUT, returning the final RGBA
   color.  `palIdx` is the raw atlas texel (palette index) and
   `gouraudRow` the CLUT row selected by the gouraud intensity. */
vec4 clutLookup(float palIdx, float gouraudRow) {
    vec2 cuv = vec2((palIdx + 0.5) / 256.0,
                    (gouraudRow + 0.5) / 256.0);
    float lit = texture2D(uCLUT, cuv).r * 255.0;
    return texture2D(uPalette, vec2((lit + 0.5) / 256.0, 0.5));
}
/* Bilinear CLUT sampling: sample 4 atlas texels, CLUT each one, then
   interpolate the resulting RGBA colors.  This avoids the artifact
   where hardware bilinear on palette indices produces garbage colors. */
vec4 bilinearCLUT(vec2 tc, float widthMask, float heightMask,
                  float gouraudRow) {
    float u = mod(tc.x, widthMask + 1.0);
    float v = mod(tc.y, heightMask + 1.0);
    float iu = floor(u);
    float iv = floor(v);
    float fu = u - iu;
    float fv = v - iv;
    /* Wrap each of the 4 texel positions */
    vec2 p00 = vec2(mod(iu, widthMask + 1.0),
                    mod(iv, heightMask + 1.0));
    vec2 p10 = vec2(mod(iu + 1.0, widthMask + 1.0),
                    mod(iv, heightMask + 1.0));
    vec2 p01 = vec2(mod(iu, widthMask + 1.0),
                    mod(iv + 1.0, heightMask + 1.0));
    vec2 p11 = vec2(mod(iu + 1.0, widthMask + 1.0),
                    mod(iv + 1.0, heightMask + 1.0));
    /* Sample atlas → CLUT → palette for each texel */
    float t00 = texture2D(uAtlas, (p00 + 0.5) / 256.0).r * 255.0;
    float t10 = texture2D(uAtlas, (p10 + 0.5) / 256.0).r * 255.0;
    float t01 = texture2D(uAtlas, (p01 + 0.5) / 256.0).r * 255.0;
    float t11 = texture2D(uAtlas, (p11 + 0.5) / 256.0).r * 255.0;
    /* Chroma key: discard if nearest texel (p00) is index 0.
       Matches SW nearest-neighbor behaviour for INCRUST types. */
    if (uChromaKey != 0 && t00 < 0.5) discard;
    vec4 c00 = clutLookup(t00, gouraudRow);
    vec4 c10 = clutLookup(t10, gouraudRow);
    vec4 c01 = clutLookup(t01, gouraudRow);
    vec4 c11 = clutLookup(t11, gouraudRow);
    return mix(mix(c00, c10, fu), mix(c01, c11, fu), fv);
}
void main() {
    vec4 color;
    float alphaOverride = 0.0;
    /* Select perspective-corrected or affine texture/Z varyings.
       uPerspCorrect is 1 for Z-textured types (16-24), where the SW
       rasterizer divides MapU/MapV by W = 1/Z; types 8-15
       (SW POLYTEXT/POLYGTEX) interpolate affinely. The Z-buffer value
       is affine in every SW filler (Fill_ZBuf_XSlope steps it across
       the span), so vZ is never corrected. */
    vec2 tc = mix(vTexCoord, vTexCoordOverW / vInvW, float(uPerspCorrect));
    if (uPolyMode == 0) {
        /* Textured: atlas → CLUT → palette */
        tc = tc / 256.0;
        float widthMask = mod(vRepMask, 256.0);
        float heightMask = floor(vRepMask / 256.0);
        /* SW init: Fill_CurGouraudMin = (Pt_Light << 8) + 0x8000.
           The +128 (0x80) rounding bias shifts the CLUT row by 1 in some
           cases — same bias applied in polyMode 2. */
        float gouraudRow = floor((vLight + 128.0) / 256.0) + uCLUTBaseRow;
        if (uBilinear != 0) {
            color = bilinearCLUT(tc, widthMask, heightMask, gouraudRow);
        } else {
            float wrappedU = mod(tc.x, widthMask + 1.0);
            float wrappedV = mod(tc.y, heightMask + 1.0);
            vec2 atlasUV = vec2((floor(wrappedU) + 0.5) / 256.0,
                                (floor(wrappedV) + 0.5) / 256.0);
            float texel = texture2D(uAtlas, atlasUV).r * 255.0;
            /* Chroma key: atlas texel 0 = transparent (skipped by SW rasterizer
               at the Log buffer level).  Discard before CLUT so the fog table
               cannot remap index 0 to an opaque value.
               Only INCRUST types (12-15, 20-23) have chroma key; non-INCRUST
               types (8-11, 16-19, 24) write all texels including index 0. */
            if (uChromaKey != 0 && texel < 0.5) discard;
            color = clutLookup(texel, gouraudRow);
        }
    } else if (uPolyMode == 1) {
        /* Flat solid: single palette color */
        float palIdx = uFlatColor;
        color = texture2D(uPalette,
                 vec2((palIdx + 0.5) / 256.0, 0.5));
    } else if (uPolyMode == 2) {
        /* Gouraud (types 4/5): palette = (color + (light+128)/256).
           SW init: Fill_CurGouraudMin = (Pt_Light << 8) + 0x8000 + (color << 16).
           The +0x8000 rounding bias means the palette index is
           (color + (Pt_Light + 128) / 256), not (color + Pt_Light / 256). */
        float palIdx = mod(uFlatColor + floor((vLight + 128.0) / 256.0), 256.0);
        color = texture2D(uPalette,
                 vec2((palIdx + 0.5) / 256.0, 0.5));
    } else if (uPolyMode == 4) {
        /* Texture without CLUT (types 8 and 12):
           SW Filler_Texture / Filler_TextureChromaKey writes texel as palette
           index directly (*line = texel).  No CLUT lookup — the atlas texel
           IS the palette index.  Chroma key controlled by uChromaKey. */
        tc = tc / 256.0;
        float widthMask = mod(vRepMask, 256.0);
        float heightMask = floor(vRepMask / 256.0);
        float wrappedU = mod(tc.x, widthMask + 1.0);
        float wrappedV = mod(tc.y, heightMask + 1.0);
        vec2 atlasUV = vec2((floor(wrappedU) + 0.5) / 256.0,
                            (floor(wrappedV) + 0.5) / 256.0);
        float palIdx = texture2D(uAtlas, atlasUV).r * 255.0;
        /* Chroma key: atlas texel 0 = transparent.
           Only INCRUST types have chroma key. */
        if (uChromaKey != 0 && palIdx < 0.5) discard;
        color = texture2D(uPalette,
                 vec2((palIdx + 0.5) / 256.0, 0.5));
    } else if (uPolyMode == 5) {
        /* Texture Z Fog Smooth (type 24, e.g. sea/sky):
           SW Filler_TextureZFogSmoothZBuf / ...NZW use a fixed CLUT base
           (PtrCLUTFog + 12*256) plus a per-pixel distance-based fog row,
           IGNORING Pt_Light entirely.  Replicating the SW math:
           zBufVal = interpolated Pt_ZO (the batch aZ)
           fogDist = max(zBufVal - Fill_ScaledFogNear, 0)
           fogRow  = (fogDist * Fill_Fog_Factor) >> 8, masked & 0xF000
           CLUT index = PtrCLUTFog + 12*256 + fogRow + texel
           As a CLUT row: (12*256 + fogRow)/256 = 12 + fogRow/256, where
           fogRow/256 = ((fogDist * Fill_Fog_Factor) >> 16) & 0xF0.
           uFogRowScale = Fill_Fog_Factor / 65536, so
           floor(zDist * uFogRowScale) = (fogDist * Fill_Fog_Factor) >> 16. */
        tc = tc / 256.0;
        float widthMask = mod(vRepMask, 256.0);
        float heightMask = floor(vRepMask / 256.0);
        float wrappedU = mod(tc.x, widthMask + 1.0);
        float wrappedV = mod(tc.y, heightMask + 1.0);
        vec2 atlasUV = vec2((floor(wrappedU) + 0.5) / 256.0,
                            (floor(wrappedV) + 0.5) / 256.0);
        float texel = texture2D(uAtlas, atlasUV).r * 255.0;
        /* Chroma key: type 24 is non-INCRUST (bit 2 clear), so index 0 is
           written unconditionally — no discard here. */
        float fogDist = max(vZ - uScaledFogNear, 0.0);
        float fogRow16 = floor(fogDist * uFogRowScale);
        float clutRow = 12.0 + floor(mod(fogRow16, 256.0) / 16.0) * 16.0;
        color = clutLookup(texel, clutRow);
    } else if (uPolyMode == 6) {
        /* Scene shadow span: flat black at uFlatColor alpha. The SW path
            darkens Log through PtrCLUGouraud to (15 - level)/15; alpha =
            level/15 under the alpha blend reproduces that as dst*(1-alpha). */
        color = vec4(0.0, 0.0, 0.0, uFlatColor);
    } else if (uPolyMode == 7) {
        /* Brick or sprite atlas (GpuScene): R8G8 page, R = palette index,
            G = valid. AffGraph RLE skips and raw color-0 leave G = 0 so the
            fragment is discarded and the FBO keeps whatever was there. The
            backend binds the brick or sprite page and feeds its size as
            uBrickSize. NEAREST only. The valid byte is 0 or 1 (not 0 or
            255), so after UNORM normalize the flag is 0.0 or 1/255 —
            compare against half a step, not 0.5, or every brick discards. */
        vec2 uv = vTexCoord / vec2(uBrickW, uBrickH);
        vec2 t = texture2D(uAtlas, uv).rg;
        if (t.y < (0.5 / 255.0)) discard;
        color = texture2D(uPalette, vec2((t.x * 255.0 + 0.5) / 256.0, 0.5));
    } else if (uPolyMode == 8) {
        /* Blend sprite (EXTRA_TRANSPARENT): integer ScaleSpriteTransp
            equivalent. vTexCoord is the local rect pixel coordinate; the CPU
            walk put the sampled source index (R) and the live Log index (G)
            in uBlendSrcLog, the scene's pre-draw destination index sits in
            uBlendDst.a (Log wins where the software path read Log), and
            uTransPal is the 64 KB transpTable (row = source, column =
            destination). Palette index 0 is skipped by the software walk —
            discard reproduces that. The result color's alpha carries the
            result index so a chained blend sprite sees it as destination. */
        vec2 px = floor(vTexCoord);
        vec2 sl = texture2D(uBlendSrcLog,
                            (px + 0.5) / vec2(uBlendLogW, uBlendLogH)).ra;
        float srcIdx = floor(sl.x * 255.0 + 0.5);
        if (srcIdx < 0.5) discard;
        float logIdx = floor(sl.y * 255.0 + 0.5);
        float dstIdx = floor(texture2D(uBlendDst,
                                       (px + 0.5) / vec2(uBlendDstW, uBlendDstH))
                              .a * 255.0 + 0.5);
        if (logIdx >= 0.5) dstIdx = logIdx;
        float result = floor(texture2D(uTransPal,
                                       vec2((dstIdx + 0.5) / 256.0,
                                            (srcIdx + 0.5) / 256.0))
                                 .r * 255.0 + 0.5);
        color = texture2D(uPalette, vec2((result + 0.5) / 256.0, 0.5));
        color.a = result / 255.0;
    } else {
        /* Gouraud table (types 6/7): CLUT lookup, color = column.
            Same +128 rounding bias as polyMode 0. */
        float gouraudRow = floor((vLight + 128.0) / 256.0) + uCLUTBaseRow;
        vec2 clutUV = vec2((uFlatColor + 0.5) / 256.0,
                           (gouraudRow + 0.5) / 256.0);
        float palIdx = texture2D(uCLUT, clutUV).r * 255.0;
        color = texture2D(uPalette,
                 vec2((palIdx + 0.5) / 256.0, 0.5));
    }
    /* TRAME stipple: discard every other fragment (50% coverage) */
    if (uAlphaMode == 2) {
        if (mod(floor(gl_FragCoord.x) + floor(gl_FragCoord.y), 2.0) < 1.0)
            discard;
    }
    if (uAlphaMode > 0) {
        color.a = 0.5;
    }
    gl_FragColor = color;
}
##endif