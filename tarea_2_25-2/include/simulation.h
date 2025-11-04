#ifndef SIMULATION_H
#define SIMULATION_H

#include <pthread.h>

#define MAX_HEROES    16
#define MAX_MONSTERS  128
#define MAX_PATH_LEN  256

// Códigos de término
enum {
    FIN_NONE = 0,
    FIN_HERO_VICTORY,
    FIN_MONSTERS_DEAD,
    FIN_HEROES_DEAD
};

typedef struct {
    int id;
    int x, y;
    int hp;
    int alive;

    int attack_damage;
    int attack_range;

    int cd, cd_reset;

    // path
    int path_x[MAX_PATH_LEN];
    int path_y[MAX_PATH_LEN];
    int path_len;
    int path_idx;
    int reached_goal; // 1 si llegó a la meta
} Hero;

typedef struct {
    int id;
    int x, y;
    int hp;
    int alive;

    int attack_damage;
    int attack_range;
    int vision_range;

    int cd, cd_reset;
} Monster;

typedef struct {
    int width, height;

    // reloj global y estado
    int tick;                 // reloj global
    int running;              // 1 en curso, 0 terminó

    // sync global
    pthread_mutex_t lock;     // mutex global
    pthread_cond_t  tick_cv;  // condición (despertar hilos)

    int winner_hero_id;
    int finish_code;

    Hero heroes[MAX_HEROES];
    int  hero_count;

    Monster monsters[MAX_MONSTERS];
    int    monster_count;
} World;

int simulation_run(World *w);

#endif
