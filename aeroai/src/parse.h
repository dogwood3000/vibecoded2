#ifndef AEROAI_PARSE_H
#define AEROAI_PARSE_H
#include "solver.h"
/* Extract givens, context and targets from a free-text problem. Returns # of givens. */
int parse_problem(const char *text, Problem *p);
/* First number (+unit) in s. Returns 1 if found. dim=D_NONE if no unit. */
int parse_value(const char *s, double *si, int *dim, int *eng);
/* resolve a target phrase list from text without numbers (concept questions) */
int find_mentioned_vars(const char *text, int *vars, int max);
#endif
