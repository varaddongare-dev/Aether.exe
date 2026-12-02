#version 330
in vec3 worldPos;
in vec3 normal;
in vec2 uv;
in vec4 color;
out vec4 finalColor;
uniform sampler2D texture0;
uniform vec4 colDiffuse;
uniform vec3 eye;
uniform float fogDensity;
uniform float rainIntensity;
uniform vec3 haze;
uniform int lampCount;
uniform vec3 lamps[16];
void main() {
    vec4 albedo = texture(texture0, uv) * colDiffuse * color;
    if (albedo.a < 0.1) discard;
    vec3 n = normalize(normal);
    vec3 view = normalize(eye - worldPos);
    vec3 key = normalize(vec3(-0.5, 0.65, 0.42));
    float diffuse = max(dot(n, key), 0.0);
    vec3 light = mix(vec3(0.44, 0.45, 0.51), vec3(0.77, 0.87, 1.03), n.y * 0.5 + 0.5)
               + vec3(0.85, 0.76, 0.67) * diffuse;
    vec3 gloss = vec3(0.0);
    for (int i = 0; i < lampCount; ++i) {
        vec3 delta = lamps[i] - worldPos;
        float d2 = dot(delta, delta);
        float power = max(0.0, 1.0 - d2 / 170.0);
        if (power <= 0.0) continue;
        vec3 l = delta * inversesqrt(max(d2, 0.001));
        vec3 amber = vec3(1.0, 0.56, 0.22) * power * power;
        light += 2.6 * amber * max(dot(n, l), 0.0);
        gloss += amber * pow(max(dot(n, normalize(l + view)), 0.0), 24.0) * rainIntensity * 0.65;
    }
    float distanceFog = 1.0 - exp(-length(eye - worldPos) * (0.002 + fogDensity * 0.24));
    finalColor = vec4(mix(albedo.rgb * light + gloss, haze, distanceFog), albedo.a);
}
