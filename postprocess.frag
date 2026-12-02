#version 330
in vec2 fragTexCoord;
out vec4 finalColor;
uniform sampler2D texture0;
uniform float exposure;
void main() {
    vec3 scene = texture(texture0, fragTexCoord).rgb;
    float luma = dot(scene, vec3(0.2126, 0.7152, 0.0722));
    vec3 graded = mix(vec3(luma), scene, 1.10) * exposure;
    vec2 offset = fragTexCoord - 0.5;
    float vignette = 1.0 - 0.15 * smoothstep(0.12, 0.48, dot(offset, offset));
    finalColor = vec4(graded * vignette, 1.0);
}
