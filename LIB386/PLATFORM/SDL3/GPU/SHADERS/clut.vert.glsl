#version 450
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec2 aTexCoord;
layout(location = 2) in float aLight;
layout(location = 3) in float aZ;
layout(location = 4) in float aRepMask;
layout(location = 5) in vec4 aUVBox;
layout(location = 6) in float aBoxHalf;
layout(std140, set = 1, binding = 0) uniform ScreenParams {
    vec2 uScreenScale;
    float uRowShift; /* GpuDrawParams.rowShift */
};
layout(location = 0) out vec2 vTexCoord;
layout(location = 1) out vec2 vTexCoordOverW;
layout(location = 2) out float vInvW;
layout(location = 3) out float vLight;
layout(location = 4) out float vRepMask;
layout(location = 5) out float vZ;
layout(location = 6) out float vZOverW;
layout(location = 7) flat out vec4 vUVBox;
layout(location = 8) flat out float vBoxHalf;
void main() {
    float cx = aPos.x * uScreenScale.x - 1.0;
    float cy = 1.0 - (aPos.y + uRowShift) * uScreenScale.y;
    gl_Position = vec4(cx, cy, 1.0 - aZ / 65535.0, 1.0);
    float invW = 1.0 / max(aZ, 1.0);
    vTexCoord = aTexCoord;
    vTexCoordOverW = aTexCoord * invW;
    vInvW = invW;
    vLight = aLight;
    vRepMask = aRepMask;
    vZ = aZ;
    vZOverW = aZ * invW;
    vUVBox = aUVBox / 256.0;
    vBoxHalf = aBoxHalf;
}
