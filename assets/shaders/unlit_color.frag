#version 450

layout(location=0) in vec4 inColor;

layout(location=0) out vec4 outColor;

// The start of the same block as in basic_pbr.frag, so MeshInstance can use either shader
layout(set=1, binding=0) uniform MaterialParameters {
    vec4 baseColorFactor;
} material;

void main()
{
    vec4 color = inColor * material.baseColorFactor;

    // Colors are linear, like the base color in basic_pbr.frag
    outColor = vec4(pow(color.rgb, vec3(1.0 / 2.2)), color.a);
}
