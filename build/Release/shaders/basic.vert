#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aColor;
layout (location = 2) in vec3 aNormal;

uniform mat4 uModel;
uniform mat4 uMVP;
uniform bool uEsMira;
uniform bool uMVPIncluyeModel;

out vec3 vWorldPos;
out vec3 vNormal;
out vec3 vColor;

void main() {
    if (uEsMira) {
        vWorldPos = vec3(0.0);
        vNormal = vec3(0.0, 0.0, 1.0);
        vColor = aColor;
        gl_Position = uModel * vec4(aPos.xy, 0.0, 1.0);
        return;
    }

    vec4 localPos = vec4(aPos, 1.0);

    vec4 worldPos = uModel * localPos;
    vWorldPos = worldPos.xyz;
    vNormal = normalize(mat3(uModel) * aNormal);
    vColor = aColor;

    gl_Position = uMVPIncluyeModel ? (uMVP * localPos) : (uMVP * worldPos);
}