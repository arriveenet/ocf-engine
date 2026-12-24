#version 450

layout(location=0) in vec2 inPlanePosition;
layout(location=1) in vec3 inWorldPosition;
layout(location=2) flat in float inEyeHeight;

layout(location=0) out vec4 outColor; // Premultiplied alpha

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

// The camera height, in cells, from which the cells start to merge into larger ones
const float LOD_START_HEIGHT = 10.0;

// How much of the pixel a line covers, for a distance to its center in pixels
vec2 lineCoverage(vec2 distanceInPixels)
{
    return clamp(0.5 * grid.lineWidth + 0.5 - distanceInPixels, 0.0, 1.0);
}

// Coverage of the lines at every multiple of cellSize. pixelSize is the size of a pixel on the plane.
float gridCoverage(vec2 position, vec2 pixelSize, float cellSize)
{
    vec2 distanceToLine = abs(fract(position / cellSize - 0.5) - 0.5) * cellSize;
    vec2 coverage = lineCoverage(distanceToLine / pixelSize);

    // Lines only a few pixels apart would turn into moire patterns: fade them out
    coverage *= 1.0 - smoothstep(0.1, 0.5, pixelSize / cellSize);
    return max(coverage.x, coverage.y);
}

// Draws a (linear) color over a premultiplied sRGB color
vec4 blendOver(vec4 below, vec4 color, float coverage)
{
    float alpha = color.a * coverage;
    return vec4(pow(color.rgb, vec3(1.0 / 2.2)) * alpha, alpha) + below * (1.0 - alpha);
}

void main()
{
    vec2 dx = dFdx(inPlanePosition);
    vec2 dy = dFdy(inPlanePosition);
    vec2 pixelSize = max(vec2(length(vec2(dx.x, dy.x)), length(vec2(dx.y, dy.y))), vec2(1e-6));

    // As the camera rises, each level of lines fades into the next one: the minor lines disappear
    // while every majorInterval-th of them, a major line, turns into a minor line
    float level = log(max(inEyeHeight / (grid.cellSize * LOD_START_HEIGHT), 1.0)) /
                  log(grid.majorInterval);
    float blend = fract(level);
    float cellSize = grid.cellSize * pow(grid.majorInterval, floor(level));
    float majorSize = cellSize * grid.majorInterval;

    vec4 result = vec4(0.0);
    result = blendOver(result, grid.color,
                       gridCoverage(inPlanePosition, pixelSize, cellSize) * (1.0 - blend));
    result = blendOver(result, mix(grid.majorColor, grid.color, blend),
                       gridCoverage(inPlanePosition, pixelSize, majorSize));
    result = blendOver(result, grid.majorColor,
                       gridCoverage(inPlanePosition, pixelSize, majorSize * grid.majorInterval) *
                           blend);

    // The Z axis is the line at x = 0, and the X axis the line at z = 0
    vec2 axes = lineCoverage(abs(inPlanePosition) / pixelSize);
    result = blendOver(result, grid.axisColorZ, axes.x);
    result = blendOver(result, grid.axisColorX, axes.y);

    float eyeDistance = distance(inWorldPosition, ubo.eyePosition);
    result *= 1.0 - smoothstep(0.3 * grid.fadeDistance, grid.fadeDistance, eyeDistance);

    if (result.a <= 0.0) {
        discard;
    }
    outColor = result;
}
