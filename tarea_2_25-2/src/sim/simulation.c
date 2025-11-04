#include <stdio.h>
#include <pthread.h>
#include <unistd.h>
#include <stdlib.h>
#include "simulation.h"

#define STEP_DELAY 200000   // 200 ms
#define MAX_TICKS  500

// ---------- helpers ----------
static int manhattan(int x1, int y1, int x2, int y2) {
    return abs(x1 - x2) + abs(y1 - y2);
}
static void step_towards(int *x, int *y, int x2, int y2) {
    if (*x < x2) (*x)++; else if (*x > x2) (*x)--;
    if (*y < y2) (*y)++; else if (*y > y2) (*y)--;
}
static int count_alive_monsters(World *w) {
    int v = 0;
    for (int i = 0; i < w->monster_count; i++) if (w->monsters[i].alive) v++;
    return v;
}
static int count_alive_heroes(World *w) {
    int v = 0;
    for (int i = 0; i < w->hero_count; i++) if (w->heroes[i].alive) v++;
    return v;
}
static int pick_target_monster(World *w, Hero *h) {
    int best = -1, bestd = 1e9;
    for (int i = 0; i < w->monster_count; i++) {
        Monster *m = &w->monsters[i];
        if (!m->alive) continue;
        int d = manhattan(h->x, h->y, m->x, m->y);
        if (d <= h->attack_range && d < bestd) { bestd = d; best = i; }
    }
    return best;
}

// ---------- hilo reloj global ----------
static void *tick_thread_func(void *arg) {
    World *w = (World *)arg;
    while (1) {
        usleep(STEP_DELAY);

        pthread_mutex_lock(&w->lock);
        if (!w->running) { pthread_mutex_unlock(&w->lock); break; }

        if (w->tick >= MAX_TICKS) {
            w->running = 0;
            pthread_cond_broadcast(&w->tick_cv); // despertar a todos para que salgan
            pthread_mutex_unlock(&w->lock);
            break;
        }

        w->tick++;
        // “pulso” del CPU: despierta a todos para que hagan su paso
        pthread_cond_broadcast(&w->tick_cv);
        pthread_mutex_unlock(&w->lock);
    }
    return NULL;
}

/* ---------------- HERO THREAD ---------------- */
static void *hero_thread(void *arg) {
    struct { World *w; int hid; } *ctx = arg;
    World *w = ctx->w;
    Hero  *h = &w->heroes[ctx->hid];

    if (h->cd_reset <= 0) h->cd_reset = 1;
    h->cd = 0;

    // Si hay path, parte en el primer waypoint y apunta al siguiente
    if (h->path_len > 0 && h->path_idx == 0) {
        h->x = h->path_x[0];
        h->y = h->path_y[0];
        h->path_idx = 1;
    }

    pthread_mutex_lock(&w->lock);
    printf("[HERO %d] start: HP=%d POS=(%d,%d) path_len=%d\n",
           h->id, h->hp, h->x, h->y, h->path_len);
    pthread_mutex_unlock(&w->lock);

    int prev = -1; // asegura que espere al primer pulso del reloj

    while (1) {
        pthread_mutex_lock(&w->lock);

        // Espera hasta que avance el reloj (evita actuar dos veces por tick y actuar antes del primer pulso)
        while (w->running && w->tick == prev) {
            pthread_cond_wait(&w->tick_cv, &w->lock);
        }

        // Salir si terminó la partida o el héroe murió
        if (!w->running || !h->alive) {
            pthread_mutex_unlock(&w->lock);
            break;
        }

        prev = w->tick; // este hilo actuará para este tick

        // === MOVIMIENTO SEGÚN PATH (1 paso Manhattan por tick) ===
        if (h->path_len > 0 && h->path_idx < h->path_len) {
            int tx = h->path_x[h->path_idx];
            int ty = h->path_y[h->path_idx];

            if      (h->x < tx) h->x++;
            else if (h->x > tx) h->x--;
            else if (h->y < ty) h->y++;
            else if (h->y > ty) h->y--;

            if (h->x == tx && h->y == ty) {
                h->path_idx++;
                if (h->path_idx >= h->path_len) {
                    h->reached_goal = 1;
                    w->winner_hero_id = h->id;
                    w->finish_code = FIN_HERO_VICTORY;
                    w->running = 0;
                    printf("*** HERO %d REACHED THE GOAL ***\n", h->id);
                    pthread_cond_broadcast(&w->tick_cv); // despierta a todos para salir
                    pthread_mutex_unlock(&w->lock);
                    break;
                }
            }

            printf("[HERO %d] tick %d -> POS=(%d,%d) HP=%d\n",
                   h->id, w->tick, h->x, h->y, h->hp);

        } else {
            // Sin ruta: fallback simple (opcional)
            h->x = (h->x + 1) % w->width;
            printf("[HERO %d] tick %d -> POS=(%d,%d) HP=%d\n",
                   h->id, w->tick, h->x, h->y, h->hp);
        }

        // === ATAQUE (1 objetivo si cooldown lo permite) ===
        if (h->cd > 0) h->cd--;
        if (h->cd == 0) {
            int mi = pick_target_monster(w, h);
            if (mi >= 0) {
                Monster *m = &w->monsters[mi];
                // pick_target_monster solo elige vivos; de todas formas chequeamos
                if (m->alive) {
                    m->hp -= h->attack_damage;
                    printf("[HERO %d] tick %d attacks MONSTER %d -> -%d HP (monster now %d)\n",
                           h->id, w->tick, m->id, h->attack_damage, m->hp);
                    h->cd = h->cd_reset;
                    if (m->hp <= 0) {
                        m->alive = 0;
                        printf(">>> MONSTER %d died <<<\n", m->id);
                        // ¿victoria por limpiar todos?
                        int vivos = 0;
                        for (int i = 0; i < w->monster_count; i++) if (w->monsters[i].alive) vivos++;
                        if (vivos == 0) {
                            w->finish_code = FIN_MONSTERS_DEAD;
                            w->running = 0;
                            pthread_cond_broadcast(&w->tick_cv);
                            pthread_mutex_unlock(&w->lock);
                            break;
                        }
                    }
                }
            }
        }

        // No esperamos aquí; el bucle volverá a esperar al próximo pulso del reloj al inicio
        pthread_mutex_unlock(&w->lock);
    }

    return NULL;
}


/* ---------------- MONSTER THREAD ---------------- */
static void *monster_thread(void *arg) {
    struct { World *w; int mid; } *ctx = arg;
    World *w = ctx->w;
    Monster *m = &w->monsters[ctx->mid];

    if (m->cd_reset <= 0) m->cd_reset = 2;
    m->cd = ctx->mid % m->cd_reset;

    int prev = -1; // asegura esperar al primer pulso del reloj

    while (1) {
        pthread_mutex_lock(&w->lock);

        // Espera hasta que avance el reloj global
        while (w->running && w->tick == prev) {
            pthread_cond_wait(&w->tick_cv, &w->lock);
        }

        if (!w->running || !m->alive) {
            pthread_mutex_unlock(&w->lock);
            break;
        }

        prev = w->tick; // este monstruo actuará para este tick

        // --- elegir héroe vivo más cercano ---
        int best_h = -1, bestd = 1e9;
        for (int i = 0; i < w->hero_count; i++) {
            if (!w->heroes[i].alive) continue;
            int d = manhattan(m->x, m->y, w->heroes[i].x, w->heroes[i].y);
            if (d < bestd) { bestd = d; best_h = i; }
        }

        if (best_h >= 0) {
            Hero *h = &w->heroes[best_h];

            // Mover 1 paso hacia el héroe
            step_towards(&m->x, &m->y, h->x, h->y);

            // Ataque si en rango y cooldown listo
            if (m->cd > 0) m->cd--;
            int dist = manhattan(m->x, m->y, h->x, h->y);

            if (dist <= m->attack_range && m->cd == 0 && h->alive) {
                h->hp -= m->attack_damage;
                printf("  [MONSTER %d] tick %d HIT HERO %d -> -%d HP (hero now %d)\n",
                       m->id, w->tick, h->id, m->attack_damage, h->hp);
                m->cd = m->cd_reset;

                if (h->hp <= 0) {
                    h->hp = 0;
                    h->alive = 0;
                    printf("*** HERO %d DEAD by monster %d ***\n", h->id, m->id);

                    // ¿derrota por aniquilación?
                    if (count_alive_heroes(w) == 0) {
                        w->finish_code = FIN_HEROES_DEAD;
                        w->running = 0;
                        pthread_cond_broadcast(&w->tick_cv); // despertar a todos para salir
                        pthread_mutex_unlock(&w->lock);
                        break;
                    }
                }
            }
        }

        pthread_mutex_unlock(&w->lock);
        // el próximo loop volverá a esperar el nuevo tick
    }

    return NULL;
}

static void sanitize_defaults(World *w) {
    for (int i = 0; i < w->hero_count; i++) {
        Hero *h = &w->heroes[i];
        if (h->hp <= 0)            h->hp = 200;
        if (h->attack_damage <= 0) h->attack_damage = 25;
        if (h->attack_range <= 0)  h->attack_range = 1;
        if (h->cd_reset <= 0)      h->cd_reset = 1;
        if (h->path_len < 0)       h->path_len = 0;
        if (h->path_idx < 0)       h->path_idx = 0;
        // Si no te setean POS y hay PATH, parte en primer waypoint
        if (h->path_len > 0 && h->path_idx == 0) {
            h->x = h->path_x[0];
            h->y = h->path_y[0];
            h->path_idx = 1;
        }
        h->alive = 1;
    }
    for (int i = 0; i < w->monster_count; i++) {
        Monster *m = &w->monsters[i];
        if (m->hp <= 0)            m->hp = 60;
        if (m->attack_damage <= 0) m->attack_damage = 5;
        if (m->attack_range <= 0)  m->attack_range = 1;
        if (m->cd_reset <= 0)      m->cd_reset = 3;
        m->alive = 1;
    }
}

/* ---------------- SIMULATION (crea hilos y resumen) ---------------- */
int simulation_run(World *w) {
    w->tick = 0;
    w->running = 1;
    w->winner_hero_id = -1;
    w->finish_code = FIN_NONE;
    
    // Normaliza lo que el parser no seteó
    sanitize_defaults(w);
    

    pthread_t th_hero[MAX_HEROES];
    pthread_t th_mon [MAX_MONSTERS];

    // estado inicial
    pthread_mutex_init(&w->lock, NULL);
    pthread_cond_init(&w->tick_cv, NULL);

    w->tick = 0;
    w->running = 1;
    w->winner_hero_id = -1;
    w->finish_code = FIN_NONE;

    for (int i = 0; i < w->hero_count; i++) {
        w->heroes[i].alive = 1;
        if (w->heroes[i].cd_reset <= 0) w->heroes[i].cd_reset = 1;
        w->heroes[i].cd = 0;
        w->heroes[i].reached_goal = 0;
    }
    for (int i = 0; i < w->monster_count; i++) {
        w->monsters[i].alive = 1;
        if (w->monsters[i].cd_reset <= 0) w->monsters[i].cd_reset = 2;
    }

    // reloj global
    pthread_t tick_thread;
    pthread_create(&tick_thread, NULL, tick_thread_func, w);

    // hilos héroes/monstruos
    struct { World *w; int hid; } hctx[MAX_HEROES];
    for (int i = 0; i < w->hero_count; i++) {
        hctx[i].w = w; hctx[i].hid = i;
        pthread_create(&th_hero[i], NULL, hero_thread, &hctx[i]);
    }
    struct { World *w; int mid; } mctx[MAX_MONSTERS];
    for (int i = 0; i < w->monster_count; i++) {
        mctx[i].w = w; mctx[i].mid = i;
        pthread_create(&th_mon[i], NULL, monster_thread, &mctx[i]);
    }

    // esperar a todos
    for (int i = 0; i < w->hero_count; i++) pthread_join(th_hero[i], NULL);
    for (int i = 0; i < w->monster_count; i++) pthread_join(th_mon[i], NULL);

    // asegurar que el reloj salga
    pthread_mutex_lock(&w->lock);
    w->running = 0;
    pthread_cond_broadcast(&w->tick_cv);
    pthread_mutex_unlock(&w->lock);

    pthread_join(tick_thread, NULL);

    pthread_cond_destroy(&w->tick_cv);
    pthread_mutex_destroy(&w->lock);

    // ------- RESUMEN FINAL -------
    int vivos_h = count_alive_heroes(w);
    int vivos_m = count_alive_monsters(w);
    printf("\n===== RESUMEN DE PARTIDA =====\n");
    printf("Tick final: %d\n", w->tick);
    printf("Heroes vivos: %d / %d\n", vivos_h, w->hero_count);
    printf("Monstruos vivos: %d / %d\n", vivos_m, w->monster_count);

    if (w->finish_code == FIN_HERO_VICTORY) {
        printf("Resultado: VICTORIA — Héroe %d llegó a la meta.\n", w->winner_hero_id);
    } else if (w->finish_code == FIN_MONSTERS_DEAD) {
        printf("Resultado: VICTORIA — No quedan monstruos.\n");
    } else if (w->finish_code == FIN_HEROES_DEAD) {
        printf("Resultado: DERROTA — Murieron todos los héroes.\n");
    } else if (w->tick >= MAX_TICKS) {
        printf("Resultado: EMPATE — Se alcanzó MAX_TICKS (%d).\n", MAX_TICKS);
    } else {
        printf("Resultado: TERMINO ANTICIPADO.\n");
    }

    for (int i = 0; i < w->hero_count; i++) {
        printf("HERO %d -> HP=%d POS=(%d,%d) alive=%d path_idx=%d/%d reached_goal=%d\n",
               w->heroes[i].id, w->heroes[i].hp, w->heroes[i].x, w->heroes[i].y,
               w->heroes[i].alive, w->heroes[i].path_idx, w->heroes[i].path_len,
               w->heroes[i].reached_goal);
    }
    for (int i = 0; i < w->monster_count; i++) {
        printf("MONSTER %d -> HP=%d POS=(%d,%d) alive=%d\n",
               w->monsters[i].id, w->monsters[i].hp, w->monsters[i].x, w->monsters[i].y,
               w->monsters[i].alive);
    }
    printf("==============================\n");

    return 0;
}
