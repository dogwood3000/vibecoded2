#ifndef AEROAI_SOLVER_H
#define AEROAI_SOLVER_H
#include "vars.h"

/* context flags set by the parser */
#define C_ISA      0x001
#define C_PITOT    0x002
#define C_VENT     0x004
#define C_LAM      0x008
#define C_TURB     0x010
#define C_CYL      0x020
#define C_BESTGL   0x040
#define C_TE       0x080
#define C_AIRFOIL  0x100
#define C_WING     0x200

#define K_UNK 0
#define K_GIVEN 1
#define K_DERIVED 2
#define K_ASSUMED 3

#define MAXSTEP 96
#define MAXNOTE 10

typedef struct { int eq; int var; const char *note; } Step;

typedef struct {
  double val[NV];
  int known[NV];
  int step_of[NV];
  int flags;
  int english;
  int targets[8]; int ntargets;
  Step steps[MAXSTEP]; int nsteps;
  char anote[NV][72];          /* note for assumed/special-given var */
  char naca[8];
} Problem;

void prob_init(Problem *p);
void prob_set(Problem *p, int var, double v, int how, const char *note);
int  solve_problem(Problem *p, int use_defaults);   /* returns # targets solved */
void print_solution(Problem *p);
int  naca4(const char *digits, double *al0, double *cm, double *tc);
void print_equations(void);
int  eq_count(void);
const char *eq_disp(int i);
int  eq_has_var(int i, int var);
#endif
