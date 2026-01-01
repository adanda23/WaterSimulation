#version 330 core

layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aTexCoord;

out vec3 FragPos;
out vec3 Normal;
out vec2 TexCoord;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
uniform float time;

// Wave structure matching the C++ code
struct Wave {
    vec2 origin;
    float amplitude;
    float wavelength;
    float speed;
    float spawnTime;
    int isActive;
};

const int MAX_WAVES = 10;
uniform Wave waves[MAX_WAVES];

// Calculate height contribution from a single wave
// Based on radial sine wave equation: h = A * sin(k * r - ω * t)
// where k = 2π/λ (wave number), ω = 2πf = 2πv/λ (angular frequency)
// with amplitude decay as the wave propagates outward
float calculateWaveHeight(vec2 position, Wave wave) {
    if (wave.isActive == 0) {
        return 0.0;
    }

    // Calculate radial distance from wave origin
    vec2 diff = position - wave.origin;
    float distance = length(diff);

    // Wave parameters
    float k = 2.0 * 3.14159265359 / wave.wavelength;  // Wave number
    float omega = 2.0 * 3.14159265359 * wave.speed / wave.wavelength;  // Angular frequency

    // Time since wave spawned
    float waveTime = time - wave.spawnTime;

    // Calculate how far the wave front has traveled
    float waveFrontDistance = wave.speed * waveTime;

    // Amplitude decay - waves lose energy as they spread outward
    // Using exponential decay and inverse square falloff for realism
    float decayFactor = 0.8;  // Controls how quickly wave decays
    float amplitudeDecay = exp(-decayFactor * distance / wave.wavelength);

    // Also add a smooth falloff based on distance from wave front
    // This prevents waves from appearing "everywhere" instantly
    float distanceFromFront = abs(distance - waveFrontDistance);
    float frontFalloff = smoothstep(2.0, 0.0, distanceFromFront / wave.wavelength);

    // Radial sine wave equation with amplitude decay
    // h(r, t) = A * decay(r) * sin(k * r - ω * t)
    float height = wave.amplitude * amplitudeDecay * frontFalloff * sin(k * distance - omega * waveTime);

    return height;
}

// Calculate total height at position from all active waves (superposition)
float getTotalHeight(vec2 position) {
    float totalHeight = 0.0;
    for (int i = 0; i < MAX_WAVES; i++) {
        totalHeight += calculateWaveHeight(position, waves[i]);
    }
    return totalHeight;
}

// Calculate normal using finite difference method
// Samples height field at neighboring positions to compute tangent vectors
// then takes cross product to get normal
vec3 calculateNormal(vec2 position) {
    // Grid delta (distance to sample neighboring heights)
    // Should match approximate vertex spacing in the mesh
    float delta = 0.08;

    // Sample heights at neighboring positions
    float heightCenter = getTotalHeight(position);
    float heightRight = getTotalHeight(position + vec2(delta, 0.0));
    float heightLeft = getTotalHeight(position + vec2(-delta, 0.0));
    float heightUp = getTotalHeight(position + vec2(0.0, delta));
    float heightDown = getTotalHeight(position + vec2(0.0, -delta));

    // Compute tangent vectors using central differences
    // tangent_x points in the +X direction
    vec3 tangentX = vec3(2.0 * delta, heightRight - heightLeft, 0.0);

    // tangent_z points in the +Z direction
    vec3 tangentZ = vec3(0.0, heightUp - heightDown, 2.0 * delta);

    // Normal is perpendicular to both tangents (cross product)
    // Normalize to get unit vector
    vec3 normal = normalize(cross(tangentZ, tangentX));

    return normal;
}

void main() {
    // Calculate wave displacement at this vertex position
    vec2 xzPos = aPos.xz;

    // Only apply wave displacement to vertices at or near the surface (y >= -0.1)
    // This keeps the sides and bottom of the water volume static
    float heightDisplacement = 0.0;
    vec3 normal = aNormal;

    if (aPos.y >= -0.1) {
        heightDisplacement = getTotalHeight(xzPos);
        // Calculate normal based on wave-displaced surface for top vertices
        normal = calculateNormal(xzPos);
    }

    // Apply displacement to vertex position (only Y component)
    vec3 displacedPos = aPos + vec3(0.0, heightDisplacement, 0.0);

    // Transform to world space
    FragPos = vec3(model * vec4(displacedPos, 1.0));

    // Transform normal to world space
    Normal = mat3(transpose(inverse(model))) * normal;

    // Pass texture coordinates to fragment shader
    TexCoord = aTexCoord;

    gl_Position = projection * view * vec4(FragPos, 1.0);
}