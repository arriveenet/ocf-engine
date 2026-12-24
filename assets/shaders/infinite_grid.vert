#version 450

// A quad that follows the camera on the XZ plane of the node. The lines stay in place because the
// fragment shader draws them from the position on the plane, not on the quad.

layout(location=0) in vec3 inPosition; // Corners of the quad: x and z are -1 or 1

layout(location=0) out vec2 outPlanePosition;
layout(location=1) out vec3 outWorldPosition;
layout(location=2) flat out float outEyeHeight;

layout(set=0, binding=0) uniform UBO {
    mat4 projection;
    mat4 view;
    vec4 lightDirection;
    vec3 eyePosition;
    float exposure;
} ubo;

layout(set=1, binding=0) uniform GridParameters {
    vec4 color;
    vec4 majorColor;
    vec4 axisColorX;
    vec4 axisColorZ;
    float cellSize;
    float majorInterval;
    float lineWidth;
    float fadeDistance;
} grid;

layout(push_constant) uniform Object {
    mat4 model;
} object;

void main()
{
    vec3 localEye = (inverse(object.model) * vec4(ubo.eyePosition, 1.0)).xyz;

    // Everything further than fadeDistance (in world units) is invisible, so the quad ends there
    vec2 scale = vec2(length(object.model[0].xyz), length(object.model[2].xyz));
    vec2 planePosition = localEye.xz + inPosition.xz * grid.fadeDistance / scale;

    vec4 worldPosition = object.model * vec4(planePosition.x, 0.0, planePosition.y, 1.0);
    gl_Position = ubo.projection * ubo.view * worldPosition;
    outPlanePosition = planePosition;
    outWorldPosition = worldPosition.xyz;
    outEyeHeight = abs(localEye.y);
}
