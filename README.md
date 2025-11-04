INTEGRANTES: LILIANA ALBORNOZ - ALEXIS MENDOZA
README - Simulación concurrente de héroes y monstruos

1. Descripción general
Este programa simula un combate entre héroes y monstruos en una grilla 2D usando hilos. 
Cada héroe y monstruo se ejecuta en un hilo propio, y todos avanzan coordinadamente con un reloj global. 
El reloj emite "ticks" que representan pasos de tiempo discretos. 
La simulación termina si un héroe llega al final de su ruta, si mueren todos los héroes o todos los monstruos, o si se alcanza un máximo de ticks.

2. Organización del proyecto
include/        -> cabeceras con estructuras y constantes.
src/sim/        -> contiene la lógica principal de la simulación.
src/parser/     -> lectura de archivos de configuración.
config/         -> escenarios de prueba (ejemplo1.txt ... ejemplo5.txt).
build/          -> binario generado por make.

3. Estructuras principales
- Hero: define posición, HP, daño, rango, ruta y estado de vida.
- Monster: define posición, HP, daño, rango, visión y estado de vida.
- World: almacena el estado global, el reloj, el mutex, la condición y las listas de héroes y monstruos.

4. Funcionamiento general
El programa crea un hilo para cada héroe y monstruo, más un hilo global de reloj.
El reloj avanza el tiempo y despierta a todos los hilos cada tick.
Los héroes se mueven por su ruta y atacan si hay un enemigo en rango.
Los monstruos se mueven hacia el héroe más cercano y atacan si están a distancia.
El mutex global asegura que no haya conflictos al modificar datos compartidos.

5. Parser de configuración
El parser lee los archivos .txt de configuración y carga:
- GRID_SIZE ancho alto
- HERO_n_HP, HERO_n_ATTACK_DAMAGE, HERO_n_ATTACK_RANGE, HERO_n_START, HERO_n_PATH
- MONSTER_n_HP, MONSTER_n_ATTACK_DAMAGE, MONSTER_n_VISION_RANGE, MONSTER_n_ATTACK_RANGE, MONSTER_n_COORDS
Los PATH pueden escribirse en varias líneas. Los índices comienzan en 1.

6. Ejecución
Para compilar:
    make clean && make
Para ejecutar un escenario:
    ./build/doom_sim config/ejemplo3.txt

7. Salida
Durante la ejecución se muestran:
- Movimientos por tick.
- Ataques y muertes.
- Al final, un resumen del resultado con héroes y monstruos vivos o muertos.

8. Resultados esperados
- ejemplo1.txt: derrota rápida (1 héroe vs 24 monstruos)
- ejemplo2.txt: derrota (3 héroes vs 24 monstruos)
- ejemplo3.txt: derrota parcial (2 héroes vs 12 monstruos)
- ejemplo4.txt: victoria (caso controlado con 1 monstruo pasivo)
- ejemplo5.txt: victoria (héroes con vida aumentada)

9. Características técnicas
- Usa hilos POSIX (pthread) para simular procesos en paralelo.
- La sincronización se hace con un mutex y una variable de condición.
- Cada tick avanza 200 ms.
- El límite máximo de ticks es 500.
- Los héroes y monstruos actúan una vez por tick.

10. Consideraciones
- El parser infiere la cantidad de héroes y monstruos automáticamente.
- No hay colisiones ni obstáculos en el mapa.
- La distancia usada es Manhattan.
- El programa controla que todos los hilos terminen correctamente.

11. Resumen final
Este programa muestra cómo usar concurrencia con pthreads, variables de condición y sincronización por ticks. 
Permite observar el comportamiento de varios hilos que interactúan sobre un mismo entorno compartido.
