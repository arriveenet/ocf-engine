#version 450

layout(location=0) in vec3 inPosition;
layout(location=1) in vec3 inNormal;
layout(location=8) in vec4 inDeform; // x channel, x weight, y channel, y weight

layout(location=0) out vec3 outNormal;

layout(set=0, binding=0) uniform UBO {
    mat4 projection;
    mat4 view;
    vec4 lightDirection;
    vec3 eyePosition;
    float exposure;
} ubo;

layout(set=1, binding=0) uniform FishParameters {
    vec4 channels[3]; // Offsets of the parts of the body
} fish;

layout(push_constant) uniform Object {
    mat4 model;
} object;

float getChannel(float index)
{
    int i = int(index);
    return fish.channels[i / 4][i % 4];
}

void main()
{
    vec3 position = inPosition;
    position.x += getChannel(inDeform.x) * inDeform.y;
    position.y += getChannel(inDeform.z) * inDeform.w;
    gl_Position = ubo.projection * ubo.view * object.model * vec4(position, 1.0);

    // The fish are not scaled uniformly
    outNormal = normalize(transpose(inverse(mat3(object.model))) * inNormal);
}
