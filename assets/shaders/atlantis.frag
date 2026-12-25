#version 450

layout(location=0) in vec3 inNormal;

layout(location=0) out vec4 outColor;

layout(set=0, binding=0) uniform UBO {
    mat4 projection;
    mat4 view;
    vec4 lightDirection;
    vec3 eyePosition;
    float exposure;
} ubo;

// The light and the material of the GLUT atlantis demo
const vec3 LIGHT_DIRECTION = vec3(0.0, 1.0, 0.0);
const vec3 AMBIENT = vec3(0.0, 0.1, 0.2) * (0.4 + 0.1);
const vec3 DIFFUSE = vec3(0.46, 0.66, 0.795);
const vec3 SPECULAR = vec3(0.8);
const float SHININESS = 90.0;

void main()
{
    vec3 normal = normalize(inNormal);
    // The demo lights with an infinitely distant viewer: the same direction for all pixels
    vec3 toViewer = vec3(ubo.view[0].z, ubo.view[1].z, ubo.view[2].z);
    vec3 halfVector = normalize(LIGHT_DIRECTION + toViewer);

    float dotNL = max(dot(normal, LIGHT_DIRECTION), 0.0);
    float dotNH = max(dot(normal, halfVector), 0.0);

    vec3 color = AMBIENT + DIFFUSE * dotNL;
    if (dotNL > 0.0) {
        color += SPECULAR * pow(dotNH, SHININESS);
    }
    // Fixed function OpenGL did not convert colors, and neither do we
    outColor = vec4(color, 1.0);
}
