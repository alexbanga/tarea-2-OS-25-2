#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <stdlib.h>
#include "parser.h"

// quita \n y \r del final
static void trim_newline(char *s) {
    size_t len = strlen(s);
    while (len > 0 && (s[len-1] == '\n' || s[len-1] == '\r')) {
        s[len-1] = '\0';
        len--;
    }
}

// pasa "HERO_2_HP" -> idx=1 (porque empieza en 1) y field="HP"
static int parse_indexed_key(const char *key, const char *prefix, int *out_idx, const char **out_field) {
    size_t pre_len = strlen(prefix);
    if (strncmp(key, prefix, pre_len) != 0) return 0;

    // ejemplo key = HERO_2_HP
    const char *p = key + pre_len; // queda "2_HP" o "_HP"
    if (*p == '_') p++;            // quita "_"

    // ¿tiene número?
    if (isdigit((unsigned char)*p)) {
        int idx = atoi(p); // 2
        // salta dígitos
        while (isdigit((unsigned char)*p)) p++;
        if (*p == '_') p++; // salta '_'
        *out_idx  = idx - 1; // a base 0
        *out_field = p;
        return 1;
    } else {
        // no tenía número, ej: HERO_HP
        *out_idx  = 0;
        *out_field = p;
        return 1;
    }
}

// ----------------------------------------------
// Normaliza y parsea una línea con coords "(x,y) x y ..." y las acumula en h
static void parse_coords_line_c(Hero *h, char *s) {
    // Reemplazar '(', ')', ',' por espacios para poder tokenizar
    for (char *c = s; *c; ++c) {
        if (*c == '(' || *c == ')' || *c == ',') *c = ' ';
    }
    // Saltar hasta el primer dígito o signo
    char *p = s;
    while (*p && !((*p >= '0' && *p <= '9') || *p == '-')) p++;

    // Tokenizar en pares x y
    char *tok = strtok(p, " \t\r\n");
    while (tok) {
        if (h->path_len >= MAX_PATH_LEN) break;
        int x = atoi(tok);
        tok = strtok(NULL, " \t\r\n");
        if (!tok) break;
        int y = atoi(tok);

        h->path_x[h->path_len] = x;
        h->path_y[h->path_len] = y;
        h->path_len++;

        tok = strtok(NULL, " \t\r\n");
    }
}

int parse_config(const char *path, World *world) {
    FILE *f = fopen(path, "r");
    if (!f) {
        perror("no se pudo abrir config");
        return -1;
    }

    // valores por defecto
    memset(world, 0, sizeof(*world));
    world->width  = 10;
    world->height = 10;

    char line[512];
    while (fgets(line, sizeof(line), f)) {
        trim_newline(line);

        // ----------------------------------------------------------
        // HERO_n_PATH (...)  con posibles líneas siguientes solo de "(x,y) ..."
        if (strncmp(line, "HERO_", 5) == 0 && strstr(line, "_PATH")) {
            int hid = 0, tmp;
            if (sscanf(line, "HERO_%d_PATH", &tmp) == 1) {
                hid = tmp - 1;                 // a base 0
                if (hid < 0) hid = 0;
            }
            if (hid >= MAX_HEROES) hid = MAX_HEROES - 1;

            // asegura conteo de héroes
            if (world->hero_count <= hid) world->hero_count = hid + 1;

            Hero *h = &world->heroes[hid];
            h->path_len = 0;
            h->path_idx = 0;

            // 1) parsear la línea actual (trae puntos)
            parse_coords_line_c(h, line);

            // 2) consumir líneas siguientes que comiencen con '(' (o espacios + '(')
            long pos_before;
            char peek[512];
            while (1) {
                pos_before = ftell(f);
                if (!fgets(peek, sizeof peek, f)) break; // EOF
                char *q = peek;
                while (*q == ' ' || *q == '\t') q++;
                if (*q != '(') { // no pertenece al bloque PATH
                    fseek(f, pos_before, SEEK_SET);
                    break;
                }
                parse_coords_line_c(h, peek);
            }
            continue;
        }

        // ----------------------------------------------------------
        // saltar vacías o comentarios
        if (line[0] == '\0' || line[0] == '#')
            continue;

        char key[128];
        if (sscanf(line, "%127s", key) != 1)
            continue;

        // GRID_SIZE w h
        if (strcmp(key, "GRID_SIZE") == 0) {
            int w, h;
            if (sscanf(line, "GRID_SIZE %d %d", &w, &h) == 2) {
                world->width  = w;
                world->height = h;
            }
            continue;
        }

        // (Opcional) MAP_SIZE w h  -> alias de GRID_SIZE
        if (strcmp(key, "MAP_SIZE") == 0) {
            int w, h;
            if (sscanf(line, "MAP_SIZE %d %d", &w, &h) == 2) {
                world->width  = w;
                world->height = h;
            }
            continue;
        }

        // (Opcional) HERO_COUNT n
        if (strcmp(key, "HERO_COUNT") == 0) {
            int n;
            if (sscanf(line, "HERO_COUNT %d", &n) == 1) {
                if (n < 0) n = 0;
                if (n > MAX_HEROES) n = MAX_HEROES;
                if (n > world->hero_count) world->hero_count = n;
            }
            continue;
        }

        // (Opcional) MONSTER_COUNT n
        if (strcmp(key, "MONSTER_COUNT") == 0) {
            int n;
            if (sscanf(line, "MONSTER_COUNT %d", &n) == 1) {
                if (n < 0) n = 0;
                if (n > MAX_MONSTERS) n = MAX_MONSTERS;
                if (n > world->monster_count) world->monster_count = n;
            }
            continue;
        }

        // ----------------------------------------------------------
        // Héroes tipo HERO_1_HP, HERO_1_START, etc.
        int idx;
        const char *field;
        if (parse_indexed_key(key, "HERO", &idx, &field)) {
            if (idx < 0 || idx >= MAX_HEROES) {
                fprintf(stderr, "mas heroes que el maximo soportado (%d)\n", MAX_HEROES);
                continue;
            }
            if (world->hero_count <= idx) world->hero_count = idx + 1;

            Hero *h = &world->heroes[idx];

            if (strcmp(field, "HP") == 0) {
                int v; if (sscanf(line, "%*s %d", &v) == 1) h->hp = v;
            } else if (strcmp(field, "ATTACK_DAMAGE") == 0) {
                int v; if (sscanf(line, "%*s %d", &v) == 1) h->attack_damage = v;
            } else if (strcmp(field, "ATTACK_RANGE") == 0) {
                int v; if (sscanf(line, "%*s %d", &v) == 1) h->attack_range = v;
            } else if (strcmp(field, "POS") == 0 || strcmp(field, "START") == 0) { // START = alias de POS
                int x, y; if (sscanf(line, "%*s %d %d", &x, &y) == 2) { h->x = x; h->y = y; }
            }
            h->id = idx;
            continue;
        }

        // ----------------------------------------------------------
        // Monstruos tipo MONSTER_1_HP, MONSTER_1_COORDS, etc.
        if (parse_indexed_key(key, "MONSTER", &idx, &field)) {
            if (idx < 0 || idx >= MAX_MONSTERS) {
                fprintf(stderr, "mas monstruos que el maximo soportado (%d)\n", MAX_MONSTERS);
                continue;
            }
            if (world->monster_count <= idx) world->monster_count = idx + 1;

            Monster *m = &world->monsters[idx];

            if (strcmp(field, "HP") == 0) {
                int v; if (sscanf(line, "%*s %d", &v) == 1) m->hp = v;
            } else if (strcmp(field, "ATTACK_DAMAGE") == 0) {
                int v; if (sscanf(line, "%*s %d", &v) == 1) m->attack_damage = v;
            } else if (strcmp(field, "VISION_RANGE") == 0) {
                int v; if (sscanf(line, "%*s %d", &v) == 1) m->vision_range = v;
            } else if (strcmp(field, "ATTACK_RANGE") == 0) {
                int v; if (sscanf(line, "%*s %d", &v) == 1) m->attack_range = v;
            } else if (strcmp(field, "POS") == 0 || strcmp(field, "COORDS") == 0) { // COORDS = alias de POS
                int x, y; if (sscanf(line, "%*s %d %d", &x, &y) == 2) { m->x = x; m->y = y; }
            }
            m->id = idx;
            continue;
        }

        // clave desconocida -> ignorar
        // printf("ignorado: %s\n", line);
    }

    fclose(f);
    return 0;
}
