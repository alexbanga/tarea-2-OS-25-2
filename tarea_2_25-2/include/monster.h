#ifndef MONSTER_H
#define MONSTER_H

typedef struct {
    int id;
    int hp;
    int attack_damage;
    int vision_range;
    int attack_range;
    int x;
    int y;
    int alive;       // 1 vivo, 0 muerto
    int cd;          // cooldown restante (en ticks)
    int cd_reset;    // cada cuántos ticks puede atacar
} Monster;

#endif
