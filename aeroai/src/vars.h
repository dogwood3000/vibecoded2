#ifndef AEROAI_VARS_H
#define AEROAI_VARS_H

enum { D_NONE, D_DENS, D_PRES, D_TEMP, D_LEN, D_VEL, D_AREA, D_FORCE, D_MASS, D_VDYN,
       D_M2S, D_ANG, D_PERANG, D_POWER, D_MDOT, D_FPL, D_NDIM };

enum {
  V_RHO, V_P, V_T, V_H, V_V, V_Q, V_P0, V_MU, V_NU, V_RE, V_REX, V_C, V_X, V_AS, V_M,
  V_L, V_D, V_W, V_MASS, V_S, V_B, V_AR, V_E, V_CL, V_CLS, V_CD, V_CD0, V_CDI, V_DI, V_K,
  V_ALPHA, V_A0, V_A, V_AL0, V_ALI, V_ALEFF, V_LD, V_LDMAX, V_CLMAX, V_VSTALL, V_CLMD, V_VMD,
  V_PREQ, V_THR, V_PAV, V_RC, V_GLIDE, V_RANGE, V_V1, V_V2, V_P1, V_P2, V_A1, V_A2, V_CR,
  V_MDOT, V_DP, V_RHOL, V_DH, V_CP, V_PL, V_VL, V_CPC, V_DELTA, V_CF, V_CFX, V_DF, V_GAM,
  V_LP, V_CM, V_TC, V_THETA, V_VE, V_WS, V_XCP, NV };

#define F_SIGNED 1
#define F_ANGLE  2

typedef struct { const char *sym; const char *name; int dim; int flags; } VarInfo;
typedef struct { const char *s; int dim; double f; double off; int eng; } UnitInfo;
typedef struct { const char *s; int var; } Phrase;

extern const VarInfo VARS[NV];
extern const UnitInfo UNITS[];
extern const Phrase PHRASES[];
extern const Phrase SYMBOLS[];

/* formatting */
void fmt_value(int var, double si, int english, char *out, int n);
const char *dim_si_unit(int dim);
#endif
