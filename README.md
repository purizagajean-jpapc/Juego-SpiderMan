# Juego - Mega-Edificio 3D (Spider-Man vs Venom)

Juego 3D hecho en C++17 con OpenGL 3.3 (GLFW, GLAD, GLM). Todo se dibuja con geometria
procedural (cubos y esferas) y shaders GLSL propios; no usa modelos ni imagenes externas.

## Requisitos
- Windows 10/11, Visual Studio (compilador MSVC) y CMake 3.16 o superior
- Tarjeta grafica con soporte OpenGL 3.3

## Compilar
```
cmake -S . -B build
cmake --build build --config Release
```

## Ejecutar
Doble clic en `Iniciar_Juego.bat` (abre `build\Release\Juego.exe`).

## Controles
| Tecla | Accion |
|---|---|
| W A S D | Moverse |
| Mouse | Mover la camara |
| Shift | Correr |
| Espacio | Saltar |
| Clic izquierdo | Golpear |
| Q / E | Lanzar telarana (derecha / izquierda) |
| V | Invocar a Venom |
| F | Reiniciar |
| F3 | Mostrar telemetria |
| Esc | Salir |

## Estructura
- `src/main.cpp`: juego, fisica, IA de Venom, camara, HUD
- `src/spiderman_proc.h`: Spider-Man procedural (esferas articuladas)
- `shaders/basic.vert`, `shaders/basic.frag`: shaders de vertices y fragmentos
- `external/`: GLFW, GLAD y GLM
