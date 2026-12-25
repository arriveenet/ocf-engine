#version 450

layout(location=0) in vec3 inPosition;
layout(location=1) in vec3 inNormal;
layout(location=8) in vec2 inDeform; // Angle per height, shape

layout(location=0) out vec3 outPosition;
layout(location=1) out vec3 outNormal;
layout(location=2) flat out float outMirrored;

layout(set=0, binding=0) uniform UBO {
    mat4 projection;
    mat4 view;
    vec4 lightDirection;
    vec3 eyePosition;
    float exposure;
} ubo;

layout(set=1, binding=0) uniform PieceParameters {
    vec4 ambient;
    vec4 diffuse;
    vec4 specular; // w: shininess
    float cosPhase;
} piece;

layout(push_constant) uniform Object {
    mat4 model;
} object;

const float SHAPE_EXTRUDED_X = 1.0;
const float SHAPE_EXTRUDED_Z = 2.0;

void main()
{
    // Squash or stretch. The horizontal scale depends on the height, so that the piece bulges,
    // except along the direction in which a part is extruded.
    float bulge = piece.cosPhase * 0.7;
    float angle = inPosition.y * inDeform.x;
    float heightScale = 1.0 - piece.cosPhase / 3.0;
    vec2 scale = vec2(1.0 + sin(angle) * bulge);
    vec2 slope = vec2(cos(angle) * inDeform.x * bulge); // Derivative of scale by the height
    if (inDeform.y == SHAPE_EXTRUDED_X) {
        scale.x = 1.0 + bulge;
        slope.x = 0.0;
    } else if (inDeform.y == SHAPE_EXTRUDED_Z) {
        scale.y = 1.0 + bulge;
        slope.y = 0.0;
    }

    vec3 position = inPosition * vec3(scale.x, heightScale, scale.y);
    // The inverse transpose of the derivative of position
    vec3 normal;
    normal.xz = inNormal.xz / scale;
    normal.y = (inNormal.y - dot(slope * inPosition.xz, normal.xz)) / heightScale;

    vec4 worldPosition = object.model * vec4(position, 1.0);
    gl_Position = ubo.projection * ubo.view * worldPosition;

    mat3 model = mat3(object.model);
    outPosition = worldPosition.xyz;
    outNormal = normalize(transpose(inverse(model)) * normal);
    outMirrored = determinant(model) < 0.0 ? 1.0 : 0.0;
}
