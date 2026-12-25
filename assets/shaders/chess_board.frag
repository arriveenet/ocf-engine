#version 450

layout(location=0) in vec3 inNormal;
layout(location=1) in vec2 inTexCoord;

layout(location=0) out vec4 outColor;

layout(set=0, binding=0) uniform UBO {
    mat4 projection;
    mat4 view;
    vec4 lightDirection;
    vec3 eyePosition;
    float exposure;
} ubo;

layout(set=1, binding=0) uniform BoardParameters {
    vec4 ambient;
    vec4 diffuse;  // a: opacity
    vec4 specular; // w: shininess
    int textured;
} board;

layout(set=1, binding=1) uniform sampler2D marbleTexture;

// The light of the GLUT chess demo
const vec3 LIGHT_DIRECTION = vec3(2.0, 1.0, 1.0) / sqrt(6.0);
const float AMBIENT_LIGHT = 1.0 + 0.2;

void main()
{
    // The texture replaces the lit color (GL_DECAL)
    if (board.textured != 0) {
        outColor = vec4(texture(marbleTexture, inTexCoord).rgb, board.diffuse.a);
        return;
    }

    vec3 normal = normalize(inNormal);
    // The demo lights with an infinitely distant viewer: the same direction for all pixels
    vec3 toViewer = vec3(ubo.view[0].z, ubo.view[1].z, ubo.view[2].z);
    vec3 halfVector = normalize(LIGHT_DIRECTION + toViewer);

    float dotNL = max(dot(normal, LIGHT_DIRECTION), 0.0);
    float dotNH = max(dot(normal, halfVector), 0.0);

    vec3 color = board.ambient.rgb * AMBIENT_LIGHT + board.diffuse.rgb * dotNL;
    if (dotNL > 0.0) {
        color += board.specular.rgb * pow(dotNH, board.specular.w);
    }
    // Clamped before blending, as OpenGL did
    outColor = vec4(min(color, vec3(1.0)), board.diffuse.a);
}
