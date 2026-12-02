// AETHER // Post-processing fragment shader (Raylib 6.0, OpenGL 3.3)
// ----------------------------------------------------------------------------
// Loaded at runtime by main.cpp:
//     postProcessShader = LoadShader(nullptr, "postprocess.frag");
// Raylib uses its default vertex shader when the vertex shader is nullptr,
// which provides the `fragTexCoord` and `fragColor` varyings used below.
// This file must sit next to Aether.exe (the load path is relative).
//
// Uniforms set from main.cpp via SetShaderValue():
//     exposure      (float) - overall brightness/exposure multiplier
//     topColor      (vec3)  - tint applied at the top of the screen
//     bottomColor   (vec3)  - tint applied at the bottom of the screen
// Weather uniforms propagated by the global weather manager:
//     fogDensity      (float) - atmospheric fog strength
//     rainIntensity   (float) - rain visual intensity multiplier
//     snowIntensity   (float) - snow visual intensity multiplier
//     ambientStrength (float) - global ambient light strength
//     ambientTint     (vec3)  - global ambient light color tint
//
// Raylib built-in uniforms (do not rename):
//     texture0    (sampler2D) - frame texture being post-processed
//     colDiffuse  (vec4)      - base tint color (multiplied, per Raylib docs)

#version 330

in vec2 fragTexCoord;
in vec4 fragColor;

out vec4 finalColor;

uniform sampler2D texture0;
uniform vec4 colDiffuse;

uniform float exposure;
uniform vec3 topColor;
uniform vec3 bottomColor;

uniform float fogDensity;
uniform float rainIntensity;
uniform float snowIntensity;
uniform float ambientStrength;
uniform vec3 ambientTint;

void main()
{
    // Sample the rendered frame
    vec4 texelColor = texture(texture0, fragTexCoord);

    // Apply Raylib's default tint / vertex color, then the exposure value
    vec3 gradedColor = texelColor.rgb * colDiffuse.rgb * fragColor.rgb * exposure;

    // Global ambient light tint/strength (applied to the whole rendered world)
    gradedColor *= ambientTint * ambientStrength;

    // Vertical color grade: blend from bottomColor (bottom) to topColor (top)
    vec3 gradient = mix(bottomColor, topColor, fragTexCoord.y);
    gradedColor = mix(gradedColor, gradedColor + gradient, 0.22);

    // Atmospheric fog/precipitation overlay (affects entire 3D world presentation)
    float depthFactor = 1.0 - fragTexCoord.y; // stronger toward horizon/lower screen
    float fogAmount = clamp(fogDensity * 18.0 * (0.35 + depthFactor), 0.0, 0.85);
    vec3 fogColor = mix(vec3(0.55, 0.60, 0.65), ambientTint, 0.5);
    gradedColor = mix(gradedColor, fogColor, fogAmount);

    // Subtle precipitation darkening / haze for rain and snow conditions
    gradedColor *= 1.0 - clamp(rainIntensity * 0.12 + snowIntensity * 0.06, 0.0, 0.25);

    // Gentle vignette
    float dist = distance(fragTexCoord, vec2(0.5));
    gradedColor *= 1.0 - smoothstep(0.5, 0.95, dist) * 0.35;

    finalColor = vec4(gradedColor, texelColor.a * colDiffuse.a * fragColor.a);
}
