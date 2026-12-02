#version 330
in vec3 vertexPosition;
in vec3 vertexNormal;
in vec2 vertexTexCoord;
in vec4 vertexColor;
uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;
out vec3 worldPos;
out vec3 normal;
out vec2 uv;
out vec4 color;
void main() {
    worldPos = (matModel * vec4(vertexPosition, 1.0)).xyz;
    normal = mat3(matNormal) * vertexNormal;
    uv = vertexTexCoord;
    color = vertexColor;
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
