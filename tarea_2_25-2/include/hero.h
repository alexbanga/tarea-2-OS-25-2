#ifndef HERO_H
#define HERO_H

#define MAX_PATH_LEN 512


typedef struct {
    int id;
    int hp;
    int attack_damage;
    int attack_range;
    int x, y;
    int alive;
    int cd, cd_reset;

    int path_x[MAX_PATH_LEN];
    int path_y[MAX_PATH_LEN];
    int path_len;
    int path_idx;

    int reached_goal;   // campo que indica si llegó a la meta (1,0)
} Hero;


/*typedef struct {
    int id;
    int hp;
    int attack_damage;
    int attack_range;
    int x;
    int y;

//////////
    int reached_goal;   // 1 si llegó a la meta
//////////


    // combate
    int cd;         // cooldown restante ticks
    int cd_reset;   // cada cuántos ticks puede atacar
    int alive;      // 1 vivo, 0 muerto

    // ruta/objetivo
    int path_len;                 // cantidad de puntos en la ruta
    int path_x[MAX_PATH_LEN];
    int path_y[MAX_PATH_LEN];
    int path_idx;                 // siguiente waypoint a alcanzar 0..path_len distania manhattan

} Hero;*/

#endif
