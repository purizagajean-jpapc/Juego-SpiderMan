#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "spiderman_proc.h"

struct Cubo3D {
    glm::vec3 pos;
    glm::vec3 escala;
    glm::vec3 vel;
    glm::vec3 rot;
    glm::vec3 tint;
};

enum class LadoTelarana {
    Ninguno,
    Derecha,   // Tecla Q
    Izquierda  // Tecla E
};

class Combatiente3D {
protected:
    Cubo3D cuerpo;
    int hp;
    int maxHp;
    int ataque;
    float cooldownAtaque;
    float animAtaque;
    bool golpeDerecha;

public:
    Combatiente3D(const Cubo3D& cuboInicial, int vidaMax, int poderAtaque)
        : cuerpo(cuboInicial),
          hp(vidaMax),
          maxHp(vidaMax),
          ataque(poderAtaque),
          cooldownAtaque(0.0f),
          animAtaque(0.0f),
          golpeDerecha(true) {}

    virtual ~Combatiente3D() = default;

    int getHp() const { return hp; }
    int getMaxHp() const { return maxHp; }
    int getAtaque() const { return ataque; }
    bool estaVivo() const { return hp > 0; }
    float getAnimAtaque() const { return animAtaque; }
    bool esGolpeDerecha() const { return golpeDerecha; }

    const Cubo3D& getCubo() const { return cuerpo; }
    Cubo3D& getCuboMutable() { return cuerpo; }

    void reiniciarVida() {
        hp = maxHp;
        cooldownAtaque = 0.0f;
        animAtaque = 0.0f;
        golpeDerecha = true;
    }

    void tickTimers(float dt) {
        if (cooldownAtaque > 0.0f) {
            cooldownAtaque = std::max(0.0f, cooldownAtaque - dt);
        }
        if (animAtaque > 0.0f) {
            animAtaque = std::max(0.0f, animAtaque - dt);
        }
    }

    bool puedeAtacar() const {
        return estaVivo() && cooldownAtaque <= 0.0f;
    }

    void resetCooldown(float segundos) {
        cooldownAtaque = segundos;
    }

    virtual void recibirDanio(int cantidad) {
        if (!estaVivo() || cantidad <= 0) return;
        hp = std::max(0, hp - cantidad);
    }

    virtual bool atacar(Combatiente3D& objetivo) = 0;
};

class JugadorSpiderMan : public Combatiente3D {
public:
    explicit JugadorSpiderMan(const Cubo3D& cuboInicial)
        : Combatiente3D(cuboInicial, 100, 25) {}

    bool atacar(Combatiente3D& objetivo) override {
        if (!estaVivo()) return false;

        bool brazoUsado = golpeDerecha;
        golpeDerecha = !golpeDerecha;
        animAtaque = 0.28f;
        resetCooldown(0.22f);

        if (!objetivo.estaVivo()) return brazoUsado;

        float dist = glm::length(objetivo.getCubo().pos - cuerpo.pos);
        if (dist <= 5.2f) {
            objetivo.recibirDanio(ataque);
        }
        return brazoUsado;
    }
};

class EnemigoVenom : public Combatiente3D {
private:
    bool telaranaActiva;
    glm::vec3 puntoAncla;
    float longitudCuerda;
    float cooldownWeb;
    float cooldownSalto;
    bool enSuelo;
    bool trepandoMuro;

public:
    explicit EnemigoVenom(const Cubo3D& cuboInicial)
        : Combatiente3D(cuboInicial, 300, 15),
          telaranaActiva(false),
          puntoAncla(0.0f),
          longitudCuerda(0.0f),
          cooldownWeb(0.0f),
          cooldownSalto(0.8f),
          enSuelo(false),
          trepandoMuro(false) {}

    bool tieneTelaranaActiva() const { return telaranaActiva; }
    glm::vec3 getPuntoAncla() const { return puntoAncla; }
    bool estaTrepando() const { return trepandoMuro; }

    void resetearEstado() {
        reiniciarVida();
        telaranaActiva = false;
        puntoAncla = glm::vec3(0.0f);
        longitudCuerda = 0.0f;
        cooldownWeb = 999.0f;
        cooldownSalto = 0.8f;
        enSuelo = false;
        trepandoMuro = false;
    }

    void actualizarIA(
        float dt,
        const glm::vec3& posJugador,
        const std::vector<Cubo3D>& edificios,
        float gravedad,
        float limiteMapa
    ) {
        tickTimers(dt);
        if (cooldownSalto > 0.0f) {
            cooldownSalto = std::max(0.0f, cooldownSalto - dt);
        }

        if (!estaVivo()) {
            telaranaActiva = false;
            trepandoMuro = false;
            cuerpo.vel = glm::vec3(0.0f);
            return;
        }

        const float mitadAncho = cuerpo.escala.x * 0.5f;
        const float mitadAlto  = cuerpo.escala.y * 0.5f;
        const float mitadProf  = cuerpo.escala.z * 0.5f;

        glm::vec3 delta = posJugador - cuerpo.pos;
        glm::vec3 planoXZ(delta.x, 0.0f, delta.z);
        float distXZ = glm::length(planoXZ);
        glm::vec3 dirXZ = (distXZ > 0.01f) ? (planoXZ / distXZ) : glm::vec3(0.0f);

        const float velPersecucion = 7.2f;
        const float velEscaladaRapida = 21.0f;
        const float fuerzaSaltoVenom = 18.5f;

        bool muroCerca = false;
        glm::vec3 empujonMuro(0.0f);
        if (distXZ > 1.2f) {
            glm::vec3 sonda = cuerpo.pos + dirXZ * (mitadAncho + 0.65f);
            for (const auto& b : edificios) {
                float bMitadX = b.escala.x * 0.5f;
                float bMitadY = b.escala.y * 0.5f;
                float bMitadZ = b.escala.z * 0.5f;
                float techoY = b.pos.y + bMitadY;
                float baseY = b.pos.y - bMitadY;

                bool dentroY = ((cuerpo.pos.y + mitadAlto) > baseY) && ((cuerpo.pos.y - mitadAlto) < (techoY - 0.15f));
                bool tocaX = std::abs(sonda.x - b.pos.x) < (bMitadX + 0.25f);
                bool tocaZ = std::abs(sonda.z - b.pos.z) < (bMitadZ + 0.25f);

                if (dentroY && tocaX && tocaZ) {
                    muroCerca = true;
                    empujonMuro = dirXZ * 2.2f;
                    break;
                }
            }
        }

        trepandoMuro = muroCerca && (posJugador.y > cuerpo.pos.y - 0.5f || distXZ > 3.5f);

        if (distXZ > 1.7f) {
            cuerpo.vel.x = dirXZ.x * velPersecucion + empujonMuro.x;
            cuerpo.vel.z = dirXZ.z * velPersecucion + empujonMuro.z;
            cuerpo.rot.y = std::atan2(dirXZ.x, dirXZ.z);
        } else {
            cuerpo.vel.x = 0.0f;
            cuerpo.vel.z = 0.0f;
        }

        bool quiereSaltar = ((posJugador.y - cuerpo.pos.y) > 2.2f) || (distXZ > 11.0f && !trepandoMuro);
        if (enSuelo && !trepandoMuro && quiereSaltar && cooldownSalto <= 0.0f) {
            cuerpo.vel.y = fuerzaSaltoVenom;
            if (distXZ > 0.5f) {
                cuerpo.vel.x += dirXZ.x * 5.0f;
                cuerpo.vel.z += dirXZ.z * 5.0f;
            }
            enSuelo = false;
            cooldownSalto = 1.45f;
        }

        if (trepandoMuro) {
            cuerpo.vel.y = velEscaladaRapida;
            enSuelo = false;
        } else {
            cuerpo.vel.y += gravedad * dt;
        }

        enSuelo = false;
        cuerpo.pos.y += cuerpo.vel.y * dt;

        if (cuerpo.pos.y - mitadAlto <= 0.0f) {
            cuerpo.pos.y = mitadAlto;
            cuerpo.vel.y = 0.0f;
            enSuelo = true;
        }

        for (const auto& b : edificios) {
            float bMitadX = b.escala.x * 0.5f;
            float bMitadY = b.escala.y * 0.5f;
            float bMitadZ = b.escala.z * 0.5f;
            float techoY = b.pos.y + bMitadY;
            float pisoEdificioY = b.pos.y - bMitadY;

            bool dentroXZ = (std::abs(cuerpo.pos.x - b.pos.x) < (mitadAncho + bMitadX - 0.02f)) &&
                            (std::abs(cuerpo.pos.z - b.pos.z) < (mitadProf + bMitadZ - 0.02f));

            if (dentroXZ) {
                if (cuerpo.vel.y <= 0.0f &&
                    (cuerpo.pos.y - mitadAlto) <= techoY + 0.08f &&
                    (cuerpo.pos.y - mitadAlto) >= pisoEdificioY) {
                    cuerpo.pos.y = techoY + mitadAlto;
                    cuerpo.vel.y = 0.0f;
                    enSuelo = true;
                } else if (cuerpo.vel.y > 0.0f && !trepandoMuro &&
                           (cuerpo.pos.y + mitadAlto) >= pisoEdificioY &&
                           (cuerpo.pos.y - mitadAlto) < pisoEdificioY) {
                    cuerpo.pos.y = pisoEdificioY - mitadAlto;
                    cuerpo.vel.y = 0.0f;
                }
            }
        }

        cuerpo.pos.x += cuerpo.vel.x * dt;
        cuerpo.pos.x = std::clamp(cuerpo.pos.x, -limiteMapa, limiteMapa);
        for (const auto& b : edificios) {
            float bMitadX = b.escala.x * 0.5f;
            float bMitadY = b.escala.y * 0.5f;
            float bMitadZ = b.escala.z * 0.5f;
            float techoY = b.pos.y + bMitadY;
            float baseY = b.pos.y - bMitadY;

            bool chocaAltura = ((cuerpo.pos.y - mitadAlto) < (techoY - 0.08f)) &&
                               ((cuerpo.pos.y + mitadAlto) > baseY);
            bool chocaZ = std::abs(cuerpo.pos.z - b.pos.z) < (mitadProf + bMitadZ);
            bool chocaX = std::abs(cuerpo.pos.x - b.pos.x) < (mitadAncho + bMitadX);

            if (chocaAltura && chocaZ && chocaX) {
                if (cuerpo.pos.x < b.pos.x) {
                    cuerpo.pos.x = b.pos.x - (bMitadX + mitadAncho);
                } else {
                    cuerpo.pos.x = b.pos.x + (bMitadX + mitadAncho);
                }
                cuerpo.vel.x = 0.0f;
            }
        }

        cuerpo.pos.z += cuerpo.vel.z * dt;
        cuerpo.pos.z = std::clamp(cuerpo.pos.z, -limiteMapa, limiteMapa);
        for (const auto& b : edificios) {
            float bMitadX = b.escala.x * 0.5f;
            float bMitadY = b.escala.y * 0.5f;
            float bMitadZ = b.escala.z * 0.5f;
            float techoY = b.pos.y + bMitadY;
            float baseY = b.pos.y - bMitadY;

            bool chocaAltura = ((cuerpo.pos.y - mitadAlto) < (techoY - 0.08f)) &&
                               ((cuerpo.pos.y + mitadAlto) > baseY);
            bool chocaX = std::abs(cuerpo.pos.x - b.pos.x) < (mitadAncho + bMitadX);
            bool chocaZ = std::abs(cuerpo.pos.z - b.pos.z) < (mitadProf + bMitadZ);

            if (chocaAltura && chocaX && chocaZ) {
                if (cuerpo.pos.z < b.pos.z) {
                    cuerpo.pos.z = b.pos.z - (bMitadZ + mitadProf);
                } else {
                    cuerpo.pos.z = b.pos.z + (bMitadZ + mitadProf);
                }
                cuerpo.vel.z = 0.0f;
            }
        }
    }

    bool atacar(Combatiente3D& objetivo) override {
        if (!puedeAtacar() || !objetivo.estaVivo()) return false;
        float dist = glm::length(objetivo.getCubo().pos - cuerpo.pos);
        if (dist <= 3.2f) {
            golpeDerecha = !golpeDerecha;
            animAtaque = 0.36f;
            objetivo.recibirDanio(ataque);
            resetCooldown(1.35f);
            return true;
        }
        return false;
    }
};

struct TelemetriaF3 {
    glm::vec3 pos = glm::vec3(0.0f);
    glm::vec3 vel = glm::vec3(0.0f);
    float rapidezTotal = 0.0f;
    float velSuelo = 0.0f;
    float velLanzamiento = 0.0f;
    bool enSuelo = false;
    bool enganchado = false;
    bool caidaLibre = false;
    bool impulsando = false;
    int ladoTelarana = 0;
    glm::vec3 puntoAncla = glm::vec3(0.0f);
    float longitudCuerda = 0.0f;
    float distAncla = 0.0f;
    float velAcercamiento = 0.0f;
    float anguloPenduloDeg = 0.0f;
    bool cuerdaTensa = false;
};

struct EstadoHUD {
    int hpSpider = 100;
    int maxHpSpider = 100;
    int hpVenom = 300;
    int maxHpVenom = 300;
    bool venomActivo = false;
    float ultimaFuerzaNewtons = 0.0f;
    bool ultimoGolpeDerecha = true;
    int monedasRecogidas = 0;
    int totalMonedas = 0;
    float distMonedaCercana = 0.0f;
    std::string dirMonedaCercana = "LISTO";
    bool gameOver = false;
};

struct OverlayF3 {
    bool visible = true;
    unsigned int vao = 0;

    void inicializar(unsigned int v) {
        vao = v;
    }

    static void glyph5x7(char c, unsigned char out[7]) {
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
        const unsigned char blank[7] = {0,0,0,0,0,0,0};
        std::memcpy(out, blank, 7);
        switch (c) {
            case 'A': { unsigned char g[7]={0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}; std::memcpy(out,g,7); break; }
            case 'B': { unsigned char g[7]={0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}; std::memcpy(out,g,7); break; }
            case 'C': { unsigned char g[7]={0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}; std::memcpy(out,g,7); break; }
            case 'D': { unsigned char g[7]={0x1C,0x12,0x11,0x11,0x11,0x12,0x1C}; std::memcpy(out,g,7); break; }
            case 'E': { unsigned char g[7]={0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}; std::memcpy(out,g,7); break; }
            case 'F': { unsigned char g[7]={0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}; std::memcpy(out,g,7); break; }
            case 'G': { unsigned char g[7]={0x0E,0x11,0x10,0x17,0x11,0x11,0x0F}; std::memcpy(out,g,7); break; }
            case 'H': { unsigned char g[7]={0x11,0x11,0x11,0x1F,0x11,0x11,0x11}; std::memcpy(out,g,7); break; }
            case 'I': { unsigned char g[7]={0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}; std::memcpy(out,g,7); break; }
            case 'J': { unsigned char g[7]={0x07,0x02,0x02,0x02,0x02,0x12,0x0C}; std::memcpy(out,g,7); break; }
            case 'K': { unsigned char g[7]={0x11,0x12,0x14,0x18,0x14,0x12,0x11}; std::memcpy(out,g,7); break; }
            case 'L': { unsigned char g[7]={0x10,0x10,0x10,0x10,0x10,0x10,0x1F}; std::memcpy(out,g,7); break; }
            case 'M': { unsigned char g[7]={0x11,0x1B,0x15,0x15,0x11,0x11,0x11}; std::memcpy(out,g,7); break; }
            case 'N': { unsigned char g[7]={0x11,0x19,0x15,0x13,0x11,0x11,0x11}; std::memcpy(out,g,7); break; }
            case 'O': { unsigned char g[7]={0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}; std::memcpy(out,g,7); break; }
            case 'P': { unsigned char g[7]={0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}; std::memcpy(out,g,7); break; }
            case 'Q': { unsigned char g[7]={0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}; std::memcpy(out,g,7); break; }
            case 'R': { unsigned char g[7]={0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}; std::memcpy(out,g,7); break; }
            case 'S': { unsigned char g[7]={0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}; std::memcpy(out,g,7); break; }
            case 'T': { unsigned char g[7]={0x1F,0x04,0x04,0x04,0x04,0x04,0x04}; std::memcpy(out,g,7); break; }
            case 'U': { unsigned char g[7]={0x11,0x11,0x11,0x11,0x11,0x11,0x0E}; std::memcpy(out,g,7); break; }
            case 'V': { unsigned char g[7]={0x11,0x11,0x11,0x11,0x11,0x0A,0x04}; std::memcpy(out,g,7); break; }
            case 'W': { unsigned char g[7]={0x11,0x11,0x11,0x15,0x15,0x1B,0x11}; std::memcpy(out,g,7); break; }
            case 'X': { unsigned char g[7]={0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}; std::memcpy(out,g,7); break; }
            case 'Y': { unsigned char g[7]={0x11,0x11,0x0A,0x04,0x04,0x04,0x04}; std::memcpy(out,g,7); break; }
            case 'Z': { unsigned char g[7]={0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}; std::memcpy(out,g,7); break; }
            case '0': { unsigned char g[7]={0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}; std::memcpy(out,g,7); break; }
            case '1': { unsigned char g[7]={0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}; std::memcpy(out,g,7); break; }
            case '2': { unsigned char g[7]={0x0E,0x11,0x01,0x02,0x04,0x08,0x1F}; std::memcpy(out,g,7); break; }
            case '3': { unsigned char g[7]={0x1E,0x01,0x01,0x0E,0x01,0x01,0x1E}; std::memcpy(out,g,7); break; }
            case '4': { unsigned char g[7]={0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}; std::memcpy(out,g,7); break; }
            case '5': { unsigned char g[7]={0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}; std::memcpy(out,g,7); break; }
            case '6': { unsigned char g[7]={0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}; std::memcpy(out,g,7); break; }
            case '7': { unsigned char g[7]={0x1F,0x01,0x02,0x04,0x08,0x08,0x08}; std::memcpy(out,g,7); break; }
            case '8': { unsigned char g[7]={0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}; std::memcpy(out,g,7); break; }
            case '9': { unsigned char g[7]={0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}; std::memcpy(out,g,7); break; }
            case ':': { unsigned char g[7]={0x00,0x04,0x04,0x00,0x04,0x04,0x00}; std::memcpy(out,g,7); break; }
            case '.': { unsigned char g[7]={0x00,0x00,0x00,0x00,0x00,0x0C,0x0C}; std::memcpy(out,g,7); break; }
            case ',': { unsigned char g[7]={0x00,0x00,0x00,0x00,0x04,0x04,0x08}; std::memcpy(out,g,7); break; }
            case '-': { unsigned char g[7]={0x00,0x00,0x00,0x1F,0x00,0x00,0x00}; std::memcpy(out,g,7); break; }
            case '/': { unsigned char g[7]={0x01,0x02,0x02,0x04,0x08,0x08,0x10}; std::memcpy(out,g,7); break; }
            case '(': { unsigned char g[7]={0x02,0x04,0x08,0x08,0x08,0x04,0x02}; std::memcpy(out,g,7); break; }
            case ')': { unsigned char g[7]={0x08,0x04,0x02,0x02,0x02,0x04,0x08}; std::memcpy(out,g,7); break; }
            case '=': { unsigned char g[7]={0x00,0x00,0x1F,0x00,0x1F,0x00,0x00}; std::memcpy(out,g,7); break; }
            case '>': { unsigned char g[7]={0x10,0x08,0x04,0x02,0x04,0x08,0x10}; std::memcpy(out,g,7); break; }
            case '<': { unsigned char g[7]={0x02,0x04,0x08,0x10,0x08,0x04,0x02}; std::memcpy(out,g,7); break; }
            default: break;
        }
    }

    void rectPx(unsigned int prog, int ancho, int alto, float x, float y, float w, float h, const glm::vec3& color, float tiempo) {
        if (w <= 0.0f || h <= 0.0f) return;
        float ndcX = ((x + w * 0.5f) / static_cast<float>(ancho)) * 2.0f - 1.0f;
        float ndcY = 1.0f - ((y + h * 0.5f) / static_cast<float>(alto)) * 2.0f;
        float ndcW = (w / static_cast<float>(ancho)) * 2.0f;
        float ndcH = (h / static_cast<float>(alto)) * 2.0f;

        glm::mat4 model = glm::translate(glm::mat4(1.0f), glm::vec3(ndcX, ndcY, 0.0f)) *
                          glm::scale(glm::mat4(1.0f), glm::vec3(ndcW, ndcH, 1.0f));
        glm::vec3 cero(0.0f);

        glUniformMatrix4fv(glGetUniformLocation(prog, "uModel"), 1, GL_FALSE, glm::value_ptr(model));
        glUniformMatrix4fv(glGetUniformLocation(prog, "uMVP"), 1, GL_FALSE, glm::value_ptr(model));
        glUniform3fv(glGetUniformLocation(prog, "uTint"), 1, glm::value_ptr(color));
        glUniform3fv(glGetUniformLocation(prog, "uCamPos"), 1, glm::value_ptr(cero));
        glUniform1i(glGetUniformLocation(prog, "uMaterialType"), 2);
        glUniform1f(glGetUniformLocation(prog, "uTime"), tiempo);
        glUniform1i(glGetUniformLocation(prog, "uEsMira"), 1);
        glUniform1i(glGetUniformLocation(prog, "uMVPIncluyeModel"), 1);

        glBindVertexArray(vao);
        glDrawArrays(GL_TRIANGLES, 0, 36);
    }

    void textoPx(unsigned int prog, int ancho, int alto, float x, float y, float escala, const std::string& txt, const glm::vec3& color, float tiempo) {
        float cx = x;
        for (char c : txt) {
            unsigned char rows[7];
            glyph5x7(c, rows);
            for (int r = 0; r < 7; ++r) {
                for (int col = 0; col < 5; ++col) {
                    if (rows[r] & (1 << (4 - col))) {
                        rectPx(prog, ancho, alto, cx + col * escala, y + r * escala, escala, escala, color, tiempo);
                    }
                }
            }
            cx += 6.0f * escala;
        }
    }

    void dibujarHUDCombate(unsigned int programa, int ancho, int alto, float tiempo, const EstadoHUD& hud) {
        glDisable(GL_DEPTH_TEST);
        char buf[128];

        float spW = 330.0f;
        float spH = 110.0f;
        float spX = static_cast<float>(ancho) - spW - 18.0f;
        float spY = 16.0f;

        rectPx(programa, ancho, alto, spX - 2.0f, spY - 2.0f, spW + 4.0f, spH + 4.0f, glm::vec3(0.95f, 0.22f, 0.30f), tiempo);
        rectPx(programa, ancho, alto, spX, spY, spW, spH, glm::vec3(0.06f, 0.08f, 0.14f), tiempo);

        std::snprintf(buf, sizeof(buf), "SPIDER-MAN HP: %d/%d", hud.hpSpider, hud.maxHpSpider);
        textoPx(programa, ancho, alto, spX + 10.0f, spY + 8.0f, 1.8f, buf, glm::vec3(1.00f, 0.92f, 0.92f), tiempo);

        float pctSpider = std::clamp(static_cast<float>(hud.hpSpider) / std::max(1, hud.maxHpSpider), 0.0f, 1.0f);
        rectPx(programa, ancho, alto, spX + 10.0f, spY + 25.0f, spW - 20.0f, 12.0f, glm::vec3(0.22f, 0.08f, 0.10f), tiempo);
        rectPx(programa, ancho, alto, spX + 10.0f, spY + 25.0f, (spW - 20.0f) * pctSpider, 12.0f, glm::vec3(0.95f, 0.18f, 0.25f), tiempo);

        const char* manoTxt = hud.ultimoGolpeDerecha ? "DER" : "IZQ";
        std::snprintf(buf, sizeof(buf), "FUERZA: %.1f N (%s)", hud.ultimaFuerzaNewtons, manoTxt);
        textoPx(programa, ancho, alto, spX + 10.0f, spY + 44.0f, 1.7f, buf, glm::vec3(1.00f, 0.85f, 0.25f), tiempo);

        std::snprintf(buf, sizeof(buf), "MONEDAS: %d/%d", hud.monedasRecogidas, hud.totalMonedas);
        textoPx(programa, ancho, alto, spX + 10.0f, spY + 64.0f, 1.7f, buf, glm::vec3(1.00f, 0.90f, 0.30f), tiempo);

        if (hud.monedasRecogidas < hud.totalMonedas) {
            std::snprintf(buf, sizeof(buf), "RADAR: %s (%.1f M)", hud.dirMonedaCercana.c_str(), hud.distMonedaCercana);
            textoPx(programa, ancho, alto, spX + 10.0f, spY + 84.0f, 1.7f, buf, glm::vec3(0.30f, 1.00f, 0.75f), tiempo);
        } else {
            textoPx(programa, ancho, alto, spX + 10.0f, spY + 84.0f, 1.7f, "VENOM INVOCADO!", glm::vec3(0.85f, 0.40f, 1.00f), tiempo);
        }

        if (hud.venomActivo) {
            float vW = std::min(660.0f, static_cast<float>(ancho) - 60.0f);
            float vH = 40.0f;
            float vX = (static_cast<float>(ancho) - vW) * 0.5f;
            float vY = static_cast<float>(alto) - vH - 22.0f;

            rectPx(programa, ancho, alto, vX - 2.0f, vY - 2.0f, vW + 4.0f, vH + 4.0f, glm::vec3(0.65f, 0.25f, 0.95f), tiempo);
            rectPx(programa, ancho, alto, vX, vY, vW, vH, glm::vec3(0.06f, 0.04f, 0.10f), tiempo);

            float pctVenom = std::clamp(static_cast<float>(hud.hpVenom) / std::max(1, hud.maxHpVenom), 0.0f, 1.0f);
            rectPx(programa, ancho, alto, vX + 8.0f, vY + 19.0f, vW - 16.0f, 14.0f, glm::vec3(0.18f, 0.08f, 0.25f), tiempo);
            rectPx(programa, ancho, alto, vX + 8.0f, vY + 19.0f, (vW - 16.0f) * pctVenom, 14.0f, glm::vec3(0.72f, 0.20f, 1.00f), tiempo);

            std::snprintf(buf, sizeof(buf), "VENOM HP: %d/%d", hud.hpVenom, hud.maxHpVenom);
            textoPx(programa, ancho, alto, vX + 10.0f, vY + 4.0f, 1.7f, buf, glm::vec3(0.92f, 0.80f, 1.00f), tiempo);
        }

        glEnable(GL_DEPTH_TEST);
    }

    void dibujar(unsigned int programa, int ancho, int alto, float tiempo, const TelemetriaF3& t, const EstadoHUD& hud) {
        dibujarHUDCombate(programa, ancho, alto, tiempo, hud);

        if (!visible || ancho <= 0 || alto <= 0) return;

        glDisable(GL_DEPTH_TEST);

        char buf[128];
        float px = 16.0f;
        float py = 16.0f;
        float w = 430.0f;
        float h = 235.0f;

        rectPx(programa, ancho, alto, px - 2.0f, py - 2.0f, w + 4.0f, h + 4.0f, glm::vec3(0.20f, 0.85f, 0.72f), tiempo);
        rectPx(programa, ancho, alto, px, py, w, h, glm::vec3(0.05f, 0.07f, 0.12f), tiempo);

        float lx = px + 14.0f;
        float ly = py + 12.0f;
        float step = 23.0f;

        textoPx(programa, ancho, alto, lx, ly, 2.2f, "TELEMETRIA FISICA 3D (F3)", glm::vec3(0.25f, 1.00f, 0.75f), tiempo);
        ly += step + 4.0f;

        const char* estado = t.enganchado ? (t.ladoTelarana == 1 ? "PENDULO (DER)" : "PENDULO (IZQ)")
                           : (t.caidaLibre ? "CAIDA LIBRE" : (t.enSuelo ? "EN SUELO" : "SALTO / AIRE"));
        glm::vec3 colEstado = t.enganchado ? glm::vec3(0.30f, 0.95f, 1.00f)
                            : (t.caidaLibre ? glm::vec3(1.00f, 0.45f, 0.35f) : glm::vec3(0.95f, 0.95f, 0.95f));
        std::snprintf(buf, sizeof(buf), "ESTADO: %s", estado);
        textoPx(programa, ancho, alto, lx, ly, 2.0f, buf, colEstado, tiempo);
        ly += step;

        float alturaPies = std::max(0.0f, t.pos.y - 0.70f);
        std::snprintf(buf, sizeof(buf), "ALTURA: %.2f M", alturaPies);
        textoPx(programa, ancho, alto, lx, ly, 2.0f, buf, glm::vec3(0.92f, 0.94f, 0.98f), tiempo);
        ly += step;

        float velCaida = (t.vel.y < 0.0f) ? -t.vel.y : 0.0f;
        std::snprintf(buf, sizeof(buf), "VEL CAIDA: %.2f M/S (VY: %.2f)", velCaida, t.vel.y);
        textoPx(programa, ancho, alto, lx, ly, 2.0f, buf, glm::vec3(1.00f, 0.85f, 0.35f), tiempo);
        ly += step;

        std::snprintf(buf, sizeof(buf), "RAPIDEZ TOTAL: %.2f M/S", t.rapidezTotal);
        textoPx(programa, ancho, alto, lx, ly, 2.0f, buf, glm::vec3(0.92f, 0.94f, 0.98f), tiempo);
        ly += step;

        float L = std::max(t.distAncla, 0.1f);
        float rad = glm::radians(t.anguloPenduloDeg);
        float vt2 = std::max(0.0f, t.rapidezTotal * t.rapidezTotal - t.velAcercamiento * t.velAcercamiento);
        float tensionEsp = t.enganchado ? (25.0f * std::cos(rad) + vt2 / L) : 0.0f;
        std::snprintf(buf, sizeof(buf), "ANGULO: %.1f DEG | TENSION: %.1f", t.anguloPenduloDeg, tensionEsp);
        textoPx(programa, ancho, alto, lx, ly, 2.0f, buf, glm::vec3(0.45f, 0.90f, 1.00f), tiempo);
        ly += step;

        std::snprintf(buf, sizeof(buf), "DIST TELARANA: %.2f M (L: %.2f)", t.distAncla, t.longitudCuerda);
        textoPx(programa, ancho, alto, lx, ly, 2.0f, buf, glm::vec3(0.92f, 0.94f, 0.98f), tiempo);
        ly += step;

        std::snprintf(buf, sizeof(buf), "POS: (%.1f, %.1f, %.1f)", t.pos.x, t.pos.y, t.pos.z);
        textoPx(programa, ancho, alto, lx, ly, 2.0f, buf, glm::vec3(0.70f, 0.78f, 0.90f), tiempo);

        glEnable(GL_DEPTH_TEST);
    }
};

static float camYaw = -90.0f;
static float camPitch = 16.0f;
static float ultimoMouseX = 640.0f;
static float ultimoMouseY = 360.0f;
static bool primerMouse = true;
static bool mouseCapturado = true;

static bool clickIzqPendiente = false;
static float gRapidezActual = 0.0f;

static std::string leerArchivo(const std::string& ruta) {
    std::ifstream archivo(ruta);
    if (!archivo.is_open()) {
        std::cerr << "Error al abrir archivo: " << ruta << "\n";
        return "";
    }
    std::stringstream buffer;
    buffer << archivo.rdbuf();
    return buffer.str();
}

static unsigned int compilarShader(unsigned int tipo, const char* fuente) {
    unsigned int shader = glCreateShader(tipo);
    glShaderSource(shader, 1, &fuente, nullptr);
    glCompileShader(shader);

    int ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512];
        glGetShaderInfoLog(shader, 512, nullptr, log);
        std::cerr << "Error compilando shader:\n" << log << "\n";
    }
    return shader;
}

static unsigned int crearPrograma(const std::string& rutaVert, const std::string& rutaFrag) {
    std::string codigoVert = leerArchivo(rutaVert);
    std::string codigoFrag = leerArchivo(rutaFrag);

    unsigned int vs = compilarShader(GL_VERTEX_SHADER, codigoVert.c_str());
    unsigned int fs = compilarShader(GL_FRAGMENT_SHADER, codigoFrag.c_str());

    unsigned int prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);

    int ok = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[512];
        glGetProgramInfoLog(prog, 512, nullptr, log);
        std::cerr << "Error enlazando programa:\n" << log << "\n";
    }

    glDeleteShader(vs);
    glDeleteShader(fs);
    return prog;
}

static void dibujarMatrizCubo(
    unsigned int programa,
    unsigned int VAO,
    const glm::mat4& model,
    const glm::mat4& vista,
    const glm::mat4& proyeccion,
    const glm::vec3& tint,
    const glm::vec3& posCam,
    int materialType,
    float tiempo,
    bool esMira = false
) {
    glm::mat4 mvp = proyeccion * vista * model;

    glUniformMatrix4fv(glGetUniformLocation(programa, "uModel"), 1, GL_FALSE, glm::value_ptr(model));
    glUniformMatrix4fv(glGetUniformLocation(programa, "uMVP"), 1, GL_FALSE, glm::value_ptr(mvp));
    glUniform3fv(glGetUniformLocation(programa, "uTint"), 1, glm::value_ptr(tint));
    glUniform3fv(glGetUniformLocation(programa, "uCamPos"), 1, glm::value_ptr(posCam));
    glUniform1i(glGetUniformLocation(programa, "uMaterialType"), materialType);
    glUniform1f(glGetUniformLocation(programa, "uTime"), tiempo);
    glUniform1i(glGetUniformLocation(programa, "uEsMira"), esMira ? 1 : 0);
    glUniform1i(glGetUniformLocation(programa, "uMVPIncluyeModel"), 1);

    glBindVertexArray(VAO);
    glDrawArrays(GL_TRIANGLES, 0, 36);
}

static void dibujarCubo(
    unsigned int programa,
    unsigned int VAO,
    const Cubo3D& cubo,
    const glm::mat4& vista,
    const glm::mat4& proyeccion,
    const glm::vec3& posCam,
    int materialType,
    float tiempo
) {
    glm::mat4 model(1.0f);
    model = glm::translate(model, cubo.pos);
    model = glm::rotate(model, cubo.rot.x, glm::vec3(1.0f, 0.0f, 0.0f));
    model = glm::rotate(model, cubo.rot.y, glm::vec3(0.0f, 1.0f, 0.0f));
    model = glm::rotate(model, cubo.rot.z, glm::vec3(0.0f, 0.0f, 1.0f));
    model = glm::scale(model, cubo.escala);

    dibujarMatrizCubo(programa, VAO, model, vista, proyeccion, cubo.tint, posCam, materialType, tiempo, false);
}

static void dibujarVenomArticulado(
    unsigned int programa,
    unsigned int VAO,
    const EnemigoVenom& venom,
    const glm::mat4& vista,
    const glm::mat4& proyeccion,
    const glm::vec3& posCam,
    float tiempo
) {
    if (!venom.estaVivo()) return;

    const Cubo3D& c = venom.getCubo();
    float tAtk = venom.getAnimAtaque();
    float pulso = (tAtk > 0.0f) ? std::sin((tAtk / 0.36f) * glm::pi<float>()) : 0.0f;
    bool der = venom.esGolpeDerecha();

    glm::mat4 raiz(1.0f);
    raiz = glm::translate(raiz, c.pos - glm::vec3(0.0f, c.escala.y * 0.5f, 0.0f));
    raiz = glm::rotate(raiz, c.rot.y + pulso * (der ? 0.35f : -0.35f), glm::vec3(0.0f, 1.0f, 0.0f));

    glm::vec3 negroVenom(0.06f, 0.06f, 0.09f);
    glm::vec3 pechoBlanco(0.92f, 0.94f, 0.98f);
    glm::vec3 ojosBlancos(0.98f, 0.98f, 1.00f);
    glm::vec3 lenguaRoja(0.75f, 0.08f, 0.14f);

    float zancada = std::sin(tiempo * 5.0f) * 0.25f;
    glm::mat4 piernaIzq = raiz * glm::translate(glm::mat4(1.0f), glm::vec3(-0.30f, 0.45f, zancada)) * glm::scale(glm::mat4(1.0f), glm::vec3(0.34f, 0.90f, 0.38f));
    glm::mat4 piernaDer = raiz * glm::translate(glm::mat4(1.0f), glm::vec3( 0.30f, 0.45f,-zancada)) * glm::scale(glm::mat4(1.0f), glm::vec3(0.34f, 0.90f, 0.38f));
    dibujarMatrizCubo(programa, VAO, piernaIzq, vista, proyeccion, negroVenom, posCam, 0, tiempo, false);
    dibujarMatrizCubo(programa, VAO, piernaDer, vista, proyeccion, negroVenom, posCam, 0, tiempo, false);

    glm::mat4 torso = raiz * glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 1.35f, pulso * 0.18f)) * glm::scale(glm::mat4(1.0f), glm::vec3(1.18f, 1.05f, 0.68f));
    dibujarMatrizCubo(programa, VAO, torso, vista, proyeccion, negroVenom, posCam, 0, tiempo, false);

    glm::mat4 emblema = raiz * glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 1.38f, 0.35f + pulso * 0.18f)) * glm::scale(glm::mat4(1.0f), glm::vec3(0.55f, 0.42f, 0.06f));
    dibujarMatrizCubo(programa, VAO, emblema, vista, proyeccion, pechoBlanco, posCam, 2, tiempo, false);

    glm::mat4 cabeza = raiz * glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 2.12f, 0.12f + pulso * 0.25f)) * glm::scale(glm::mat4(1.0f), glm::vec3(0.56f, 0.54f, 0.62f));
    dibujarMatrizCubo(programa, VAO, cabeza, vista, proyeccion, negroVenom, posCam, 0, tiempo, false);

    glm::mat4 ojoIzq = raiz * glm::translate(glm::mat4(1.0f), glm::vec3(-0.15f, 2.18f, 0.43f + pulso * 0.25f)) * glm::rotate(glm::mat4(1.0f), 0.28f, glm::vec3(0.0f, 0.0f, 1.0f)) * glm::scale(glm::mat4(1.0f), glm::vec3(0.16f, 0.08f, 0.05f));
    glm::mat4 ojoDer = raiz * glm::translate(glm::mat4(1.0f), glm::vec3( 0.15f, 2.18f, 0.43f + pulso * 0.25f)) * glm::rotate(glm::mat4(1.0f),-0.28f, glm::vec3(0.0f, 0.0f, 1.0f)) * glm::scale(glm::mat4(1.0f), glm::vec3(0.16f, 0.08f, 0.05f));
    dibujarMatrizCubo(programa, VAO, ojoIzq, vista, proyeccion, ojosBlancos, posCam, 2, tiempo, false);
    dibujarMatrizCubo(programa, VAO, ojoDer, vista, proyeccion, ojosBlancos, posCam, 2, tiempo, false);

    if (pulso > 0.25f) {
        glm::mat4 lengua = raiz * glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 1.98f, 0.52f + pulso * 0.35f)) * glm::scale(glm::mat4(1.0f), glm::vec3(0.10f, 0.05f, 0.35f * pulso));
        dibujarMatrizCubo(programa, VAO, lengua, vista, proyeccion, lenguaRoja, posCam, 2, tiempo, false);
    }

    float extIzq = (!der) ? pulso : 0.0f;
    float extDer = ( der) ? pulso : 0.0f;

    glm::mat4 brazoIzq = raiz *
                         glm::translate(glm::mat4(1.0f), glm::vec3(-0.78f, 1.42f + extIzq * 0.15f, 0.10f + extIzq * 0.85f)) *
                         glm::rotate(glm::mat4(1.0f), -extIzq * 1.15f, glm::vec3(1.0f, 0.0f, 0.0f)) *
                         glm::scale(glm::mat4(1.0f), glm::vec3(0.38f, 0.38f, 1.15f));

    glm::mat4 brazoDer = raiz *
                         glm::translate(glm::mat4(1.0f), glm::vec3( 0.78f, 1.42f + extDer * 0.15f, 0.10f + extDer * 0.85f)) *
                         glm::rotate(glm::mat4(1.0f), -extDer * 1.15f, glm::vec3(1.0f, 0.0f, 0.0f)) *
                         glm::scale(glm::mat4(1.0f), glm::vec3(0.38f, 0.38f, 1.15f));

    dibujarMatrizCubo(programa, VAO, brazoIzq, vista, proyeccion, negroVenom, posCam, 0, tiempo, false);
    dibujarMatrizCubo(programa, VAO, brazoDer, vista, proyeccion, negroVenom, posCam, 0, tiempo, false);
}

static glm::vec3 posicionManoJugador(const Cubo3D& jugador, bool derecha) {
    glm::mat4 base(1.0f);
    base = glm::translate(base, jugador.pos);
    base = glm::rotate(base, jugador.rot.y, glm::vec3(0.0f, 1.0f, 0.0f));

    float ladoX = derecha ? 0.31f : -0.31f;
    glm::vec4 manoLocal(ladoX, 0.36f, 0.25f, 1.0f);
    return glm::vec3(base * manoLocal);
}

static void dibujarTelarana(
    unsigned int programa,
    unsigned int VAO,
    const glm::vec3& inicio,
    const glm::vec3& fin,
    const glm::mat4& vista,
    const glm::mat4& proyeccion,
    const glm::vec3& posCam,
    const glm::vec3& color,
    float tiempo
) {
    glm::vec3 diff = fin - inicio;
    float largo = glm::length(diff);
    if (largo < 0.05f) return;

    glm::vec3 dir = diff / largo;
    glm::vec3 centro = (inicio + fin) * 0.5f;

    glm::vec3 up(0.0f, 1.0f, 0.0f);
    glm::mat4 rotacion(1.0f);
    float cosTheta = glm::clamp(glm::dot(up, dir), -1.0f, 1.0f);
    if (cosTheta < -0.9999f) {
        rotacion = glm::rotate(glm::mat4(1.0f), glm::pi<float>(), glm::vec3(1.0f, 0.0f, 0.0f));
    } else if (cosTheta < 0.9999f) {
        glm::vec3 eje = glm::normalize(glm::cross(up, dir));
        float angulo = std::acos(cosTheta);
        rotacion = glm::rotate(glm::mat4(1.0f), angulo, eje);
    }

    glm::mat4 model = glm::translate(glm::mat4(1.0f), centro) *
                      rotacion *
                      glm::scale(glm::mat4(1.0f), glm::vec3(0.06f, largo, 0.06f));

    dibujarMatrizCubo(programa, VAO, model, vista, proyeccion, color, posCam, 2, tiempo, false);
}

static bool raycastEdificios(
    const glm::vec3& origen,
    const glm::vec3& dir,
    float alcanceMax,
    const std::vector<Cubo3D>& edificios,
    glm::vec3& puntoImpacto
) {
    bool encontro = false;
    float mejorT = alcanceMax;

    for (const auto& b : edificios) {
        glm::vec3 minBox = b.pos - b.escala * 0.5f;
        glm::vec3 maxBox = b.pos + b.escala * 0.5f;

        float tmin = 0.0f;
        float tmax = mejorT;
        bool impacta = true;

        for (int eje = 0; eje < 3; ++eje) {
            if (std::abs(dir[eje]) < 1e-6f) {
                if (origen[eje] < minBox[eje] || origen[eje] > maxBox[eje]) {
                    impacta = false;
                    break;
                }
            } else {
                float invD = 1.0f / dir[eje];
                float t1 = (minBox[eje] - origen[eje]) * invD;
                float t2 = (maxBox[eje] - origen[eje]) * invD;
                if (t1 > t2) std::swap(t1, t2);
                tmin = std::max(tmin, t1);
                tmax = std::min(tmax, t2);
                if (tmin > tmax) {
                    impacta = false;
                    break;
                }
            }
        }

        if (impacta && tmin > 0.2f && tmin < mejorT) {
            mejorT = tmin;
            puntoImpacto = origen + dir * tmin;
            encontro = true;
        }
    }

    return encontro;
}

static void dibujarMiraCentral(
    unsigned int programa,
    unsigned int VAO,
    bool objetivoValido,
    float aspecto,
    float tiempo
) {
    glm::vec3 colorMira = objetivoValido ? glm::vec3(0.20f, 1.00f, 0.72f) : glm::vec3(0.85f, 0.88f, 0.95f);
    float grosorX = (objetivoValido ? 0.0055f : 0.0040f) / std::max(aspecto, 0.5f);
    float grosorY = objetivoValido ? 0.0055f : 0.0040f;
    float largoX = (objetivoValido ? 0.030f : 0.020f) / std::max(aspecto, 0.5f);
    float largoY = objetivoValido ? 0.030f : 0.020f;

    glm::mat4 vistaIdent(1.0f);
    glm::mat4 proyIdent(1.0f);
    glm::vec3 cero(0.0f);

    glm::mat4 mHoriz = glm::scale(glm::mat4(1.0f), glm::vec3(largoX * 2.0f, grosorY * 2.0f, 1.0f));
    dibujarMatrizCubo(programa, VAO, mHoriz, vistaIdent, proyIdent, colorMira, cero, 2, tiempo, true);

    glm::mat4 mVert = glm::scale(glm::mat4(1.0f), glm::vec3(grosorX * 2.0f, largoY * 2.0f, 1.0f));
    dibujarMatrizCubo(programa, VAO, mVert, vistaIdent, proyIdent, colorMira, cero, 2, tiempo, true);
}

static float distanciaImpactoCamara(
    const glm::vec3& origen,
    const glm::vec3& destino,
    const std::vector<Cubo3D>& edificios
) {
    glm::vec3 dir = destino - origen;
    float longitudMax = glm::length(dir);
    if (longitudMax < 0.001f) return longitudMax;
    dir /= longitudMax;

    float mejorDist = longitudMax;

    for (const auto& b : edificios) {
        glm::vec3 minBox = b.pos - b.escala * 0.5f;
        glm::vec3 maxBox = b.pos + b.escala * 0.5f;

        float tmin = 0.0f;
        float tmax = longitudMax;
        bool impacta = true;

        for (int eje = 0; eje < 3; ++eje) {
            if (std::abs(dir[eje]) < 1e-6f) {
                if (origen[eje] < minBox[eje] || origen[eje] > maxBox[eje]) {
                    impacta = false;
                    break;
                }
            } else {
                float invD = 1.0f / dir[eje];
                float t1 = (minBox[eje] - origen[eje]) * invD;
                float t2 = (maxBox[eje] - origen[eje]) * invD;
                if (t1 > t2) std::swap(t1, t2);
                tmin = std::max(tmin, t1);
                tmax = std::min(tmax, t2);
                if (tmin > tmax) {
                    impacta = false;
                    break;
                }
            }
        }

        if (impacta && tmin >= 0.0f && tmin < mejorDist) {
            mejorDist = tmin;
        }
    }

    return mejorDist;
}

static void callbackFramebuffer(GLFWwindow* /*ventana*/, int ancho, int alto) {
    if (alto > 0) {
        glViewport(0, 0, ancho, alto);
    }
}

static void callbackMouse(GLFWwindow* /*ventana*/, double xpos, double ypos) {
    if (!mouseCapturado) return;

    float x = static_cast<float>(xpos);
    float y = static_cast<float>(ypos);

    if (primerMouse) {
        ultimoMouseX = x;
        ultimoMouseY = y;
        primerMouse = false;
    }

    float offsetX = x - ultimoMouseX;
    float offsetY = y - ultimoMouseY;
    ultimoMouseX = x;
    ultimoMouseY = y;

    const float sensibilidad = 0.14f;
    camYaw += offsetX * sensibilidad;
    camPitch -= offsetY * sensibilidad;
    camPitch = std::clamp(camPitch, -82.0f, 82.0f);
}

static void callbackBotonMouse(GLFWwindow* /*ventana*/, int button, int action, int /*mods*/) {
    if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS) {
        clickIzqPendiente = true;
    }
}

static std::vector<Cubo3D> crearMegaEdificio(std::vector<glm::vec3>& puntosOrbes) {
    puntosOrbes.clear();
    std::vector<Cubo3D> estructuras;

    auto agregarBloque = [&](float x, float yBase, float z, float ancho, float alto, float profundo, glm::vec3 color) {
        Cubo3D b;
        b.pos = glm::vec3(x, yBase + alto * 0.5f, z);
        b.escala = glm::vec3(ancho, alto, profundo);
        b.vel = glm::vec3(0.0f);
        b.rot = glm::vec3(0.0f);
        b.tint = color;
        estructuras.push_back(b);
    };

    glm::vec3 aceroAzul(0.28f, 0.36f, 0.52f);
    glm::vec3 aceroOscuro(0.22f, 0.28f, 0.42f);
    glm::vec3 cristalClaro(0.35f, 0.45f, 0.62f);
    glm::vec3 pasarelaColor(0.32f, 0.38f, 0.48f);

    agregarBloque(  0.0f, 0.0f, -14.0f, 14.0f, 48.0f, 14.0f, aceroAzul);
    agregarBloque(  0.0f, 0.0f,  -4.0f, 10.0f, 18.0f,  6.0f, cristalClaro);
    agregarBloque( -9.5f, 0.0f, -10.0f,  6.0f, 22.0f,  8.0f, aceroOscuro);
    agregarBloque( -9.5f, 0.0f, -18.0f,  6.0f, 26.0f,  8.0f, cristalClaro);
    agregarBloque(  0.0f, 0.0f, -23.5f, 10.0f, 30.0f,  6.0f, aceroOscuro);
    agregarBloque(  9.5f, 0.0f, -18.0f,  6.0f, 34.0f,  8.0f, cristalClaro);
    agregarBloque(  9.5f, 0.0f, -10.0f,  6.0f, 38.0f,  8.0f, aceroOscuro);
    agregarBloque(  0.0f, 0.0f,  -4.5f,  6.0f, 43.0f,  5.0f, cristalClaro);

    agregarBloque(  0.0f, 0.0f,   4.0f,  8.0f,  4.0f,  6.0f, pasarelaColor);
    agregarBloque( -5.5f, 0.0f,   2.5f,  4.5f,  7.5f, 4.5f, aceroOscuro);
    agregarBloque( -6.5f, 0.0f,  -2.5f,  4.5f, 11.0f, 4.5f, cristalClaro);
    agregarBloque( -4.5f, 0.0f,  -6.0f,  4.5f, 14.5f, 4.5f, aceroAzul);

    agregarBloque(  0.0f, 0.0f,  18.0f, 12.0f, 54.0f, 12.0f, aceroOscuro);
    agregarBloque(  0.0f, 0.0f,  10.5f,  5.0f, 20.0f,  4.5f, cristalClaro);
    agregarBloque(  0.0f, 17.5f,  3.5f,  3.6f,  1.2f, 10.0f, pasarelaColor);

    agregarBloque(-24.0f, 0.0f, -24.0f, 11.0f, 68.0f, 11.0f, aceroOscuro);
    agregarBloque( 24.0f, 0.0f, -24.0f, 12.0f, 75.0f, 12.0f, aceroAzul);
    agregarBloque(-25.0f, 0.0f,  -2.0f, 10.0f, 62.0f, 12.0f, cristalClaro);
    agregarBloque( 25.0f, 0.0f,  -2.0f, 11.0f, 66.0f, 11.0f, aceroOscuro);
    agregarBloque(-23.0f, 0.0f,  20.0f, 12.0f, 58.0f, 12.0f, aceroAzul);
    agregarBloque( 23.0f, 0.0f,  20.0f, 11.0f, 72.0f, 11.0f, cristalClaro);
    agregarBloque(  0.0f, 0.0f, -38.0f, 16.0f, 82.0f, 14.0f, aceroOscuro);

    agregarBloque( 16.5f, 36.5f, -18.0f, 8.0f, 1.2f, 4.0f, pasarelaColor);
    agregarBloque( 18.0f,  0.0f, -24.0f, 5.0f, 42.0f, 5.0f, cristalClaro);
    agregarBloque( 21.0f,  0.0f, -18.0f, 5.0f, 46.5f, 5.0f, aceroAzul);
    agregarBloque( 24.0f,  0.0f, -15.5f, 5.0f, 51.0f, 5.0f, cristalClaro);
    agregarBloque( 27.0f,  0.0f, -18.0f, 5.0f, 55.5f, 5.0f, aceroOscuro);
    agregarBloque( 27.0f,  0.0f, -24.0f, 5.0f, 60.0f, 5.0f, cristalClaro);
    agregarBloque( 24.0f,  0.0f, -29.5f, 5.0f, 64.5f, 5.0f, aceroAzul);
    agregarBloque( 18.5f,  0.0f, -28.0f, 5.0f, 69.5f, 5.0f, cristalClaro);

    puntosOrbes.push_back(glm::vec3(  0.0f, 49.2f, -14.0f));
    puntosOrbes.push_back(glm::vec3( -5.5f,  8.7f,   2.5f));
    puntosOrbes.push_back(glm::vec3( -4.5f, 15.7f,  -6.0f));
    puntosOrbes.push_back(glm::vec3(  0.0f, 55.2f,  18.0f));
    puntosOrbes.push_back(glm::vec3(  0.0f, 21.2f,  10.5f));
    puntosOrbes.push_back(glm::vec3(-24.0f, 69.2f, -24.0f));
    puntosOrbes.push_back(glm::vec3( 24.0f, 76.2f, -24.0f));
    puntosOrbes.push_back(glm::vec3(-25.0f, 63.2f,  -2.0f));
    puntosOrbes.push_back(glm::vec3( 25.0f, 67.2f,  -2.0f));
    puntosOrbes.push_back(glm::vec3(-23.0f, 59.2f,  20.0f));
    puntosOrbes.push_back(glm::vec3( 23.0f, 73.2f,  20.0f));
    puntosOrbes.push_back(glm::vec3(  0.0f, 83.2f, -38.0f));

    return estructuras;
}

int main() {
    std::srand(static_cast<unsigned int>(std::time(nullptr)));

    if (!glfwInit()) {
        std::cerr << "Fallo al inicializar GLFW\n";
        return -1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* ventana = glfwCreateWindow(1280, 720, "Mega-Edificio 3D - Clic: Golpe | Q/E: Telarana | V: Invocar Venom | F: Reiniciar", nullptr, nullptr);
    if (!ventana) {
        std::cerr << "Fallo al crear la ventana GLFW\n";
        glfwTerminate();
        return -1;
    }

    glfwMakeContextCurrent(ventana);
    glfwSetFramebufferSizeCallback(ventana, callbackFramebuffer);
    glfwSetCursorPosCallback(ventana, callbackMouse);
    glfwSetMouseButtonCallback(ventana, callbackBotonMouse);
    glfwSetInputMode(ventana, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cerr << "Fallo al inicializar GLAD\n";
        return -1;
    }

    glEnable(GL_DEPTH_TEST);

    float verticesCubo[] = {
        // Trasera (-Z)
        -0.5f, -0.5f, -0.5f,  0.80f, 0.82f, 0.90f,  0.0f,  0.0f, -1.0f,
         0.5f, -0.5f, -0.5f,  0.80f, 0.82f, 0.90f,  0.0f,  0.0f, -1.0f,
         0.5f,  0.5f, -0.5f,  0.80f, 0.82f, 0.90f,  0.0f,  0.0f, -1.0f,
         0.5f,  0.5f, -0.5f,  0.80f, 0.82f, 0.90f,  0.0f,  0.0f, -1.0f,
        -0.5f,  0.5f, -0.5f,  0.80f, 0.82f, 0.90f,  0.0f,  0.0f, -1.0f,
        -0.5f, -0.5f, -0.5f,  0.80f, 0.82f, 0.90f,  0.0f,  0.0f, -1.0f,

        // Frontal (+Z)
        -0.5f, -0.5f,  0.5f,  0.96f, 0.97f, 1.00f,  0.0f,  0.0f,  1.0f,
         0.5f, -0.5f,  0.5f,  0.96f, 0.97f, 1.00f,  0.0f,  0.0f,  1.0f,
         0.5f,  0.5f,  0.5f,  0.96f, 0.97f, 1.00f,  0.0f,  0.0f,  1.0f,
         0.5f,  0.5f,  0.5f,  0.96f, 0.97f, 1.00f,  0.0f,  0.0f,  1.0f,
        -0.5f,  0.5f,  0.5f,  0.96f, 0.97f, 1.00f,  0.0f,  0.0f,  1.0f,
        -0.5f, -0.5f,  0.5f,  0.96f, 0.97f, 1.00f,  0.0f,  0.0f,  1.0f,

        // Izquierda (-X)
        -0.5f,  0.5f,  0.5f,  0.85f, 0.88f, 0.96f, -1.0f,  0.0f,  0.0f,
        -0.5f,  0.5f, -0.5f,  0.85f, 0.88f, 0.96f, -1.0f,  0.0f,  0.0f,
        -0.5f, -0.5f, -0.5f,  0.85f, 0.88f, 0.96f, -1.0f,  0.0f,  0.0f,
        -0.5f, -0.5f, -0.5f,  0.85f, 0.88f, 0.96f, -1.0f,  0.0f,  0.0f,
        -0.5f, -0.5f,  0.5f,  0.85f, 0.88f, 0.96f, -1.0f,  0.0f,  0.0f,
        -0.5f,  0.5f,  0.5f,  0.85f, 0.88f, 0.96f, -1.0f,  0.0f,  0.0f,

        // Derecha (+X)
         0.5f,  0.5f,  0.5f,  0.88f, 0.85f, 0.96f,  1.0f,  0.0f,  0.0f,
         0.5f,  0.5f, -0.5f,  0.88f, 0.85f, 0.96f,  1.0f,  0.0f,  0.0f,
         0.5f, -0.5f, -0.5f,  0.88f, 0.85f, 0.96f,  1.0f,  0.0f,  0.0f,
         0.5f, -0.5f, -0.5f,  0.88f, 0.85f, 0.96f,  1.0f,  0.0f,  0.0f,
         0.5f, -0.5f,  0.5f,  0.88f, 0.85f, 0.96f,  1.0f,  0.0f,  0.0f,
         0.5f,  0.5f,  0.5f,  0.88f, 0.85f, 0.96f,  1.0f,  0.0f,  0.0f,

        // Inferior (-Y)
        -0.5f, -0.5f, -0.5f,  0.65f, 0.68f, 0.75f,  0.0f, -1.0f,  0.0f,
         0.5f, -0.5f, -0.5f,  0.65f, 0.68f, 0.75f,  0.0f, -1.0f,  0.0f,
         0.5f, -0.5f,  0.5f,  0.65f, 0.68f, 0.75f,  0.0f, -1.0f,  0.0f,
         0.5f, -0.5f,  0.5f,  0.65f, 0.68f, 0.75f,  0.0f, -1.0f,  0.0f,
        -0.5f, -0.5f,  0.5f,  0.65f, 0.68f, 0.75f,  0.0f, -1.0f,  0.0f,
        -0.5f, -0.5f, -0.5f,  0.65f, 0.68f, 0.75f,  0.0f, -1.0f,  0.0f,

        // Superior (+Y)
        -0.5f,  0.5f, -0.5f,  1.00f, 1.00f, 1.00f,  0.0f,  1.0f,  0.0f,
         0.5f,  0.5f, -0.5f,  1.00f, 1.00f, 1.00f,  0.0f,  1.0f,  0.0f,
         0.5f,  0.5f,  0.5f,  1.00f, 1.00f, 1.00f,  0.0f,  1.0f,  0.0f,
         0.5f,  0.5f,  0.5f,  1.00f, 1.00f, 1.00f,  0.0f,  1.0f,  0.0f,
        -0.5f,  0.5f,  0.5f,  1.00f, 1.00f, 1.00f,  0.0f,  1.0f,  0.0f,
        -0.5f,  0.5f, -0.5f,  1.00f, 1.00f, 1.00f,  0.0f,  1.0f,  0.0f
    };

    unsigned int VAO = 0, VBO = 0;
    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);

    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(verticesCubo), verticesCubo, GL_STATIC_DRAW);

    const GLsizei stride = 9 * sizeof(float);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);
    glEnableVertexAttribArray(0);

    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);

    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, stride, (void*)(6 * sizeof(float)));
    glEnableVertexAttribArray(2);

    unsigned int programa = crearPrograma("shaders/basic.vert", "shaders/basic.frag");
    ProceduralMesh spiderSphere = CreateSphereMesh();

    OverlayF3 overlayF3;
    overlayF3.inicializar(VAO);
    bool f3PresionadoAntes = false;
    bool vPresionadoAntes = false;
    float velLanzamiento = 0.0f;

    std::vector<glm::vec3> puntosOrbes;
    std::vector<Cubo3D> edificios = crearMegaEdificio(puntosOrbes);

    Cubo3D suelo;
    suelo.pos = glm::vec3(0.0f, -0.5f, -5.0f);
    suelo.escala = glm::vec3(140.0f, 1.0f, 140.0f);
    suelo.vel = glm::vec3(0.0f);
    suelo.rot = glm::vec3(0.0f);
    suelo.tint = glm::vec3(0.10f, 0.13f, 0.20f);

    Cubo3D cuboSpiderInit;
    cuboSpiderInit.pos = glm::vec3(0.0f, 5.0f, 4.0f);
    cuboSpiderInit.escala = glm::vec3(0.65f, 1.40f, 0.65f);
    cuboSpiderInit.vel = glm::vec3(0.0f);
    cuboSpiderInit.rot = glm::vec3(0.0f);
    cuboSpiderInit.tint = glm::vec3(0.90f, 0.16f, 0.22f);

    Cubo3D cuboVenomInit;
    cuboVenomInit.pos = glm::vec3(0.0f, 1.25f, -14.0f);
    cuboVenomInit.escala = glm::vec3(1.25f, 2.50f, 1.25f);
    cuboVenomInit.vel = glm::vec3(0.0f);
    cuboVenomInit.rot = glm::vec3(0.0f);
    cuboVenomInit.tint = glm::vec3(0.06f, 0.06f, 0.09f);

    JugadorSpiderMan spiderMan(cuboSpiderInit);
    EnemigoVenom venom(cuboVenomInit);
    Combatiente3D* combatienteSpider = &spiderMan;
    Combatiente3D* combatienteVenom = &venom;

    bool venomAparecido = false;
    float ultimaFuerzaN = 0.0f;
    bool ultimoGolpeDer = true;

    std::vector<Cubo3D> orbes;
    int puntaje = 0;
    int totalOrbes = static_cast<int>(puntosOrbes.size());
    bool enSuelo = false;

    LadoTelarana telaranaActiva = LadoTelarana::Ninguno;
    glm::vec3 puntoAnclaje(0.0f);
    float longitudCuerda = 0.0f;

    auto invocarVenomFrenteA = [&](const glm::vec3& posRef, const glm::vec3& dirFrente) {
        venomAparecido = true;
        venom.resetearEstado();
        Cubo3D& cuerpoVenom = combatienteVenom->getCuboMutable();
        float mitadVenom = cuerpoVenom.escala.y * 0.5f;
        glm::vec3 spawnPos = posRef + dirFrente * 7.5f;
        spawnPos.x = std::clamp(spawnPos.x, -45.0f, 45.0f);
        spawnPos.z = std::clamp(spawnPos.z, -45.0f, 45.0f);
        spawnPos.y = std::max(spawnPos.y, mitadVenom + 0.5f);
        cuerpoVenom.pos = spawnPos;
        cuerpoVenom.vel = glm::vec3(0.0f);
        glm::vec3 haciaSpider = posRef - cuerpoVenom.pos;
        cuerpoVenom.rot.y = std::atan2(haciaSpider.x, haciaSpider.z);
    };

    auto reiniciar = [&]() {
        puntaje = 0;
        enSuelo = false;
        velLanzamiento = 0.0f;
        telaranaActiva = LadoTelarana::Ninguno;
        venomAparecido = false;
        ultimaFuerzaN = 0.0f;
        ultimoGolpeDer = true;
        clickIzqPendiente = false;

        Cubo3D& jugador = combatienteSpider->getCuboMutable();
        jugador.pos = glm::vec3(0.0f, 5.0f, 4.0f);
        jugador.escala = glm::vec3(0.65f, 1.40f, 0.65f);
        jugador.vel = glm::vec3(0.0f);
        jugador.rot = glm::vec3(0.0f);
        jugador.tint = glm::vec3(0.90f, 0.16f, 0.22f);
        combatienteSpider->reiniciarVida();

        Cubo3D& cuerpoVenom = combatienteVenom->getCuboMutable();
        cuerpoVenom.pos = glm::vec3(0.0f, 1.25f, -14.0f);
        cuerpoVenom.escala = glm::vec3(1.25f, 2.50f, 1.25f);
        cuerpoVenom.vel = glm::vec3(0.0f);
        cuerpoVenom.rot = glm::vec3(0.0f);
        venom.resetearEstado();

        orbes.clear();
        for (const auto& pt : puntosOrbes) {
            Cubo3D orbe;
            orbe.pos = pt;
            orbe.escala = glm::vec3(0.75f, 0.75f, 0.75f);
            orbe.vel = glm::vec3(0.0f);
            orbe.rot = glm::vec3(0.0f);
            orbe.tint = glm::vec3(1.0f, 0.85f, 0.15f);
            orbes.push_back(orbe);
        }
    };

    reiniciar();

    const float gravedad = -25.0f;
    const float fuerzaSalto = 21.0f;
    const float velMovimiento = 8.5f;
    const float velSprint = 16.0f;
    const float limiteMapa = 55.0f;
    const float alcanceTelarana = 65.0f;

    bool tabPresionadoAntes = false;
    float ultimoTiempo = static_cast<float>(glfwGetTime());

    while (!glfwWindowShouldClose(ventana)) {
        float tiempoActual = static_cast<float>(glfwGetTime());
        float dt = std::min(tiempoActual - ultimoTiempo, 0.05f);
        ultimoTiempo = tiempoActual;

        Cubo3D& jugador = combatienteSpider->getCuboMutable();
        combatienteSpider->tickTimers(dt);

        bool spiderCaido = !combatienteSpider->estaVivo();
        bool impulsandoConTelarana = false;
        if (spiderCaido) {
            telaranaActiva = LadoTelarana::Ninguno;
            impulsandoConTelarana = false;
            clickIzqPendiente = false;
            jugador.vel.x = 0.0f;
            jugador.vel.z = 0.0f;
        }

        if (glfwGetKey(ventana, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
            glfwSetWindowShouldClose(ventana, true);
        }

        if (glfwGetKey(ventana, GLFW_KEY_F) == GLFW_PRESS) {
            reiniciar();
        }

        bool f3Ahora = glfwGetKey(ventana, GLFW_KEY_F3) == GLFW_PRESS;
        if (f3Ahora && !f3PresionadoAntes) {
            overlayF3.visible = !overlayF3.visible;
        }
        f3PresionadoAntes = f3Ahora;

        bool tabAhora = glfwGetKey(ventana, GLFW_KEY_TAB) == GLFW_PRESS;
        if (tabAhora && !tabPresionadoAntes) {
            mouseCapturado = !mouseCapturado;
            primerMouse = true;
            glfwSetInputMode(ventana, GLFW_CURSOR, mouseCapturado ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
        }
        tabPresionadoAntes = tabAhora;

        float radYaw = glm::radians(camYaw);
        float radPitch = glm::radians(camPitch);

        glm::vec3 frente(std::cos(radYaw), 0.0f, std::sin(radYaw));
        frente = glm::normalize(frente);
        glm::vec3 derecha = glm::normalize(glm::cross(frente, glm::vec3(0.0f, 1.0f, 0.0f)));

        bool vAhora = glfwGetKey(ventana, GLFW_KEY_V) == GLFW_PRESS;
        if (vAhora && !vPresionadoAntes) {
            invocarVenomFrenteA(jugador.pos, frente);
        }
        vPresionadoAntes = vAhora;

        glm::vec3 dirMira;
        dirMira.x = std::cos(radYaw) * std::cos(radPitch);
        dirMira.y = std::sin(radPitch);
        dirMira.z = std::sin(radYaw) * std::cos(radPitch);
        dirMira = glm::normalize(dirMira);

        glm::vec3 dirCamara = -dirMira;
        glm::vec3 objetivoCam = jugador.pos + glm::vec3(0.0f, 1.05f, 0.0f);
        glm::vec3 posCamDeseada = objetivoCam + dirCamara * 6.2f;
        if (posCamDeseada.y < 0.75f) posCamDeseada.y = 0.75f;
        float distLibreCam = distanciaImpactoCamara(objetivoCam, posCamDeseada, edificios);
        float distFinalCam = std::max(1.20f, distLibreCam - 0.55f);
        glm::vec3 posCam = objetivoCam + glm::normalize(posCamDeseada - objetivoCam) * distFinalCam;
        if (posCam.y < 0.75f) posCam.y = 0.75f;

        glm::vec3 puntoMira(0.0f);
        bool tieneObjetivoMira = raycastEdificios(posCam, dirMira, alcanceTelarana, edificios, puntoMira);

        bool teclaE = glfwGetKey(ventana, GLFW_KEY_E) == GLFW_PRESS;
        bool teclaQ = glfwGetKey(ventana, GLFW_KEY_Q) == GLFW_PRESS;

        if (!spiderCaido) {
            if (teclaQ) {
                if (telaranaActiva != LadoTelarana::Derecha && tieneObjetivoMira) {
                    velLanzamiento = glm::length(jugador.vel);
                    telaranaActiva = LadoTelarana::Derecha;
                    puntoAnclaje = puntoMira;
                    longitudCuerda = glm::length(puntoAnclaje - jugador.pos);
                    enSuelo = false;
                }
            } else if (teclaE) {
                if (telaranaActiva != LadoTelarana::Izquierda && tieneObjetivoMira) {
                    velLanzamiento = glm::length(jugador.vel);
                    telaranaActiva = LadoTelarana::Izquierda;
                    puntoAnclaje = puntoMira;
                    longitudCuerda = glm::length(puntoAnclaje - jugador.pos);
                    enSuelo = false;
                }
            } else {
                telaranaActiva = LadoTelarana::Ninguno;
            }
        }

        glm::vec3 dirMov(0.0f);
        if (!spiderCaido) {
            if (glfwGetKey(ventana, GLFW_KEY_W) == GLFW_PRESS) dirMov += frente;
            if (glfwGetKey(ventana, GLFW_KEY_S) == GLFW_PRESS) dirMov -= frente;
            if (glfwGetKey(ventana, GLFW_KEY_D) == GLFW_PRESS) dirMov += derecha;
            if (glfwGetKey(ventana, GLFW_KEY_A) == GLFW_PRESS) dirMov -= derecha;
        }

        bool enMovimiento = glm::length(dirMov) > 0.001f;
        if (enMovimiento) {
            dirMov = glm::normalize(dirMov);
            jugador.rot.y = std::atan2(dirMov.x, dirMov.z);
        } else if (telaranaActiva != LadoTelarana::Ninguno) {
            glm::vec3 haciaAncla = puntoAnclaje - jugador.pos;
            haciaAncla.y = 0.0f;
            if (glm::length(haciaAncla) > 0.01f) {
                jugador.rot.y = std::atan2(haciaAncla.x, haciaAncla.z);
            }
        } else {
            jugador.rot.y = std::atan2(frente.x, frente.z);
        }

        bool espacioPresionado = !spiderCaido && (glfwGetKey(ventana, GLFW_KEY_SPACE) == GLFW_PRESS);
        impulsandoConTelarana = (telaranaActiva != LadoTelarana::Ninguno) && espacioPresionado;

        if (espacioPresionado && (telaranaActiva == LadoTelarana::Ninguno) && enSuelo) {
            jugador.vel.y = fuerzaSalto;
            enSuelo = false;
        }

        if (telaranaActiva != LadoTelarana::Ninguno) {
            glm::vec3 haciaAncla = puntoAnclaje - jugador.pos;
            float distActual = glm::length(haciaAncla);

            if (distActual < 1.35f) {
                jugador.vel.y = std::max(jugador.vel.y, 7.5f);
                telaranaActiva = LadoTelarana::Ninguno;
                impulsandoConTelarana = false;
            } else if (distActual > 0.25f) {
                glm::vec3 dirCuerda = haciaAncla / distActual;

                if (impulsandoConTelarana) {
                    const float velocidadImpulso = 24.0f;
                    glm::vec3 velDeseada = dirCuerda * velocidadImpulso;
                    jugador.vel = glm::mix(jugador.vel, velDeseada, std::min(1.0f, 14.0f * dt));
                    enSuelo = false;
                } else {
                    jugador.vel += dirCuerda * 28.0f * dt;
                    jugador.vel += frente * 7.5f * dt;

                    if (distActual > longitudCuerda && longitudCuerda > 1.5f) {
                        jugador.pos = puntoAnclaje - dirCuerda * longitudCuerda;
                        float velRadial = glm::dot(jugador.vel, dirCuerda);
                        if (velRadial < 0.0f) {
                            jugador.vel -= dirCuerda * velRadial;
                        }
                    }
                }
            }
        } else if (!spiderCaido) {
            bool corriendo = (glfwGetKey(ventana, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) ||
                             (glfwGetKey(ventana, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS);
            float velActual = corriendo ? velSprint : velMovimiento;
            jugador.vel.x = dirMov.x * velActual;
            jugador.vel.z = dirMov.z * velActual;
        }

        float gravedadEfectiva = impulsandoConTelarana ? (gravedad * 0.25f) : gravedad;
        jugador.vel.y += gravedadEfectiva * dt;

        const float mitadAlto = jugador.escala.y * 0.5f;
        const float mitadAncho = jugador.escala.x * 0.5f;
        const float mitadProf = jugador.escala.z * 0.5f;

        enSuelo = false;
        jugador.pos.y += jugador.vel.y * dt;

        if (jugador.pos.y - mitadAlto <= 0.0f) {
            jugador.pos.y = mitadAlto;
            jugador.vel.y = 0.0f;
            enSuelo = true;
        }

        for (const auto& b : edificios) {
            float bMitadX = b.escala.x * 0.5f;
            float bMitadY = b.escala.y * 0.5f;
            float bMitadZ = b.escala.z * 0.5f;
            float techoY = b.pos.y + bMitadY;
            float pisoEdificioY = b.pos.y - bMitadY;

            bool dentroXZ = (std::abs(jugador.pos.x - b.pos.x) < (mitadAncho + bMitadX - 0.02f)) &&
                            (std::abs(jugador.pos.z - b.pos.z) < (mitadProf + bMitadZ - 0.02f));

            if (dentroXZ) {
                if (jugador.vel.y <= 0.0f &&
                    (jugador.pos.y - mitadAlto) <= techoY + 0.08f &&
                    (jugador.pos.y - mitadAlto) >= pisoEdificioY) {
                    jugador.pos.y = techoY + mitadAlto;
                    jugador.vel.y = 0.0f;
                    enSuelo = true;
                } else if (jugador.vel.y > 0.0f &&
                           (jugador.pos.y + mitadAlto) >= pisoEdificioY &&
                           (jugador.pos.y - mitadAlto) < pisoEdificioY) {
                    jugador.pos.y = pisoEdificioY - mitadAlto;
                    jugador.vel.y = 0.0f;
                }
            }
        }

        jugador.pos.x += jugador.vel.x * dt;
        jugador.pos.x = std::clamp(jugador.pos.x, -limiteMapa, limiteMapa);
        for (const auto& b : edificios) {
            float bMitadX = b.escala.x * 0.5f;
            float bMitadY = b.escala.y * 0.5f;
            float bMitadZ = b.escala.z * 0.5f;
            float techoY = b.pos.y + bMitadY;
            float baseY = b.pos.y - bMitadY;

            bool chocaAltura = ((jugador.pos.y - mitadAlto) < (techoY - 0.08f)) &&
                               ((jugador.pos.y + mitadAlto) > baseY);
            bool chocaZ = std::abs(jugador.pos.z - b.pos.z) < (mitadProf + bMitadZ);
            bool chocaX = std::abs(jugador.pos.x - b.pos.x) < (mitadAncho + bMitadX);

            if (chocaAltura && chocaZ && chocaX) {
                if (jugador.pos.x < b.pos.x) {
                    jugador.pos.x = b.pos.x - (bMitadX + mitadAncho);
                } else {
                    jugador.pos.x = b.pos.x + (bMitadX + mitadAncho);
                }
            }
        }

        jugador.pos.z += jugador.vel.z * dt;
        jugador.pos.z = std::clamp(jugador.pos.z, -limiteMapa, limiteMapa);
        for (const auto& b : edificios) {
            float bMitadX = b.escala.x * 0.5f;
            float bMitadY = b.escala.y * 0.5f;
            float bMitadZ = b.escala.z * 0.5f;
            float techoY = b.pos.y + bMitadY;
            float baseY = b.pos.y - bMitadY;

            bool chocaAltura = ((jugador.pos.y - mitadAlto) < (techoY - 0.08f)) &&
                               ((jugador.pos.y + mitadAlto) > baseY);
            bool chocaX = std::abs(jugador.pos.x - b.pos.x) < (mitadAncho + bMitadX);
            bool chocaZ = std::abs(jugador.pos.z - b.pos.z) < (mitadProf + bMitadZ);

            if (chocaAltura && chocaX && chocaZ) {
                if (jugador.pos.z < b.pos.z) {
                    jugador.pos.z = b.pos.z - (bMitadZ + mitadProf);
                } else {
                    jugador.pos.z = b.pos.z + (bMitadZ + mitadProf);
                }
            }
        }

        for (size_t i = 0; i < orbes.size(); ) {
            orbes[i].rot.y += 2.5f * dt;
            orbes[i].rot.x += 1.2f * dt;

            bool tocaOrbe =
                (std::abs(jugador.pos.x - orbes[i].pos.x) < (mitadAncho + orbes[i].escala.x * 0.5f + 0.45f)) &&
                (std::abs(jugador.pos.y - orbes[i].pos.y) < (mitadAlto + orbes[i].escala.y * 0.5f + 0.45f)) &&
                (std::abs(jugador.pos.z - orbes[i].pos.z) < (mitadProf + orbes[i].escala.z * 0.5f + 0.45f));

            if (tocaOrbe) {
                puntaje += 1;
                orbes.erase(orbes.begin() + static_cast<long long>(i));
            } else {
                ++i;
            }
        }

        float distMinMoneda = 9999.0f;
        std::string dirMoneda = "LISTO";
        if (!orbes.empty()) {
            glm::vec3 posMasCercana = orbes[0].pos;
            for (const auto& o : orbes) {
                float d = glm::length(o.pos - jugador.pos);
                if (d < distMinMoneda) {
                    distMinMoneda = d;
                    posMasCercana = o.pos;
                }
            }
            glm::vec3 haciaMoneda = posMasCercana - jugador.pos;
            glm::vec3 planoM(haciaMoneda.x, 0.0f, haciaMoneda.z);
            float lenXZ = glm::length(planoM);
            if (lenXZ > 0.5f) {
                glm::vec3 dirXZ = planoM / lenXZ;
                float dotF = glm::dot(dirXZ, frente);
                float dotD = glm::dot(dirXZ, derecha);
                if (dotF > 0.55f) dirMoneda = "ADELANTE";
                else if (dotF < -0.55f) dirMoneda = "ATRAS";
                else if (dotD > 0.0f) dirMoneda = "DERECHA";
                else dirMoneda = "IZQUIERDA";
            } else {
                dirMoneda = (haciaMoneda.y >= 0.0f) ? "ARRIBA" : "ABAJO";
            }
        }

        if (!venomAparecido && orbes.empty()) {
            invocarVenomFrenteA(jugador.pos, frente);
        }

        gRapidezActual = glm::length(jugador.vel);

        if (clickIzqPendiente) {
            clickIzqPendiente = false;
            if (!spiderCaido) {
                bool brazo = spiderMan.atacar(venom);
                ultimoGolpeDer = brazo;

                const float masaPuneteKg = 18.0f;
                float aceleracionGolpe = 26.0f + gRapidezActual * 1.4f;
                ultimaFuerzaN = masaPuneteKg * aceleracionGolpe;
            }
        }

        if (venomAparecido && venom.estaVivo()) {
            venom.actualizarIA(dt, jugador.pos, edificios, gravedad, limiteMapa);
            combatienteVenom->atacar(*combatienteSpider);
        }

        int ancho = 1, alto = 1;
        glfwGetFramebufferSize(ventana, &ancho, &alto);
        float aspecto = (alto > 0) ? static_cast<float>(ancho) / static_cast<float>(alto) : 1.0f;

        glm::mat4 proyeccion = glm::perspective(glm::radians(62.0f), aspecto, 0.1f, 350.0f);
        glm::mat4 vista = glm::lookAt(posCam, objetivoCam, glm::vec3(0.0f, 1.0f, 0.0f));

        glClearColor(0.04f, 0.06f, 0.12f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glUseProgram(programa);
        dibujarCubo(programa, VAO, suelo, vista, proyeccion, posCam, 1, tiempoActual);
        for (const auto& b : edificios) {
            dibujarCubo(programa, VAO, b, vista, proyeccion, posCam, 0, tiempoActual);
        }

        for (const auto& o : orbes) {
            Cubo3D monedaVisual = o;
            monedaVisual.escala = glm::vec3(1.1f, 1.1f, 0.35f);
            dibujarCubo(programa, VAO, monedaVisual, vista, proyeccion, posCam, 2, tiempoActual);

            Cubo3D faroMoneda;
            faroMoneda.pos = o.pos + glm::vec3(0.0f, 18.0f, 0.0f);
            faroMoneda.escala = glm::vec3(0.14f, 36.0f, 0.14f);
            faroMoneda.rot = glm::vec3(0.0f, tiempoActual * 2.0f, 0.0f);
            faroMoneda.tint = glm::vec3(1.0f, 0.92f, 0.35f);
            dibujarCubo(programa, VAO, faroMoneda, vista, proyeccion, posCam, 2, tiempoActual);
        }

        if (venomAparecido && venom.estaVivo()) {
            dibujarVenomArticulado(programa, VAO, venom, vista, proyeccion, posCam, tiempoActual);
            if (venom.tieneTelaranaActiva()) {
                glm::vec3 origenVenom = venom.getCubo().pos + glm::vec3(0.0f, 0.4f, 0.0f);
                dibujarTelarana(programa, VAO, origenVenom, venom.getPuntoAncla(), vista, proyeccion, posCam, glm::vec3(0.12f, 0.08f, 0.18f), tiempoActual);
            }
        }

        if (telaranaActiva != LadoTelarana::Ninguno) {
            Cubo3D marcaAncla;
            marcaAncla.pos = puntoAnclaje;
            marcaAncla.escala = glm::vec3(0.32f);
            marcaAncla.rot = glm::vec3(tiempoActual * 3.0f);
            marcaAncla.tint = glm::vec3(0.25f, 1.00f, 0.78f);
            dibujarCubo(programa, VAO, marcaAncla, vista, proyeccion, posCam, 2, tiempoActual);

            glm::vec3 origenMano = posicionManoJugador(jugador, telaranaActiva == LadoTelarana::Derecha);
            dibujarTelarana(programa, VAO, origenMano, puntoAnclaje, vista, proyeccion, posCam, glm::vec3(0.95f, 0.98f, 1.00f), tiempoActual);
        } else if (tieneObjetivoMira) {
            Cubo3D previewAncla;
            previewAncla.pos = puntoMira;
            previewAncla.escala = glm::vec3(0.22f);
            previewAncla.rot = glm::vec3(tiempoActual * 2.0f);
            previewAncla.tint = glm::vec3(0.20f, 1.00f, 0.72f);
            dibujarCubo(programa, VAO, previewAncla, vista, proyeccion, posCam, 2, tiempoActual);
        }

        SpiderRigPose spiderPose;
        spiderPose.position = glm::vec3(jugador.pos.x, jugador.pos.y - mitadAlto, jugador.pos.z);
        float tGolpe = spiderMan.getAnimAtaque();
        float pulsoGolpe = (tGolpe > 0.0f) ? std::sin((tGolpe / 0.28f) * glm::pi<float>()) : 0.0f;
        spiderPose.yaw = jugador.rot.y + pulsoGolpe * (spiderMan.esGolpeDerecha() ? -0.35f : 0.35f);
        spiderPose.time = tiempoActual;
        if (telaranaActiva != LadoTelarana::Ninguno) {
            spiderPose.state = SpiderAnimState::Swing;
        } else if (!enSuelo) {
            spiderPose.state = SpiderAnimState::Jump;
        } else if (enMovimiento) {
            spiderPose.state = SpiderAnimState::Walk;
        } else {
            spiderPose.state = SpiderAnimState::Idle;
        }

        glUniform3fv(glGetUniformLocation(programa, "uCamPos"), 1, glm::value_ptr(posCam));
        glUniform1f(glGetUniformLocation(programa, "uTime"), tiempoActual);
        glUniform1i(glGetUniformLocation(programa, "uMaterialType"), 0);
        glUniform1i(glGetUniformLocation(programa, "uEsMira"), 0);
        glUniform1i(glGetUniformLocation(programa, "uMVPIncluyeModel"), 0);
        RenderProceduralSpiderMan(programa, spiderSphere, vista, proyeccion, spiderPose);

        if (pulsoGolpe > 0.05f) {
            float lado = spiderMan.esGolpeDerecha() ? 0.42f : -0.42f;
            glm::mat4 basePunete = glm::translate(glm::mat4(1.0f), jugador.pos) *
                                   glm::rotate(glm::mat4(1.0f), jugador.rot.y, glm::vec3(0.0f, 1.0f, 0.0f));
            glm::mat4 punete = basePunete *
                               glm::translate(glm::mat4(1.0f), glm::vec3(lado, 0.25f, 0.45f + pulsoGolpe * 0.95f)) *
                               glm::scale(glm::mat4(1.0f), glm::vec3(0.24f, 0.24f, 0.32f));
            dibujarMatrizCubo(programa, VAO, punete, vista, proyeccion, glm::vec3(0.95f, 0.16f, 0.22f), posCam, 2, tiempoActual, false);
        }

        TelemetriaF3 tele;
        tele.pos = jugador.pos;
        tele.vel = jugador.vel;
        tele.rapidezTotal = gRapidezActual;
        tele.velSuelo = enSuelo ? glm::length(glm::vec2(jugador.vel.x, jugador.vel.z)) : 0.0f;
        tele.velLanzamiento = velLanzamiento;
        tele.enSuelo = enSuelo;
        tele.enganchado = (telaranaActiva != LadoTelarana::Ninguno);
        tele.caidaLibre = (!tele.enganchado && !enSuelo && jugador.vel.y < -0.5f);
        tele.impulsando = impulsandoConTelarana;
        tele.ladoTelarana = (telaranaActiva == LadoTelarana::Derecha) ? 1 : ((telaranaActiva == LadoTelarana::Izquierda) ? 2 : 0);
        tele.puntoAncla = tele.enganchado ? puntoAnclaje : (tieneObjetivoMira ? puntoMira : glm::vec3(0.0f));
        tele.longitudCuerda = longitudCuerda;

        if (tele.enganchado) {
            glm::vec3 haciaAncla = puntoAnclaje - jugador.pos;
            tele.distAncla = glm::length(haciaAncla);
            if (tele.distAncla > 0.001f) {
                glm::vec3 dirAncla = haciaAncla / tele.distAncla;
                tele.velAcercamiento = glm::dot(jugador.vel, dirAncla);
                glm::vec3 desdeAncla = -dirAncla;
                float cosAng = glm::clamp(glm::dot(desdeAncla, glm::vec3(0.0f, -1.0f, 0.0f)), -1.0f, 1.0f);
                tele.anguloPenduloDeg = glm::degrees(std::acos(cosAng));
            }
            tele.cuerdaTensa = (tele.distAncla >= longitudCuerda - 0.05f);
        } else if (tieneObjetivoMira) {
            tele.distAncla = glm::length(puntoMira - jugador.pos);
        }

        EstadoHUD hud;
        hud.hpSpider = combatienteSpider->getHp();
        hud.maxHpSpider = combatienteSpider->getMaxHp();
        hud.hpVenom = combatienteVenom->getHp();
        hud.maxHpVenom = combatienteVenom->getMaxHp();
        hud.venomActivo = venomAparecido && venom.estaVivo();
        hud.ultimaFuerzaNewtons = ultimaFuerzaN;
        hud.ultimoGolpeDerecha = ultimoGolpeDer;
        hud.monedasRecogidas = puntaje;
        hud.totalMonedas = totalOrbes;
        hud.distMonedaCercana = (distMinMoneda < 9000.0f) ? distMinMoneda : 0.0f;
        hud.dirMonedaCercana = dirMoneda;
        hud.gameOver = spiderCaido;

        overlayF3.dibujar(programa, ancho, alto, tiempoActual, tele, hud);

        glDisable(GL_DEPTH_TEST);
        dibujarMiraCentral(programa, VAO, tieneObjetivoMira || (telaranaActiva != LadoTelarana::Ninguno), aspecto, tiempoActual);
        if (hud.gameOver) {
            float boxW = 460.0f;
            float boxH = 120.0f;
            float boxX = (static_cast<float>(ancho) - boxW) * 0.5f;
            float boxY = (static_cast<float>(alto) - boxH) * 0.5f;

            overlayF3.rectPx(programa, ancho, alto, boxX - 3.0f, boxY - 3.0f, boxW + 6.0f, boxH + 6.0f, glm::vec3(1.00f, 0.18f, 0.25f), tiempoActual);
            overlayF3.rectPx(programa, ancho, alto, boxX, boxY, boxW, boxH, glm::vec3(0.08f, 0.03f, 0.05f), tiempoActual);

            overlayF3.textoPx(programa, ancho, alto, boxX + 88.0f, boxY + 22.0f, 4.2f, "GAME OVER", glm::vec3(1.00f, 0.22f, 0.28f), tiempoActual);
            overlayF3.textoPx(programa, ancho, alto, boxX + 68.0f, boxY + 76.0f, 2.0f, "PRESIONA F PARA REINICIAR", glm::vec3(0.95f, 0.92f, 0.92f), tiempoActual);
        }

        glEnable(GL_DEPTH_TEST);

        glfwSwapBuffers(ventana);
        glfwPollEvents();
    }

    glDeleteVertexArrays(1, &spiderSphere.vao);
    glDeleteBuffers(1, &spiderSphere.vbo);
    glDeleteBuffers(1, &spiderSphere.ebo);
    glDeleteVertexArrays(1, &VAO);
    glDeleteBuffers(1, &VBO);
    glDeleteProgram(programa);

    glfwTerminate();
    return 0;
}