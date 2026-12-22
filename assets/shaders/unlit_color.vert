#version 450

// Vertex colors without lighting, for lines such as PrimitiveMesh::createGrid()

layout(location=0) in vec3 inPosition;
layout(location=3) in vec4 inColor;

layout(location=0) out vec4 outColor;

layout(set=0, binding=0) uniform UBO {
    mat4 projection;
    mat4 view;
    vec4 lightDirection;
    vec3 eyePosition;
    float exposure;
} ubo;

layout(push_constant) uniform Object {
    mat4 model;
} object;

void main()
{
    gl_Position = ubo.projection * ubo.view * object.model * vec4(inPosition, 1.0);
    outColor = inColor;
}
