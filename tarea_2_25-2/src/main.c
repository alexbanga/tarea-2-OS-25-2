#include <stdio.h>
#include "parser.h"
#include "simulation.h"

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "uso: %s <archivo_config>\n", argv[0]);
        return 1;
    }

    World world;
    if (parse_config(argv[1], &world) != 0) {
        fprintf(stderr, "error al leer config\n");
        return 1;
    }

    printf("Mapa: %dx%d\n", world.width, world.height);
    printf("Heroes: %d\n", world.hero_count);
    printf("Monstruos: %d\n", world.monster_count);

    // aquí ya probamos la concurrencia
    simulation_run(&world);

    return 0;
}
