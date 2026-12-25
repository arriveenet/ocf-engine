#version 450

layout(location=0) in vec3 inPosition;
layout(location=1) in vec3 inNormal;
layout(location=2) flat in float inMirrored;

layout(location=0) out vec4 outColor;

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

// The light of the GLUT chess demo
const vec3 LIGHT_DIRECTION = vec3(2.0, 1.0, 1.0) / sqrt(6.0);
const float AMBIENT_LIGHT = 1.0 + 0.2;

// The squares, which reflect the pieces
const vec2 BOARD_MIN = vec2(-0.5);
const vec2 BOARD_MAX = vec2(7.5);

// Keeps the bottom edge of the pieces, which stand exactly on the board
const float CLIP_EPSILON = 1e-4;

void main()
{
    vec3 lightDirection = LIGHT_DIRECTION;
    if (inMirrored > 0.5) {
        // Only the part below the board, seen from above through the squares. (The demo limits
        // the reflection with the stencil buffer.)
        float eyeHeight = ubo.eyePosition.y;
        if (inPosition.y > CLIP_EPSILON || eyeHeight <= 0.0) {
            discard;
        }
        float t = eyeHeight / (eyeHeight - min(inPosition.y, 0.0));
        vec2 onBoard = mix(ubo.eyePosition.xz, inPosition.xz, t);
        if (any(lessThan(onBoard, BOARD_MIN)) || any(greaterThan(onBoard, BOARD_MAX))) {
            discard;
        }
        lightDirection.y = -lightDirection.y;
    } else if (inPosition.y < -CLIP_EPSILON) {
        discard; // Captured pieces sink into the board
    }

    vec3 normal = normalize(inNormal);
    // The demo lights with an infinitely distant viewer: the same direction for all pixels
    vec3 toViewer = vec3(ubo.view[0].z, ubo.view[1].z, ubo.view[2].z);
    vec3 halfVector = normalize(lightDirection + toViewer);

    float dotNL = max(dot(normal, lightDirection), 0.0);
    float dotNH = max(dot(normal, halfVector), 0.0);

    vec3 color = piece.ambient.rgb * AMBIENT_LIGHT + piece.diffuse.rgb * dotNL;
    if (dotNL > 0.0) {
        color += piece.specular.rgb * pow(dotNH, piece.specular.w);
    }
    // Fixed function OpenGL did not convert colors, and neither do we
    outColor = vec4(color, 1.0);
}
