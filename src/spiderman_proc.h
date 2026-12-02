#pragma once
#include <glad/glad.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <vector>
#include <cmath>

enum class SpiderAnimState {
    Idle,
    Walk,
    Jump,
    Swing
};

struct ProceduralMesh {
    unsigned int vao = 0, vbo = 0, ebo = 0;
    GLsizei indexCount = 0;
};

struct SpiderRigPose {
    glm::vec3 position = glm::vec3(0.0f);
    float yaw = 0.0f;
    float time = 0.0f;
    SpiderAnimState state = SpiderAnimState::Idle;
};

inline ProceduralMesh CreateSphereMesh(int sectors = 20, int stacks = 14) {
    std::vector<float> verts;
    std::vector<unsigned int> indices;

    const float PI = 3.14159265359f;
    for (int i = 0; i <= stacks; ++i) {
        float v = static_cast<float>(i) / stacks;
        float phi = v * PI;
        for (int j = 0; j <= sectors; ++j) {
            float u = static_cast<float>(j) / sectors;
            float theta = u * 2.0f * PI;

            float x = std::sin(phi) * std::cos(theta);
            float y = std::cos(phi);
            float z = std::sin(phi) * std::sin(theta);

            // pos (3), color base (3), normal (3), uv (2)
            verts.insert(verts.end(), { x, y, z, 1.0f, 1.0f, 1.0f, x, y, z, u, v });
        }
    }

    for (int i = 0; i < stacks; ++i) {
        for (int j = 0; j < sectors; ++j) {
            unsigned int first = i * (sectors + 1) + j;
            unsigned int second = first + sectors + 1;
            indices.push_back(first);
            indices.push_back(second);
            indices.push_back(first + 1);

            indices.push_back(second);
            indices.push_back(second + 1);
            indices.push_back(first + 1);
        }
    }

    ProceduralMesh mesh;
    mesh.indexCount = static_cast<GLsizei>(indices.size());
    glGenVertexArrays(1, &mesh.vao);
    glGenBuffers(1, &mesh.vbo);
    glGenBuffers(1, &mesh.ebo);

    glBindVertexArray(mesh.vao);
    glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
    glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(float), verts.data(), GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mesh.ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);

    const GLsizei stride = 11 * sizeof(float);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);
    glEnableVertexAttribArray(0);

    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);

    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, stride, (void*)(6 * sizeof(float)));
    glEnableVertexAttribArray(2);

    glBindVertexArray(0);
    return mesh;
}

inline void DrawLimbSegment(
    unsigned int programa,
    const ProceduralMesh& sphere,
    const glm::mat4& vista,
    const glm::mat4& proyeccion,
    const glm::mat4& parentMat,
    const glm::vec3& localOffset,
    const glm::vec3& localRotEuler,
    const glm::vec3& scale,
    const glm::vec3& color,
    int matType
) {
    glm::mat4 m = parentMat;
    m = glm::translate(m, localOffset);
    m = glm::rotate(m, localRotEuler.y, glm::vec3(0.0f, 1.0f, 0.0f));
    m = glm::rotate(m, localRotEuler.x, glm::vec3(1.0f, 0.0f, 0.0f));
    m = glm::rotate(m, localRotEuler.z, glm::vec3(0.0f, 0.0f, 1.0f));
    m = glm::scale(m, scale);

    glm::mat4 mvp = proyeccion * vista * m;

    glUniformMatrix4fv(glGetUniformLocation(programa, "uModel"), 1, GL_FALSE, glm::value_ptr(m));
    glUniformMatrix4fv(glGetUniformLocation(programa, "uMVP"), 1, GL_FALSE, glm::value_ptr(mvp));
    glUniform3fv(glGetUniformLocation(programa, "uTint"), 1, glm::value_ptr(color));
    glUniform1i(glGetUniformLocation(programa, "uMaterialType"), matType);
    glUniform1i(glGetUniformLocation(programa, "uEsMira"), 0);
    glUniform1i(glGetUniformLocation(programa, "uMVPIncluyeModel"), 1);

    glBindVertexArray(sphere.vao);
    glDrawElements(GL_TRIANGLES, sphere.indexCount, GL_UNSIGNED_INT, 0);
}

inline void RenderProceduralSpiderMan(
    unsigned int programa,
    const ProceduralMesh& sphere,
    const glm::mat4& vista,
    const glm::mat4& proyeccion,
    const SpiderRigPose& pose
) {
    const glm::vec3 RED(0.85f, 0.10f, 0.14f);
    const glm::vec3 BLUE(0.10f, 0.24f, 0.72f);
    const glm::vec3 WHITE(0.96f, 0.96f, 0.98f);

    float t = pose.time;
    float walkPhase = std::sin(t * 10.0f);
    float legSwing = (pose.state == SpiderAnimState::Walk) ? walkPhase * 0.75f :
                     (pose.state == SpiderAnimState::Swing) ? 0.60f :
                     (pose.state == SpiderAnimState::Jump) ? -0.45f : 0.04f;
    float armSwingL = (pose.state == SpiderAnimState::Swing) ? -1.85f : -legSwing * 0.85f;
    float armSwingR = (pose.state == SpiderAnimState::Walk) ? legSwing * 0.85f :
                      (pose.state == SpiderAnimState::Jump) ? -0.75f : -0.20f;
    float bobY = (pose.state == SpiderAnimState::Walk) ? std::abs(std::cos(t * 10.0f)) * 0.08f : 0.0f;

    glm::mat4 root(1.0f);
    root = glm::translate(root, pose.position + glm::vec3(0.0f, bobY, 0.0f));
    root = glm::rotate(root, pose.yaw, glm::vec3(0.0f, 1.0f, 0.0f));

    if (pose.state == SpiderAnimState::Swing) {
        root = glm::rotate(root, 0.35f * std::sin(t * 3.0f), glm::vec3(1.0f, 0.0f, 0.0f));
    }

    // Torso (matType 3 aplica el patrón de traje en tu basic.frag)
    glm::mat4 torso = glm::translate(root, glm::vec3(0.0f, 0.35f, 0.0f));
    DrawLimbSegment(programa, sphere, vista, proyeccion, torso, glm::vec3(0.0f), glm::vec3(0.0f),
                    glm::vec3(0.28f, 0.38f, 0.18f), RED, 3);

    // Cabeza
    DrawLimbSegment(programa, sphere, vista, proyeccion, torso, glm::vec3(0.0f, 0.50f, 0.02f), glm::vec3(0.0f),
                    glm::vec3(0.19f, 0.21f, 0.20f), RED, 3);

    // Ojos blancos
    DrawLimbSegment(programa, sphere, vista, proyeccion, torso, glm::vec3(-0.07f, 0.52f, 0.20f), glm::vec3(0.0f, 0.0f, -0.25f),
                    glm::vec3(0.055f, 0.032f, 0.02f), WHITE, 2);
    DrawLimbSegment(programa, sphere, vista, proyeccion, torso, glm::vec3(0.07f, 0.52f, 0.20f), glm::vec3(0.0f, 0.0f, 0.25f),
                    glm::vec3(0.055f, 0.032f, 0.02f), WHITE, 2);

    // Brazos
    glm::mat4 shoulderL = glm::translate(torso, glm::vec3(-0.32f, 0.24f, 0.0f));
    DrawLimbSegment(programa, sphere, vista, proyeccion, shoulderL, glm::vec3(-0.16f, -0.05f, 0.0f), glm::vec3(armSwingL, 0.0f, 0.2f),
                    glm::vec3(0.20f, 0.085f, 0.085f), RED, 3);

    glm::mat4 shoulderR = glm::translate(torso, glm::vec3(0.32f, 0.24f, 0.0f));
    DrawLimbSegment(programa, sphere, vista, proyeccion, shoulderR, glm::vec3(0.16f, -0.05f, 0.0f), glm::vec3(armSwingR, 0.0f, -0.2f),
                    glm::vec3(0.20f, 0.085f, 0.085f), RED, 3);

    // Piernas
    DrawLimbSegment(programa, sphere, vista, proyeccion, torso, glm::vec3(-0.13f, -0.52f, 0.0f), glm::vec3(legSwing, 0.0f, 0.0f),
                    glm::vec3(0.105f, 0.34f, 0.115f), BLUE, 3);

    DrawLimbSegment(programa, sphere, vista, proyeccion, torso, glm::vec3(0.13f, -0.52f, 0.0f), glm::vec3(-legSwing, 0.0f, 0.0f),
                    glm::vec3(0.105f, 0.34f, 0.115f), BLUE, 3);
}