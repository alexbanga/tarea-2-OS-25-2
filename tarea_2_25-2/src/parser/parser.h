#ifndef PARSER_H
#define PARSER_H

#include "simulation.h"

// retorna 0 si ok, -1 si error
int parse_config(const char *path, World *world);

#endif
