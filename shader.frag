#version 330 core

in vec3 FragPos;
in vec3 Normal;
in vec2 TexCoord;

out vec4 FragColor;

uniform vec3 cameraPos;
uniform vec3 lightPos;
uniform sampler2D waterNormalMap;

void main() {
    // Sample animated normal map
    vec3 normalMapSample = texture(waterNormalMap, TexCoord).rgb;

    // Convert normal map from [0,1] to [-1,1] range
    vec3 tangentNormal = normalMapSample * 2.0 - 1.0;

    // Blend the normal map with the geometric normal
    // Increase strength to 0.5 for more visible detail from normal map
    vec3 norm = normalize(Normal + tangentNormal * 0.5);

    // Define water colors for shallow and deep areas
    vec3 shallowColor = vec3(0.1, 0.6, 0.7);   // Light turquoise for shallow/peaks
    vec3 deepColor = vec3(0.0, 0.15, 0.4);     // Deep blue for troughs
    vec3 foamColor = vec3(0.8, 0.9, 1.0);      // Light foam color for very shallow

    // Normals and directions
    vec3 lightDir = normalize(lightPos - FragPos);
    vec3 viewDir = normalize(cameraPos - FragPos);

    // Calculate depth based on Y position (wave displacement)
    // Normalize to 0-1 range assuming waves displace roughly ±0.3 units
    float depth = clamp((-FragPos.y + 0.3) / 0.6, 0.0, 1.0);

    // Create depth-based color gradient
    // Shallow (peaks) = turquoise, Deep (troughs) = dark blue
    vec3 waterColor = mix(shallowColor, deepColor, depth);

    // Add foam/lighter color to very shallow areas (peaks)
    float foamFactor = smoothstep(0.2, 0.0, depth);
    waterColor = mix(waterColor, foamColor, foamFactor * 0.3);

    // Ambient lighting with slight blue tint
    float ambientStrength = 0.4;
    vec3 ambient = ambientStrength * vec3(0.85, 0.92, 1.0);

    // Diffuse lighting
    float diff = max(dot(norm, lightDir), 0.0);
    vec3 diffuse = diff * vec3(1.0, 1.0, 1.0);

    // Subsurface scattering approximation - light penetrates shallow water
    float backlight = max(dot(-norm, lightDir), 0.0);
    vec3 subsurface = backlight * shallowColor * (1.0 - depth) * 0.3;

    // Fresnel effect - water is more reflective at grazing angles
    float viewDotNormal = max(dot(viewDir, norm), 0.0);
    float fresnel = pow(1.0 - viewDotNormal, 4.0);

    // Specular lighting using Blinn-Phong
    vec3 halfwayDir = normalize(lightDir + viewDir);
    float spec = pow(max(dot(norm, halfwayDir), 0.0), 128.0);

    // Modulate specular strength by fresnel and depth (deeper water = more specular)
    float specularStrength = mix(0.4, 1.0, fresnel) * mix(0.7, 1.0, depth);
    vec3 specular = specularStrength * spec * vec3(1.0, 1.0, 1.0);

    // Combine all lighting components
    vec3 result = (ambient + diffuse * 0.7) * waterColor + subsurface + specular;

    // Make water semi-transparent (more transparent in deeper areas)
    float alpha = mix(0.85, 0.75, depth);  // 75-85% opacity
    FragColor = vec4(result, alpha);
}