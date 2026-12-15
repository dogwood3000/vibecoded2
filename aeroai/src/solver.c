/* Equation network + numeric single-unknown solver with step tracing */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "solver.h"
#include "platform.h"

#define PI 3.14159265358979
#define RG 287.053
#define GAM 1.4
#define G0 9.80665
#define RHO_SL 1.225

enum { G_NONE, G_ISA, G_PITOT, G_VENT, G_LAMX, G_TURBX, G_LAMC, G_TURBC, G_CYL, G_BESTGL, G_TE };

typedef double (*ResFn)(const double *v);
typedef struct { int vars[7]; ResFn f; const char *disp; int gate; } Eq;

#define v_(k) v[k]
static double T_isa(double h){ if(h<=11000) return 288.15-0.0065*h; if(h<=20000) return 216.65; return 216.65+0.001*(h-20000); }
static double p_isa(double h){
  if(h<=11000) return 101325.0*pow((288.15-0.0065*h)/288.15, G0/(0.0065*RG));
  if(h<=20000) return 22632.06*exp(-G0*(h-11000)/(RG*216.65));
  return 5474.89*pow((216.65+0.001*(h-20000))/216.65,-G0/(0.001*RG));
}
static double r_gas(const double*v){ return v_(V_P)-v_(V_RHO)*RG*v_(V_T); }
static double r_tisa(const double*v){ return v_(V_T)-T_isa(v_(V_H)); }
static double r_pisa(const double*v){ return v_(V_P)-p_isa(v_(V_H)); }
static double r_risa(const double*v){ return v_(V_RHO)-p_isa(v_(V_H))/(RG*T_isa(v_(V_H))); }
static double r_suth(const double*v){ double T=v_(V_T); return v_(V_MU)-1.458e-6*pow(T,1.5)/(T+110.4); }
static double r_nu(const double*v){ return v_(V_NU)*v_(V_RHO)-v_(V_MU); }
static double r_as(const double*v){ return v_(V_AS)*v_(V_AS)-GAM*RG*v_(V_T); }
static double r_mach(const double*v){ return v_(V_M)*v_(V_AS)-v_(V_V); }
static double r_q(const double*v){ return v_(V_Q)-0.5*v_(V_RHO)*v_(V_V)*v_(V_V); }
static double r_ve(const double*v){ return v_(V_VE)-v_(V_V)*sqrt(v_(V_RHO)/RHO_SL); }
static double r_re(const double*v){ return v_(V_RE)*v_(V_MU)-v_(V_RHO)*v_(V_V)*v_(V_C); }
static double r_ren(const double*v){ return v_(V_RE)*v_(V_NU)-v_(V_V)*v_(V_C); }
static double r_rex(const double*v){ return v_(V_REX)*v_(V_MU)-v_(V_RHO)*v_(V_V)*v_(V_X); }
static double r_rexn(const double*v){ return v_(V_REX)*v_(V_NU)-v_(V_V)*v_(V_X); }
static double r_p0(const double*v){ return v_(V_P0)-v_(V_P)-v_(V_Q); }
static double r_lw(const double*v){ return v_(V_L)-v_(V_W); }
static double r_wm(const double*v){ return v_(V_W)-v_(V_MASS)*G0; }
static double r_lift(const double*v){ return v_(V_L)-v_(V_Q)*v_(V_S)*v_(V_CL); }
static double r_drag(const double*v){ return v_(V_D)-v_(V_Q)*v_(V_S)*v_(V_CD); }
static double r_ar(const double*v){ return v_(V_AR)*v_(V_S)-v_(V_B)*v_(V_B); }
static double r_sbc(const double*v){ return v_(V_S)-v_(V_B)*v_(V_C); }
static double r_k(const double*v){ return v_(V_K)*PI*v_(V_E)*v_(V_AR)-1.0; }
static double r_cdi(const double*v){ return v_(V_CDI)-v_(V_CL)*v_(V_CL)/(PI*v_(V_E)*v_(V_AR)); }
static double r_cdik(const double*v){ return v_(V_CDI)-v_(V_K)*v_(V_CL)*v_(V_CL); }
static double r_cd(const double*v){ return v_(V_CD)-v_(V_CD0)-v_(V_CDI); }
static double r_di(const double*v){ return v_(V_DI)-v_(V_Q)*v_(V_S)*v_(V_CDI); }
static double r_ali(const double*v){ return v_(V_ALI)-v_(V_CL)/(PI*v_(V_E)*v_(V_AR)); }
static double r_aleff(const double*v){ return v_(V_ALEFF)-v_(V_ALPHA)+v_(V_ALI); }
static double r_aw(const double*v){ return v_(V_A)-v_(V_A0)/(1.0+v_(V_A0)/(PI*v_(V_E)*v_(V_AR))); }
static double r_clw(const double*v){ return v_(V_CL)-v_(V_A)*(v_(V_ALPHA)-v_(V_AL0)); }
static double r_cls(const double*v){ return v_(V_CLS)-v_(V_A0)*(v_(V_ALPHA)-v_(V_AL0)); }
static double r_ld(const double*v){ return v_(V_LD)*v_(V_D)-v_(V_L); }
static double r_ldc(const double*v){ return v_(V_LD)*v_(V_CD)-v_(V_CL); }
static double r_ldmax(const double*v){ return 4.0*v_(V_LDMAX)*v_(V_LDMAX)*v_(V_K)*v_(V_CD0)-1.0; }
static double r_clmd(const double*v){ return v_(V_CLMD)*v_(V_CLMD)*v_(V_K)-v_(V_CD0); }
static double r_vmd(const double*v){ return v_(V_VMD)*v_(V_VMD)*v_(V_RHO)*v_(V_S)*v_(V_CLMD)-2.0*v_(V_W); }
static double r_vst(const double*v){ return v_(V_VSTALL)*v_(V_VSTALL)*v_(V_RHO)*v_(V_S)*v_(V_CLMAX)-2.0*v_(V_W); }
static double r_ws(const double*v){ return v_(V_WS)*v_(V_S)-v_(V_W); }
static double r_thr(const double*v){ return v_(V_THR)-v_(V_D); }
static double r_preq(const double*v){ return v_(V_PREQ)-v_(V_D)*v_(V_V); }
static double r_rc(const double*v){ return v_(V_RC)*v_(V_W)-(v_(V_PAV)-v_(V_PREQ)); }
static double r_glide(const double*v){ return tan(v_(V_GLIDE))*v_(V_LD)-1.0; }
static double r_range(const double*v){ return v_(V_RANGE)-v_(V_H)*v_(V_LD); }
static double r_bestgl(const double*v){ return v_(V_LD)-v_(V_LDMAX); }
static double r_cont(const double*v){ return v_(V_A1)*v_(V_V1)-v_(V_A2)*v_(V_V2); }
static double r_cr(const double*v){ return v_(V_CR)*v_(V_A2)-v_(V_A1); }
static double r_crv(const double*v){ return v_(V_V2)-v_(V_CR)*v_(V_V1); }
static double r_bern(const double*v){ return v_(V_P1)+0.5*v_(V_RHO)*v_(V_V1)*v_(V_V1)-v_(V_P2)-0.5*v_(V_RHO)*v_(V_V2)*v_(V_V2); }
static double r_mdot1(const double*v){ return v_(V_MDOT)-v_(V_RHO)*v_(V_A1)*v_(V_V1); }
static double r_mdot2(const double*v){ return v_(V_MDOT)-v_(V_RHO)*v_(V_A2)*v_(V_V2); }
static double r_dpv(const double*v){ return v_(V_DP)-(v_(V_P1)-v_(V_P2)); }
static double r_dpbern(const double*v){ return v_(V_DP)-0.5*v_(V_RHO)*(v_(V_V2)*v_(V_V2)-v_(V_V1)*v_(V_V1)); }
static double r_dpcr(const double*v){ double r=1.0/v_(V_CR); return v_(V_DP)-0.5*v_(V_RHO)*v_(V_V2)*v_(V_V2)*(1.0-r*r); }
static double r_dpp(const double*v){ return v_(V_DP)-(v_(V_P0)-v_(V_P)); }
static double r_dpq(const double*v){ return v_(V_DP)-v_(V_Q); }
static double r_mano(const double*v){ return v_(V_DP)-v_(V_RHOL)*G0*v_(V_DH); }
static double r_cpp(const double*v){ return v_(V_CP)*v_(V_Q)-(v_(V_PL)-v_(V_P)); }
static double r_cpv(const double*v){ double r=v_(V_VL)/v_(V_V); return v_(V_CP)-(1.0-r*r); }
static double r_pg(const double*v){ return v_(V_CPC)*sqrt(1.0-v_(V_M)*v_(V_M))-v_(V_CP); }
static double r_dlam(const double*v){ return v_(V_DELTA)*sqrt(v_(V_REX))-5.0*v_(V_X); }
static double r_dturb(const double*v){ return v_(V_DELTA)*pow(v_(V_REX),0.2)-0.37*v_(V_X); }
static double r_cfxl(const double*v){ return v_(V_CFX)*sqrt(v_(V_REX))-0.664; }
static double r_cfxt(const double*v){ return v_(V_CFX)*pow(v_(V_REX),0.2)-0.0592; }
static double r_cfl(const double*v){ return v_(V_CF)*sqrt(v_(V_RE))-1.328; }
static double r_cft(const double*v){ return v_(V_CF)*pow(v_(V_RE),0.2)-0.074; }
static double r_df(const double*v){ return v_(V_DF)-v_(V_Q)*v_(V_S)*v_(V_CF); }
static double r_kj(const double*v){ return v_(V_LP)-v_(V_RHO)*v_(V_V)*v_(V_GAM); }
static double r_lp(const double*v){ return v_(V_LP)-v_(V_Q)*v_(V_C)*v_(V_CLS); }
static double r_cyl(const double*v){ double s=sin(v_(V_THETA)); return v_(V_CP)-(1.0-4.0*s*s); }
static double r_xcp(const double*v){ return v_(V_XCP)*v_(V_CLS)-(0.25*v_(V_CLS)-v_(V_CM)); }
static double r_te(const double*v){ return v_(V_X)-v_(V_C); }

#define E(...) {__VA_ARGS__,-1}
static const Eq EQS[] = {
 {E(V_P,V_RHO,V_T), r_gas, "p = rho R T  (R=287 J/kg K)", G_NONE},
 {E(V_T,V_H), r_tisa, "T = T_std(h)  (standard atmos.)", G_ISA},
 {E(V_P,V_H), r_pisa, "p = p_std(h)  (standard atmos.)", G_ISA},
 {E(V_RHO,V_H), r_risa, "rho = rho_std(h)  (standard atmos.)", G_ISA},
 {E(V_MU,V_T), r_suth, "mu = 1.458e-6 T^1.5/(T+110.4)  (Sutherland)", G_NONE},
 {E(V_NU,V_MU,V_RHO), r_nu, "nu = mu / rho", G_NONE},
 {E(V_AS,V_T), r_as, "a = sqrt(gamma R T)", G_NONE},
 {E(V_M,V_AS,V_V), r_mach, "M = V / a", G_NONE},
 {E(V_Q,V_RHO,V_V), r_q, "q = 1/2 rho V^2", G_NONE},
 {E(V_VE,V_V,V_RHO), r_ve, "Ve = V sqrt(rho/rho_SL)", G_NONE},
 {E(V_RE,V_RHO,V_V,V_C,V_MU), r_re, "Re = rho V c / mu", G_NONE},
 {E(V_RE,V_V,V_C,V_NU), r_ren, "Re = V c / nu", G_NONE},
 {E(V_X,V_C), r_te, "x = c  (trailing edge)", G_TE},
 {E(V_REX,V_RHO,V_V,V_X,V_MU), r_rex, "Re_x = rho V x / mu", G_NONE},
 {E(V_REX,V_V,V_X,V_NU), r_rexn, "Re_x = V x / nu", G_NONE},
 {E(V_P0,V_P,V_Q), r_p0, "p0 = p + q  (incompressible)", G_NONE},
 {E(V_W,V_MASS), r_wm, "W = m g", G_NONE},
 {E(V_L,V_W), r_lw, "L = W  (steady level flight)", G_NONE},
 {E(V_AR,V_S,V_B), r_ar, "AR = b^2 / S", G_NONE},
 {E(V_S,V_B,V_C), r_sbc, "S = b c  (rectangular/mean chord)", G_NONE},
 {E(V_L,V_Q,V_S,V_CL), r_lift, "L = q S CL", G_NONE},
 {E(V_D,V_Q,V_S,V_CD), r_drag, "D = q S CD", G_NONE},
 {E(V_K,V_E,V_AR), r_k, "K = 1 / (pi e AR)", G_NONE},
 {E(V_A,V_A0,V_E,V_AR), r_aw, "a = a0 / (1 + a0/(pi e AR))", G_NONE},
 {E(V_CLS,V_A0,V_ALPHA,V_AL0), r_cls, "cl = a0 (alpha - aL0)", G_NONE},
 {E(V_CL,V_A,V_ALPHA,V_AL0), r_clw, "CL = a (alpha - aL0)", G_NONE},
 {E(V_CDI,V_CL,V_E,V_AR), r_cdi, "CDi = CL^2 / (pi e AR)", G_NONE},
 {E(V_CDI,V_K,V_CL), r_cdik, "CDi = K CL^2", G_NONE},
 {E(V_CD,V_CD0,V_CDI), r_cd, "CD = CD0 + CDi", G_NONE},
 {E(V_DI,V_Q,V_S,V_CDI), r_di, "Di = q S CDi", G_NONE},
 {E(V_ALI,V_CL,V_E,V_AR), r_ali, "alpha_i = CL / (pi e AR)", G_NONE},
 {E(V_ALEFF,V_ALPHA,V_ALI), r_aleff, "alpha_eff = alpha - alpha_i", G_NONE},
 {E(V_LD,V_L,V_D), r_ld, "L/D = L / D", G_NONE},
 {E(V_LD,V_CL,V_CD), r_ldc, "L/D = CL / CD", G_NONE},
 {E(V_LDMAX,V_K,V_CD0), r_ldmax, "(L/D)max = 1 / (2 sqrt(K CD0))", G_NONE},
 {E(V_CLMD,V_K,V_CD0), r_clmd, "CL* = sqrt(CD0 / K)", G_NONE},
 {E(V_VMD,V_W,V_RHO,V_S,V_CLMD), r_vmd, "V* = sqrt(2W / (rho S CL*))", G_NONE},
 {E(V_VSTALL,V_W,V_RHO,V_S,V_CLMAX), r_vst, "Vstall = sqrt(2W / (rho S CLmax))", G_NONE},
 {E(V_WS,V_W,V_S), r_ws, "W/S = W / S", G_NONE},
 {E(V_THR,V_D), r_thr, "TR = D  (level flight)", G_NONE},
 {E(V_PREQ,V_D,V_V), r_preq, "PR = D V", G_NONE},
 {E(V_RC,V_PAV,V_PREQ,V_W), r_rc, "R/C = (PA - PR) / W", G_NONE},
 {E(V_LD,V_LDMAX), r_bestgl, "L/D = (L/D)max  (best glide)", G_BESTGL},
 {E(V_GLIDE,V_LD), r_glide, "tan(theta_g) = 1 / (L/D)", G_NONE},
 {E(V_RANGE,V_H,V_LD), r_range, "R = h (L/D)", G_NONE},
 {E(V_A1,V_V1,V_A2,V_V2), r_cont, "A1 V1 = A2 V2  (continuity)", G_NONE},
 {E(V_CR,V_A1,V_A2), r_cr, "A1/A2 = A1 / A2", G_NONE},
 {E(V_V2,V_CR,V_V1), r_crv, "V2 = (A1/A2) V1", G_NONE},
 {E(V_MDOT,V_RHO,V_A1,V_V1), r_mdot1, "mdot = rho A1 V1", G_NONE},
 {E(V_MDOT,V_RHO,V_A2,V_V2), r_mdot2, "mdot = rho A2 V2", G_NONE},
 {E(V_P1,V_RHO,V_V1,V_P2,V_V2), r_bern, "p1 + rho V1^2/2 = p2 + rho V2^2/2", G_NONE},
 {E(V_DP,V_P1,V_P2), r_dpv, "dp = p1 - p2", G_VENT},
 {E(V_DP,V_RHO,V_V1,V_V2), r_dpbern, "dp = 1/2 rho (V2^2 - V1^2)", G_VENT},
 {E(V_V2,V_DP,V_RHO,V_CR), r_dpcr, "dp = 1/2 rho V2^2 (1 - (A2/A1)^2)", G_VENT},
 {E(V_DP,V_P0,V_P), r_dpp, "dp = p0 - p  (Pitot-static)", G_PITOT},
 {E(V_DP,V_Q), r_dpq, "dp = q  (Pitot-static)", G_PITOT},
 {E(V_DP,V_RHOL,V_DH), r_mano, "dp = rho_l g dh  (manometer)", G_NONE},
 {E(V_CP,V_PL,V_P,V_Q), r_cpp, "Cp = (p_loc - p) / q", G_NONE},
 {E(V_CP,V_VL,V_V), r_cpv, "Cp = 1 - (V_loc/V)^2", G_NONE},
 {E(V_CP,V_THETA), r_cyl, "Cp = 1 - 4 sin^2(theta)  (cylinder)", G_CYL},
 {E(V_CPC,V_CP,V_M), r_pg, "Cp = Cp0 / sqrt(1 - M^2)  (Prandtl-Glauert)", G_NONE},
 {E(V_DELTA,V_X,V_REX), r_dlam, "delta = 5.0 x / sqrt(Re_x)  (laminar)", G_LAMX},
 {E(V_DELTA,V_X,V_REX), r_dturb, "delta = 0.37 x / Re_x^0.2  (turbulent)", G_TURBX},
 {E(V_CFX,V_REX), r_cfxl, "cf_x = 0.664 / sqrt(Re_x)  (laminar)", G_LAMX},
 {E(V_CFX,V_REX), r_cfxt, "cf_x = 0.0592 / Re_x^0.2  (turbulent)", G_TURBX},
 {E(V_CF,V_RE), r_cfl, "Cf = 1.328 / sqrt(Re)  (laminar)", G_LAMC},
 {E(V_CF,V_RE), r_cft, "Cf = 0.074 / Re^0.2  (turbulent)", G_TURBC},
 {E(V_DF,V_Q,V_S,V_CF), r_df, "Df = q S Cf  (one side)", G_NONE},
 {E(V_LP,V_Q,V_C,V_CLS), r_lp, "L' = q c cl", G_NONE},
 {E(V_LP,V_RHO,V_V,V_GAM), r_kj, "L' = rho V Gamma  (Kutta-Joukowski)", G_NONE},
 {E(V_XCP,V_CLS,V_CM), r_xcp, "x_cp/c = 1/4 - cm_c/4 / cl", G_NONE},
};
#define NEQ ((int)(sizeof(EQS)/sizeof(EQS[0])))

int eq_count(void){ return NEQ; }
const char *eq_disp(int i){ return EQS[i].disp; }
int eq_has_var(int i, int var){ int k; for(k=0;EQS[i].vars[k]>=0;k++) if(EQS[i].vars[k]==var) return 1; return 0; }

void prob_init(Problem *p){
  int i; memset(p,0,sizeof(*p));
  for(i=0;i<NV;i++) p->step_of[i]=-1;
}
void prob_set(Problem *p, int var, double v, int how, const char *note){
  p->val[var]=v; p->known[var]=how;
  if(note){ strncpy(p->anote[var],note,71); p->anote[var][71]=0; }
}

static const char *gate_ok(Problem *p, int g){
  static const char *OK="";
  int f=p->flags;
  switch(g){
  case G_NONE: return OK;
  case G_ISA: return (f&C_ISA)?OK:0;
  case G_PITOT: return (f&C_PITOT)?OK:0;
  case G_VENT: return (f&C_VENT)?OK:0;
  case G_CYL: return (f&C_CYL)?OK:0;
  case G_BESTGL: return (f&C_BESTGL)?OK:0;
  case G_TE: return (f&C_TE)?OK:0;
  case G_LAMX: if(f&C_LAM) return OK; if(f&C_TURB) return 0;
    return (p->known[V_REX] && p->val[V_REX]<5e5)?"Re_x < 5e5 -> laminar":0;
  case G_TURBX: if(f&C_TURB) return OK; if(f&C_LAM) return 0;
    return (p->known[V_REX] && p->val[V_REX]>=5e5)?"Re_x > 5e5 -> turbulent assumed":0;
  case G_LAMC: if(f&C_LAM) return OK; if(f&C_TURB) return 0;
    return (p->known[V_RE] && p->val[V_RE]<5e5)?"Re < 5e5 -> laminar":0;
  case G_TURBC: if(f&C_TURB) return OK; if(f&C_LAM) return 0;
    return (p->known[V_RE] && p->val[V_RE]>=5e5)?"Re > 5e5 -> fully turbulent assumed":0;
  }
  return 0;
}

/* ---- numeric root finding for one unknown ---- */
static double ev(const Eq *e, double *v, int var, double x){ v[var]=x; return e->f(v); }
#define FIN(x) ((x)==(x) && (x)<1e300 && (x)>-1e300)

static int refine(const Eq *e, double *v, int var, double a, double b, double ra, int logsp, double *root){
  int it; double m=a, rm=0, rb=ev(e,v,var,b), scale=fabs(ra)>fabs(rb)?fabs(ra):fabs(rb);
  for(it=0;it<90;it++){
    m = logsp ? (a>0? sqrt(a*b) : -sqrt(a*b)) : 0.5*(a+b);
    rm=ev(e,v,var,m);
    if(!FIN(rm)) return 0;
    if(rm==0) break;
    if((rm<0)==(ra<0)){ a=m; ra=rm; } else { b=m; }
  }
  if(fabs(rm) > 0.5*scale && scale>0) return 0;   /* singularity, not a root */
  *root=m; return 1;
}

static int scan(const Eq *e, double *v, int var, double lo, double hi, int n, int logsp,
                double *roots, int nr, int maxr){
  int i; double xp=0, rp=0; int havep=0;
  for(i=0;i<=n && nr<maxr;i++){
    double x = logsp ? lo*pow(hi/lo,(double)i/n) : lo+(hi-lo)*i/n;
    double r = ev(e,v,var,x);
    if(!FIN(r)){ havep=0; continue; }
    if(r==0){ roots[nr++]=x; havep=0; continue; }
    if(havep && ((r<0)!=(rp<0))){ double rt; if(refine(e,v,var,xp,x,rp,logsp,&rt)) roots[nr++]=rt; }
    xp=x; rp=r; havep=1;
  }
  return nr;
}

static int solve1(const Eq *e, double *v, int var, double *out){
  double save=v[var], roots[8]; int nr=0, i, best=-1, fl=VARS[var].flags;
  if(fl&F_ANGLE){
    if(var==V_THETA) nr=scan(e,v,var,0,PI,1800,0,roots,0,8);
    else if(fl&F_SIGNED) nr=scan(e,v,var,-1.55,1.55,1860,0,roots,0,8);
    else nr=scan(e,v,var,0,1.5707,1000,0,roots,0,8);
  } else if(fl&F_SIGNED){
    nr=scan(e,v,var,-20,20,4000,0,roots,0,8);
    if(!nr) nr=scan(e,v,var,1e-12,1e12,480,1,roots,0,8);
    if(!nr) nr=scan(e,v,var,-1e-12,-1e12,480,1,roots,0,8);
  } else {
    nr=scan(e,v,var,1e-15,1e15,600,1,roots,0,8);
  }
  v[var]=save;
  if(!nr) return 0;
  for(i=0;i<nr;i++){
    if(best<0) best=i;
    else { double a=fabs(roots[i]), b=fabs(roots[best]);
      if(a < b*0.9999 || (a<=b*1.0001 && roots[i]>0 && roots[best]<0)) best=i; }
  }
  *out=roots[best]; return 1;
}

static int propagate(Problem *p){
  int changed=1, total=0;
  while(changed && p->nsteps<MAXSTEP){
    int i; changed=0;
    for(i=0;i<NEQ && p->nsteps<MAXSTEP;i++){
      const Eq *e=&EQS[i]; int k, nu=0, u=-1; const char *gn; double x;
      for(k=0;e->vars[k]>=0;k++) if(!p->known[e->vars[k]]){ nu++; u=e->vars[k]; }
      if(nu!=1) continue;
      gn=gate_ok(p,e->gate); if(!gn) continue;
      if(solve1(e,p->val,u,&x)){
        p->val[u]=x; p->known[u]=K_DERIVED; p->step_of[u]=p->nsteps;
        p->steps[p->nsteps].eq=i; p->steps[p->nsteps].var=u;
        p->steps[p->nsteps].note=(gn&&*gn)?gn:0; p->nsteps++;
        changed=1; total++;
      }
    }
  }
  return total;
}

static int ntargets_known(Problem *p){ int i,n=0; for(i=0;i<p->ntargets;i++) if(p->known[p->targets[i]]) n++; return n; }

int solve_problem(Problem *p, int use_defaults){
  propagate(p);
  if(!use_defaults) return ntargets_known(p);
  #define DONE (p->ntargets && ntargets_known(p)==p->ntargets)
  if(!DONE && !(p->flags&C_ISA) && (p->known[V_RHO]||p->known[V_P]||p->known[V_T]) && !p->known[V_H]){
    p->flags|=C_ISA; propagate(p);
  }
  if(!DONE && !p->known[V_H] && !p->known[V_RHO]){
    p->flags|=C_ISA; prob_set(p,V_H,0,K_ASSUMED,"standard sea level assumed"); propagate(p);
  }
  if(!DONE && !p->known[V_A0]){ prob_set(p,V_A0,2*PI,K_ASSUMED,"thin airfoil theory, a0 = 2 pi"); propagate(p); }
  if(!DONE && !p->known[V_AL0]){ prob_set(p,V_AL0,0,K_ASSUMED,"symmetric airfoil assumed"); propagate(p); }
  if(!DONE && !p->known[V_E] && !p->known[V_K]){ prob_set(p,V_E,1,K_ASSUMED,"elliptic lift distribution assumed"); propagate(p); }
  if(!DONE && !p->known[V_X] && !(p->flags&C_TE)){ p->flags|=C_TE; propagate(p); }
  if(!DONE && !p->known[V_RHOL] && p->known[V_DH]){ prob_set(p,V_RHOL,1000,K_ASSUMED,"water manometer assumed"); propagate(p); }
  if(!DONE && (p->flags&C_VENT) && p->known[V_V2] && !p->known[V_V]){
    prob_set(p,V_V,p->val[V_V2],K_ASSUMED,"freestream = test-section velocity"); propagate(p); }
  return ntargets_known(p);
}

/* ---- output ---- */
static void mark(Problem *p, int var, char *need, char *needv){
  int s=p->step_of[var], k;
  if(needv[var]) return;
  needv[var]=1;
  if(s<0) return;
  need[s]=1;
  for(k=0;EQS[p->steps[s].eq].vars[k]>=0;k++){ int u=EQS[p->steps[s].eq].vars[k]; if(u!=var) mark(p,u,need,needv); }
}

void print_solution(Problem *p){
  char need[MAXSTEP], needv[NV], buf[96];
  int i, n=0, any;
  memset(need,0,sizeof need); memset(needv,0,sizeof needv);
  for(i=0;i<p->ntargets;i++) if(p->known[p->targets[i]]) mark(p,p->targets[i],need,needv);
  out("GIVEN:\n");
  for(i=0;i<NV;i++) if(p->known[i]==K_GIVEN){
    fmt_value(i,p->val[i],p->english,buf,sizeof buf);
    out("  %s = %s%s%s\n",VARS[i].sym,buf,p->anote[i][0]?"  ":"",p->anote[i]);
  }
  any=0;
  for(i=0;i<NV;i++) if(p->known[i]==K_ASSUMED && needv[i]){
    if(!any){ out("ASSUMED:\n"); any=1; }
    fmt_value(i,p->val[i],p->english,buf,sizeof buf);
    out("  %s = %s  (%s)\n",VARS[i].sym,buf,p->anote[i]);
  }
  if(p->ntargets){
    any=0;
    for(i=0;i<p->nsteps;i++) if(need[i]){
      const Step *s=&p->steps[i]; const Eq *e=&EQS[s->eq]; int k, first=1;
      if(!any){ out("SOLUTION:\n"); any=1; }
      n++;
      out("%d) %s\n",n,e->disp);
      if(s->note) out("   [%s]\n",s->note);
      out("   using ");
      for(k=0;e->vars[k]>=0;k++){ int u=e->vars[k]; if(u==s->var) continue;
        fmt_value(u,p->val[u],0,buf,sizeof buf);
        out("%s%s=%s",first?"":", ",VARS[u].sym,buf); first=0; }
      fmt_value(s->var,p->val[s->var],0,buf,sizeof buf);
      out("\n   => %s = %s\n",VARS[s->var].sym,buf);
    }
    out("ANSWER:\n");
    for(i=0;i<p->ntargets;i++){ int t=p->targets[i];
      if(p->known[t]){ fmt_value(t,p->val[t],p->english,buf,sizeof buf);
        out("  %s (%s) = %s\n",VARS[t].sym,VARS[t].name,buf); }
      else {
        int e, shown=0;
        out("  %s (%s): not enough data.\n",VARS[t].sym,VARS[t].name);
        for(e=0;e<NEQ && shown<3;e++) if(eq_has_var(e,t) && gate_ok(p,EQS[e].gate)){
          int k, f=1; out("   try %s  missing:",EQS[e].disp);
          for(k=0;EQS[e].vars[k]>=0;k++){ int u=EQS[e].vars[k]; if(u!=t && !p->known[u]){ out("%s%s",f?" ":", ",VARS[u].sym); f=0; } }
          out("\n"); shown++; }
      }
    }
  }
}

void print_equations(void){
  int i; out("EQUATIONS (%d):\n",NEQ);
  for(i=0;i<NEQ;i++) out("%2d %s\n",i+1,EQS[i].disp);
}

/* NACA 4-digit thin airfoil theory: zero-lift angle and cm_c/4 */
int naca4(const char *d, double *al0, double *cm, double *tc){
  double m,pp,s0=0,s1=0,s2=0; int i, N=4000;
  if(strlen(d)!=4) return 0;
  m=(d[0]-'0')/100.0; pp=(d[1]-'0')/10.0; *tc=((d[2]-'0')*10+(d[3]-'0'))/100.0;
  if(m==0||pp==0){ *al0=0; *cm=0; return 1; }
  for(i=0;i<N;i++){
    double th=(i+0.5)*PI/N, x=0.5*(1-cos(th)), dz;
    dz = x<pp ? 2*m/(pp*pp)*(pp-x) : 2*m/((1-pp)*(1-pp))*(pp-x);
    s0+=dz*(cos(th)-1); s1+=dz*cos(th); s2+=dz*cos(2*th);
  }
  s0*=PI/N; s1*=PI/N; s2*=PI/N;
  *al0=-s0/PI;
  *cm=PI/4*((2/PI)*s2-(2/PI)*s1);
  return 1;
}
