#version 330 core
in vec3 vWorldPos;
in vec3 vNormal;
in vec3 vColor;

uniform vec3 uTint;
uniform int uMaterialType;
uniform float uTime;
uniform vec3 uCamPos;
uniform bool uEsMira;

out vec4 FragColor;

float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

void main() {
    if (uEsMira) {
        FragColor = vec4(uTint, 1.0);
        return;
    }

    vec3 N = normalize(vNormal);
    if (length(N) < 0.001) {
        N = vec3(0.0, 1.0, 0.0);
    }

    vec3 V = normalize(uCamPos - vWorldPos);
    vec3 dirLuz = normalize(vec3(0.42, 0.85, 0.32));
    vec3 luzRelleno = normalize(vec3(-0.55, 0.35, -0.45));
    vec3 H = normalize(dirLuz + V);

    float difusa = max(dot(N, dirLuz), 0.0);
    float relleno = max(dot(N, luzRelleno), 0.0) * 0.28;
    float especular = pow(max(dot(N, H), 0.0), 32.0);
    float rim = pow(1.0 - max(dot(N, V), 0.0), 3.2);
    float iluminacion = 0.34 + 0.68 * difusa + relleno;

    vec3 baseColor = vColor * uTint;
    vec3 colorFinal;

    if (uMaterialType == 0) {
        if (abs(N.y) > 0.7) {
            vec2 grid = abs(fract(vWorldPos.xz * 0.35) - 0.5);
            float borde = smoothstep(0.45, 0.49, max(grid.x, grid.y));
            vec3 techoColor = mix(baseColor * 1.15, vec3(0.10, 0.14, 0.22), borde);
            colorFinal = techoColor * iluminacion + vec3(0.18, 0.35, 0.58) * rim * 0.25;
        } else {
            float coordMuro = (abs(N.x) > 0.5) ? vWorldPos.z : vWorldPos.x;
            vec2 celda = vec2(coordMuro * 1.35, vWorldPos.y * 0.85);
            vec2 idCelda = floor(celda);
            vec2 local = fract(celda);

            float enVentana = step(0.16, local.x) * step(local.x, 0.84) *
                              step(0.18, local.y) * step(local.y, 0.84);

            float pisoTecnico = step(0.92, fract(vWorldPos.y * 0.10));

            float rnd = hash21(idCelda);
            float encendida = step(0.60, rnd) * (1.0 - pisoTecnico);
            float parpadeo = 0.90 + 0.10 * sin(uTime * 1.8 + rnd * 25.0);

            vec3 acero = baseColor * 0.78;
            vec3 cristalOscuro = mix(vec3(0.07, 0.11, 0.19), vec3(0.18, 0.29, 0.45), 0.5 + 0.5 * sin(vWorldPos.y * 0.15));
            vec3 cristalLuz = mix(vec3(1.0, 0.85, 0.48), vec3(0.65, 0.90, 1.0), step(0.84, rnd)) * parpadeo;

            vec3 vidrio = mix(cristalOscuro, cristalLuz, encendida);
            vec3 fachada = mix(acero * iluminacion, vidrio, enVentana * (1.0 - pisoTecnico));
            colorFinal = fachada + vec3(0.16, 0.34, 0.62) * rim * 0.22;
        }
    } else if (uMaterialType == 1) {
        vec2 g = abs(fract(vWorldPos.xz * 0.2) - 0.5);
        float linea = smoothstep(0.47, 0.495, max(g.x, g.y));
        colorFinal = mix(baseColor, baseColor * 2.2 + vec3(0.06, 0.10, 0.18), linea) * iluminacion;
    } else if (uMaterialType == 2) {
        float pulso = 0.90 + 0.12 * sin(uTime * 5.0 + vWorldPos.y * 0.35);
        colorFinal = baseColor * pulso;
    } else if (uMaterialType == 3) {
        vec2 coordPatron = vWorldPos.xy * 12.0 + vWorldPos.zy * 12.0;
        vec2 tejido = abs(fract(coordPatron) - 0.5);
        float trama = smoothstep(0.42, 0.49, max(tejido.x, tejido.y));

        float factorPatron = 0.35;
        vec3 fibra = mix(baseColor * (1.0 - factorPatron * 0.5), baseColor * (1.0 + factorPatron * 0.5), trama);

        colorFinal = fibra * iluminacion + vec3(0.24, 0.26, 0.32) * especular + vec3(0.25, 0.35, 0.55) * rim * 0.30;
    } else {
        colorFinal = baseColor * iluminacion + vec3(0.18) * especular;
    }

    float dist = length(vWorldPos - uCamPos);
    float factorNiebla = clamp((dist - 25.0) / 115.0, 0.0, 0.85);
    vec3 colorCielo = vec3(0.04, 0.06, 0.12);
    colorFinal = mix(colorFinal, colorCielo, factorNiebla);

    FragColor = vec4(colorFinal, 1.0);
}