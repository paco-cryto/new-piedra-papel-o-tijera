# new-piedra-papel-o-tijera

Juego de **Piedra, Papel o Tijera** contra la máquina en consola, desarrollado con una arquitectura híbrida en **C (C11)** y **C++ (C++17)**.

## Características

- **255 niveles principales** con progresión gradual de dificultad (Novato, Aprendiz, Táctico, Estratega, Maestro y Gran Maestro).
- **1 ronda ganada por nivel**: los empates repiten la ronda; ganar avanza al siguiente nivel; perder te permite reintentar inmediatamente.
- **Nivel secreto 256 (`OMEGA-256`)** de dificultad máxima:
  - Se desbloquea al completar los 255 niveles principales.
  - También es accesible ejecutando el programa con la bandera `--debug`.
- **IA adaptativa honesta** (nunca espía tu jugada actual): aprende tus frecuencias, transiciones de Markov (1.º y 2.º orden), psicología Win-Stay/Lose-Shift y patrones repetidos.
- **Guardado automático** en `savegame.dat` (progreso, estadísticas y memoria de la IA).
- **Modo `--debug`** exclusivo por línea de comandos:
  - Acceso directo al nivel 256.
  - Telemetría de la IA durante las rondas (estrategia, predicción, confianza y probabilidad de counter).
  - Salto directo a cualquier nivel (1–256), desbloqueo de campaña, inspección de memoria de la IA y simulador de balance (500 rondas).

## Estructura del proyecto

- `include/rps_core.h` / `src/rps_core.c` — Motor base en **C11**: tipos, reglas, parser de jugadas, nombres, rangos y PRNG (`xorshift32`).
- `include/ai.hpp` / `src/ai.cpp` — IA adaptativa en **C++17** para los niveles 1–255 y el nivel secreto 256.
- `include/save.hpp` / `src/save.cpp` — Sistema de guardado y carga en **C++17**.
- `include/game.hpp` / `src/game.cpp` — Interfaz CLI, manos ASCII, campaña y menú debug en **C++17**.
- `src/main.cpp` — Punto de entrada y manejo de argumentos (`--debug`, `--save`, `--help`).
- `tests/test_core.cpp` — Pruebas automatizadas del motor C, progresión/honestidad de la IA y guardado.

## Compilación y ejecución

Requiere `gcc`, `g++` y `make`.

```bash
# Compilar
make

# Jugar normalmente
make run
# o
./rps

# Jugar en modo debug (habilita nivel 256 y herramientas debug)
make run-debug
# o
./rps --debug

# Usar un archivo de guardado distinto
./rps --save mi_partida.dat

# Ejecutar pruebas automatizadas
make test

# Limpiar binarios
make clean
```

## Controles en partida

- `1`, `r` o `piedra` — Piedra
- `2`, `p` o `papel` — Papel
- `3`, `t` o `tijera` — Tijera
- `0`, `q` o `salir` — Volver al menú principal

## Rangos de niveles

| Niveles | Rango | Estrategia principal de la IA |
| --- | --- | --- |
| 1 – 25 | Novato | Aleatorio + reacción básica (fácil de vencer) |
| 26 – 60 | Aprendiz | Frecuencia simple |
| 61 – 110 | Táctico | Frecuencia acumulada + psicología WSLS |
| 111 – 170 | Estratega | Ensemble con Markov de 1.º orden |
| 171 – 220 | Maestro | Ensemble con Markov de 2.º orden y peso reciente |
| 221 – 255 | Gran Maestro | Ensemble completo + búsqueda de patrones (orden 4) |
| 256 | OMEGA-256 (Secreto) | Ensemble máximo + patrones (orden 6) y counter agresivo |
