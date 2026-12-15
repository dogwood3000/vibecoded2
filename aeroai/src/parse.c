/* Free-text aerodynamics problem parser */
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <stdlib.h>
#include <math.h>
#include "parse.h"

#define MAXT 2048
#define MAXOCC 160
#define MAXNUM 32
#define D2R 0.017453292519943

typedef struct { int s, e, var; } Occ;
typedef struct { int s, e; double v; int dim, eng, used; } Num;

static char lw[MAXT], og[MAXT];
static int L;
static Occ occ[MAXOCC]; static int nocc;
static Occ socc[MAXOCC]; static int nsocc;   /* symbol occurrences: var = index into SYMBOLS */
static Num nums[MAXNUM]; static int nnum;
static int stpos[16], stnum[16], nst;

static int isw(int c){ return isalnum(c) || c=='_' || (c&0x80); }
static int has(const char *w){ return strstr(lw,w)!=0; }
static int has_in(const char *w, int a, int b){
  const char *p=lw+a; int n=(int)strlen(w);
  while((p=strstr(p,w))){ if(p-lw+n<=b) return 1; if(p-lw>=b) return 0; p++; }
  return 0;
}

/* ---------- preprocessing ---------- */
static void del_char(int i){ memmove(lw+i,lw+i+1,L-i); memmove(og+i,og+i+1,L-i); L--; }

static void preprocess(Problem *p){
  int i;
  /* thousands separators 10,000 */
  for(i=1;i+3<L;i++)
    if(lw[i]==',' && isdigit((unsigned char)lw[i-1]) && isdigit((unsigned char)lw[i+1]) &&
       isdigit((unsigned char)lw[i+2]) && isdigit((unsigned char)lw[i+3]) && !isdigit((unsigned char)lw[i+4])) del_char(i);
  /* NACA dddd */
  { char *q=strstr(lw,"naca");
    if(q){ int j=(int)(q-lw)+4, k=0; while(lw[j]==' '||lw[j]=='-') j++;
      while(isdigit((unsigned char)lw[j+k]) && k<6) k++;
      if(k==4){ memcpy(p->naca,lw+j,4); p->naca[4]=0; memset(lw+j,'_',4); memset(og+j,'_',4); }
      else if(k>0){ memset(lw+j,'_',k); memset(og+j,'_',k); } } }
  /* station markers: point 1, station 2, section 1, location 2 */
  { static const char *M[]={"point ","station ","section ","location ","position ","plane ",0}; int m;
    nst=0;
    for(m=0;M[m];m++){ char *q=lw;
      while((q=strstr(q,M[m]))){ int j=(int)(q-lw)+(int)strlen(M[m]);
        if((lw[j]=='1'||lw[j]=='2') && !isw((unsigned char)lw[j+1]) && nst<16){
          stpos[nst]=j; stnum[nst]=lw[j]-'0'; nst++; lw[j]='_'; og[j]='_'; }
        q++; } } }
  /* "1st"/"2nd" */
  for(i=0;i+2<L;i++){ if(!strncmp(lw+i,"1st",3)||!strncmp(lw+i,"2nd",3)){ lw[i]='_'; og[i]='_'; } }
}

/* ---------- clauses ---------- */
static int is_bound(int i){
  char c=lw[i];
  if(c==','||c==';'||c=='?'||c=='!'||c=='\n') return 1;
  if(c=='.' && (i+1>=L || lw[i+1]==' ') && !(i>0 && isdigit((unsigned char)lw[i-1]) && i+1<L && isdigit((unsigned char)lw[i+1]))) return 1;
  if(c==' '){ static const char *W[]={" and "," with "," while "," but "," if "," where "," when ",0}; int k;
    for(k=0;W[k];k++) if(!strncmp(lw+i,W[k],strlen(W[k]))){
      if(k==0){ int b=i-45<0?0:i-45; char save=lw[i]; lw[i]=0;
        if(strstr(lw+b,"between ")){ lw[i]=save; return 0; } lw[i]=save; }
      return 1; } }
  return 0;
}
static int cl_start(int pos){ int i; for(i=pos-1;i>=0;i--) if(is_bound(i)) return i+1; return 0; }
static int cl_end(int pos){ int i; for(i=pos;i<L;i++) if(is_bound(i)) return i; return L; }

/* ---------- phrase / symbol occurrences ---------- */
static void find_occ(void){
  int k; nocc=0;
  for(k=0;PHRASES[k].s;k++){
    const char *ph=PHRASES[k].s; int n=(int)strlen(ph); const char *q=lw;
    while((q=strstr(q,ph)) && nocc<MAXOCC){
      int s=(int)(q-lw), e=s+n;
      if((s==0||!isw((unsigned char)lw[s-1])) && (e>=L||!isw((unsigned char)lw[e]))){
        occ[nocc].s=s; occ[nocc].e=e; occ[nocc].var=PHRASES[k].var; nocc++; }
      q++;
    }
  }
  /* ignore phrases (absorb words like "drag" in "drag polar") */
  { static const char *IG[]={"drag polar","lift curve","wind tunnel","lift distribution","pressure distribution",
      "pressure gradient","drag bucket","lift slope of the airfoil",0};
    for(k=0;IG[k];k++){ const char *q=lw; int n=(int)strlen(IG[k]);
      while((q=strstr(q,IG[k])) && nocc<MAXOCC){ occ[nocc].s=(int)(q-lw); occ[nocc].e=occ[nocc].s+n; occ[nocc].var=-1; nocc++; q++; } } }
  /* drop occurrences contained in a longer one */
  { int i,j,m=0; Occ tmp[MAXOCC];
    for(i=0;i<nocc;i++){ int drop=0;
      for(j=0;j<nocc;j++) if(j!=i && occ[j].s<=occ[i].s && occ[j].e>=occ[i].e &&
         (occ[j].e-occ[j].s)>(occ[i].e-occ[i].s)){ drop=1; break; }
      if(!drop) tmp[m++]=occ[i]; }
    memcpy(occ,tmp,sizeof(Occ)*m); nocc=m; }
  /* symbols, case-sensitive on original text */
  nsocc=0;
  for(k=0;SYMBOLS[k].s;k++){
    const char *sy=SYMBOLS[k].s; int n=(int)strlen(sy); const char *q=og; int dup=0, j;
    for(j=0;j<k;j++) if(!strcmp(SYMBOLS[j].s,sy)) { dup=1; break; }
    if(dup) continue;
    while((q=strstr(q,sy)) && nsocc<MAXOCC){
      int s=(int)(q-og), e=s+n;
      if((s==0||!isw((unsigned char)og[s-1])) && (e>=L||!isw((unsigned char)og[e]) )){
        socc[nsocc].s=s; socc[nsocc].e=e; socc[nsocc].var=k; nsocc++; }
      q++;
    }
  }
  { int i,j,m=0; Occ tmp[MAXOCC];
    for(i=0;i<nsocc;i++){ int drop=0;
      for(j=0;j<nsocc && !drop;j++) if(j!=i && socc[j].s<=socc[i].s && socc[j].e>=socc[i].e &&
         (socc[j].e-socc[j].s)>(socc[i].e-socc[i].s)) drop=1;
      for(j=0;j<nocc && !drop;j++) if(occ[j].s<=socc[i].s && occ[j].e>=socc[i].e &&
         (occ[j].e-occ[j].s)>(socc[i].e-socc[i].s)) drop=1;
      if(!drop) tmp[m++]=socc[i]; }
    memcpy(socc,tmp,sizeof(Occ)*m); nsocc=m; }
}

/* ---------- numbers & units ---------- */
static int match_unit(int j, int *dim, double *f, double *off, int *eng){
  int k, best=-1, bl=0;
  while(lw[j]==' ') j++;
  if((unsigned char)lw[j]==0xC2 && (unsigned char)lw[j+1]==0xB0){ /* degree sign */
    int c=lw[j+2];
    if(c=='c'){ *dim=D_TEMP; *f=1; *off=273.15; *eng=0; return j+3; }
    if(c=='f'){ *dim=D_TEMP; *f=5.0/9; *off=255.3722222; *eng=1; return j+3; }
    if(c=='r'){ *dim=D_TEMP; *f=5.0/9; *off=0; *eng=1; return j+3; }
    *dim=D_ANG; *f=D2R; *off=0; *eng=0; return j+2;
  }
  if(lw[j]=='%'){ *dim=D_NONE; *f=0.01; *off=0; *eng=0; return j+1; }
  for(k=0;UNITS[k].s;k++){
    int n=(int)strlen(UNITS[k].s);
    if(n>bl && !strncmp(lw+j,UNITS[k].s,n) && !isalnum((unsigned char)lw[j+n]) && lw[j+n]!='^'){ best=k; bl=n; }
  }
  if(best<0) return -1;
  *dim=UNITS[best].dim; *f=UNITS[best].f; *off=UNITS[best].off; *eng=UNITS[best].eng;
  return j+bl;
}

/* parse number at i; returns end index or -1 */
static int read_num(int i, double *val){
  int j=i, neg=0; double m; char buf[48]; int k=0;
  if(lw[j]=='-'){ neg=1; j++; }
  while((isdigit((unsigned char)lw[j])||lw[j]=='.') && k<40) buf[k++]=lw[j++];
  if(lw[j]=='e' && (isdigit((unsigned char)lw[j+1]) || ((lw[j+1]=='-'||lw[j+1]=='+') && isdigit((unsigned char)lw[j+2])))){
    buf[k++]=lw[j++]; if(lw[j]=='-'||lw[j]=='+') buf[k++]=lw[j++];
    while(isdigit((unsigned char)lw[j]) && k<46) buf[k++]=lw[j++];
  }
  buf[k]=0; if(!k || !strcmp(buf,".")) return -1;
  m=atof(buf);
  /* x10^n, *10^n, 10^n */
  { int t=j; while(lw[t]==' ') t++;
    if(lw[t]=='x'||lw[t]=='*'||((unsigned char)lw[t]==0xC3 && (unsigned char)lw[t+1]==0x97)){
      int u=t+((unsigned char)lw[t]==0xC3?2:1); while(lw[u]==' ') u++;
      if(!strncmp(lw+u,"10^",3)){ int sgn=1, ex=0; u+=3; if(lw[u]=='('){u++;} if(lw[u]=='-'){sgn=-1;u++;} else if(lw[u]=='+')u++;
        if(isdigit((unsigned char)lw[u])){ while(isdigit((unsigned char)lw[u])) ex=ex*10+(lw[u++]-'0'); if(lw[u]==')')u++;
          m*=pow(10.0,sgn*ex); j=u; } } }
    else if(m==10 && lw[j]=='^'){ int u=j+1, sgn=1, ex=0; if(lw[u]=='-'){sgn=-1;u++;}
      if(isdigit((unsigned char)lw[u])){ while(isdigit((unsigned char)lw[u])) ex=ex*10+(lw[u++]-'0'); m=pow(10.0,sgn*ex); j=u; } } }
  *val=neg?-m:m; return j;
}

static void scan_numbers(void){
  int i; nnum=0;
  for(i=0;i<L && nnum<MAXNUM;i++){
    int c=(unsigned char)lw[i], start=0;
    if(isdigit(c) || (c=='.' && isdigit((unsigned char)lw[i+1]))) start=1;
    if(c=='-' && isdigit((unsigned char)lw[i+1]) && (i==0 || strchr(" =(:,",lw[i-1]))) start=1;
    if(!start) continue;
    if(i>0 && (isalpha((unsigned char)lw[i-1])||lw[i-1]=='_'||lw[i-1]=='^'||lw[i-1]=='/')){ while(i<L && isw((unsigned char)lw[i])) i++; continue; }
    { double v; int e=read_num(i,&v), dim=D_NONE, eng=0, ue; double f=1, off=0;
      if(e<0) continue;
      ue=match_unit(e,&dim,&f,&off,&eng);
      nums[nnum].s=i; nums[nnum].v=v; nums[nnum].used=0;
      if(ue>0){ nums[nnum].v=v*f+off; nums[nnum].dim=dim; nums[nnum].eng=eng; nums[nnum].e=ue; }
      else { nums[nnum].dim=D_NONE; nums[nnum].eng=0; nums[nnum].e=e; }
      nnum++; i=nums[nnum-1].e-1; }
  }
}

int parse_value(const char *s, double *si, int *dim, int *eng){
  int i;
  strncpy(lw,s,MAXT-8); lw[MAXT-8]=0; L=(int)strlen(lw);
  for(i=0;i<L;i++) lw[i]=(char)tolower((unsigned char)lw[i]);
  memset(lw+L,0,8);
  scan_numbers();
  if(!nnum) return 0;
  *si=nums[0].v; *dim=nums[0].dim; *eng=nums[0].eng; return 1;
}

/* ---------- variable resolution ---------- */
static const char *AIRW[]={"airfoil","aerofoil","section","2-d","2d","two-dimensional","infinite wing","naca",0};
static const char *WINGW[]={"wing","aspect ratio","span","airplane","aircraft","plane","glider","finite",0};
static int ctx_words(const char **W, int a, int b){ int k; for(k=0;W[k];k++) if(has_in(W[k],a,b)) return 1; return 0; }
static int is_airfoil_ctx(int pos, Problem *p){
  int a=cl_start(pos), b=cl_end(pos);
  int ca=ctx_words(AIRW,a,b), cw=ctx_words(WINGW,a,b);
  if(has_in("infinite wing",a,b)) return 1;
  if(ca && !cw) return 1;
  if(cw && !ca) return 0;
  return (p->flags&C_AIRFOIL) && !(p->flags&C_WING);
}
static int station_at(int pos){
  int a=cl_start(pos), b=cl_end(pos), k;
  static const char *S1[]={"inlet","upstream","entrance","settling chamber","reservoir","intake",0};
  static const char *S2[]={"throat","test section","test-section","outlet","exit","downstream",0};
  for(k=0;k<nst;k++) if(stpos[k]>=a && stpos[k]<b) return stnum[k];
  for(k=0;S1[k];k++) if(has_in(S1[k],a,b)) return 1;
  for(k=0;S2[k];k++) if(has_in(S2[k],a,b)) return 2;
  return 0;
}
static int refine_var(int var, int pos, Problem *p){
  if(var==V_CL && is_airfoil_ctx(pos,p)) var=V_CLS;
  else if(var==V_A && is_airfoil_ctx(pos,p)) var=V_A0;
  else if(var==V_CD && is_airfoil_ctx(pos,p)) var=V_CD0;
  if(var==V_H && (has("manometer")||has("column"))) var=V_DH;
  if(p->flags&C_VENT){
    int st=station_at(pos);
    if(st==1){ if(var==V_V) var=V_V1; else if(var==V_P) var=V_P1; else if(var==V_S) var=V_A1; }
    if(st==2){ if(var==V_V) var=V_V2; else if(var==V_P) var=V_P2; else if(var==V_S) var=V_A2; }
  }
  return var;
}
static int compat(int var, int dim){
  int vd;
  if(var<0) return 0;
  vd=VARS[var].dim;
  if(dim==D_NONE) return 1;
  if(vd==dim) return 1;
  if(dim==D_MASS && var==V_W) return 1;
  if(dim==D_FORCE && var==V_MASS) return 1;
  return 0;
}
static int default_var(int dim, double v, Problem *p){
  switch(dim){
  case D_VEL: return V_V; case D_DENS: return V_RHO; case D_PRES: return V_P; case D_TEMP: return V_T;
  case D_AREA: return V_S; case D_FORCE: return V_W; case D_MASS: return V_MASS; case D_ANG: return V_ALPHA;
  case D_PERANG: return (p->flags&C_WING)&&!(p->flags&C_AIRFOIL)? V_A : V_A0;
  case D_POWER: return V_PAV; case D_VDYN: return V_MU; case D_M2S: return V_NU; case D_MDOT: return V_MDOT;
  case D_FPL: return V_LP; case D_LEN: return v>=100? V_H : V_C;
  }
  return -1;
}
static int sym_var(int symidx, int dim){
  const char *s=SYMBOLS[symidx].s; int k, first=-1;
  for(k=0;SYMBOLS[k].s;k++) if(!strcmp(SYMBOLS[k].s,s)){
    if(first<0) first=SYMBOLS[k].var;
    if(dim!=D_NONE && VARS[SYMBOLS[k].var].dim==dim) return SYMBOLS[k].var;
  }
  if(dim!=D_NONE && !compat(first,dim)) return -1;
  return first;
}

static void assign(Problem *p, Num *n, int var){
  double v=n->v;
  if(var<0) return;
  if(n->dim==D_MASS && var==V_W) var=V_MASS;
  if(n->dim==D_FORCE && var==V_MASS) var=V_W;
  if(n->dim==D_NONE){
    if(VARS[var].dim==D_ANG) v*=D2R;                       /* bare angles = degrees */
    if(VARS[var].dim==D_PERANG && v<0.5) v*=57.29577951308; /* small slope = per degree */
  }
  if(p->known[var]) return;
  prob_set(p,var,v,K_GIVEN,0);
  if(n->eng) p->english=1;
  n->used=1;
}

/* drag polar "cd = 0.025 + 0.05 cl^2" */
static int try_polar(Problem *p, int i){
  int j, k;
  if(i+1>=nnum) return 0;
  j=nums[i].e; while(lw[j]==' ') j++;
  if(lw[j]!='+') return 0;
  if(nums[i+1].s<=j) return 0;
  k=nums[i+1].e; while(lw[k]==' '||lw[k]=='*') k++;
  if(strncmp(lw+k,"cl",2)) return 0;
  if(!(lw[k+2]=='^'||lw[k+2]=='2'||((unsigned char)lw[k+2]==0xC2)||lw[k+2]=='*')) return 0;
  if(!p->known[V_CD0]) prob_set(p,V_CD0,nums[i].v,K_GIVEN,"from drag polar");
  if(!p->known[V_K]) prob_set(p,V_K,nums[i+1].v,K_GIVEN,"from drag polar");
  nums[i].used=nums[i+1].used=2;
  return 1;
}

static void set_flags(Problem *p){
  int f=0;
  if(has("pitot")) f|=C_PITOT;
  if(nst||has("venturi")||has("contraction")||has("nozzle")||has(" duct")||has("pipe")||has("settling")||
     has("reservoir")||has("throat")||has("inlet")||has("area ratio")||(has("upstream")&&has("downstream"))) f|=C_VENT;
  if(has("turbulent") && !has("laminar")) f|=C_TURB;
  if(has("laminar") && !has("turbulent")) f|=C_LAM;
  if(has("fully turbulent")) { f|=C_TURB; f&=~C_LAM; }
  if(has("cylinder")) f|=C_CYL;
  if(has("maximum range")||has("max range")||has("best glide")||has("minimum glide angle")||has("maximum glide")||
     has("farthest")||has("max glide")||has("maximum distance")||has("maximum horizontal")) f|=C_BESTGL;
  if(has("trailing edge")||has("end of the plate")||has("end of plate")||has("rear of the plate")) f|=C_TE;
  if(has("altitude")||has("sea level")||has("standard atmos")||has("standard day")||has(" isa")||has("above sea")) f|=C_ISA;
  if(ctx_words(AIRW,0,L)) f|=C_AIRFOIL;
  if(ctx_words(WINGW,0,L)) f|=C_WING;
  if(has("infinite wing") && !has("finite wing")) {}
  p->flags|=f;
}

static int find_targets(Problem *p){
  static const char *TR[]={"find","calculate","compute","determine","what is","what's","what are","what will",
    "estimate","solve for","obtain","how fast","how much","how high","how far","how large","evaluate","predict",
    "what would","calc ","get the","the required","needed",0};
  int t=-1, k, i, nt=0;
  for(k=0;TR[k];k++){ const char *q=strstr(lw,TR[k]); if(q && (t<0 || q-lw<t)) t=(int)(q-lw); }
  if(t<0){ /* last sentence if question */
    int e=L; while(e>0 && lw[e-1]==' ') e--;
    if(e>0 && lw[e-1]=='?'){ for(t=e-2;t>0;t--) if(lw[t]=='.'&&lw[t+1]==' ') break; }
    else return 0;
  }
  /* merge phrase and symbol occurrences after t, in order */
  for(i=t;i<L && nt<6;i++){
    int var=-2, k2;
    for(k2=0;k2<nocc;k2++) if(occ[k2].s==i){ var=occ[k2].var; break; }
    if(var==-2) for(k2=0;k2<nsocc;k2++) if(socc[k2].s==i){
      const char *s=SYMBOLS[socc[k2].var].s; int e=socc[k2].e;
      if(!strcmp(s,"a")||!strcmp(s,"A")||!strcmp(s,"u")||!strcmp(s,"v")) break;
      if(strlen(s)==1 && islower((unsigned char)s[0]) && s[0]!='q' && s[0]!='e') break;
      while(og[e]==' ') e++;
      if(og[e]=='='||og[e]==':') break;
      var=SYMBOLS[socc[k2].var].var; break; }
    if(var<0) continue;
    var=refine_var(var,i,p);
    if(p->known[var]==K_GIVEN && !p->anote[var][0]) continue;
    { int dup=0; for(k2=0;k2<nt;k2++) if(p->targets[k2]==var) dup=1;
      if(!dup) p->targets[nt++]=var; }
  }
  p->ntargets=nt;
  return nt;
}

int parse_problem(const char *text, Problem *p){
  int i, ng=0;
  strncpy(og,text,MAXT-8); og[MAXT-8]=0; L=(int)strlen(og);
  memcpy(lw,og,L+1);
  for(i=0;i<L;i++) if(!(lw[i]&0x80)) lw[i]=(char)tolower((unsigned char)lw[i]);
  memset(lw+L,0,8); memset(og+L,0,8);
  preprocess(p);
  set_flags(p);
  find_occ();
  scan_numbers();
  for(i=0;i<nnum;i++){
    Num *n=&nums[i]; int var=-1, k, cs, ce, lo, j, best;
    if(n->used) continue;
    if(try_polar(p,i)) { ng+=2; continue; }
    cs=cl_start(n->s); ce=cl_end(n->s);
    lo=cs; for(j=0;j<i;j++) if(nums[j].e<=n->s && nums[j].e>lo) lo=nums[j].e;
    /* a) symbol assignment  sym = value */
    { int b=n->s-1; while(b>=0 && og[b]==' ') b--;
      if(b>=0 && (og[b]=='='||og[b]==':')){ b--; while(b>=0 && og[b]==' ') b--;
        for(k=0;k<nsocc;k++) if(socc[k].e==b+1){ var=sym_var(socc[k].var,n->dim); if(var>=0) break; } } }
    /* b) nearest phrase before, in clause */
    if(var<0){ best=-1;
      for(k=0;k<nocc;k++) if(occ[k].e<=n->s && occ[k].s>=lo && occ[k].var>=0){
        int rv=refine_var(occ[k].var,occ[k].s,p);
        if(compat(rv,n->dim) && (best<0 || occ[k].e>occ[best].e)) best=k; }
      if(best>=0) var=refine_var(occ[best].var,occ[best].s,p); }
    /* c) phrase right after, before next number */
    if(var<0){ int hi=ce; best=-1;
      if(i+1<nnum && nums[i+1].s<hi) hi=nums[i+1].s;
      for(k=0;k<nocc;k++) if(occ[k].s>=n->e && occ[k].e<=hi && occ[k].var>=0){
        int rv=refine_var(occ[k].var,occ[k].s,p);
        if(compat(rv,n->dim) && (best<0 || occ[k].s<occ[best].s)) best=k; }
      if(best>=0) var=refine_var(occ[best].var,occ[best].s,p); }
    /* d) default by unit */
    if(var<0 && n->dim!=D_NONE){ var=default_var(n->dim,n->v,p); if(var>=0) var=refine_var(var,n->s,p); }
    if(var>=0 && !p->known[var]){ assign(p,n,var); ng++; }
    else if(var>=0 && p->known[var] && n->dim!=D_NONE){
      /* second value of same kind, e.g. two velocities: try station or local variants */
      int alt=-1;
      if(var==V_V && !p->known[V_VL]) alt=V_VL; else if(var==V_P && !p->known[V_PL]) alt=V_PL;
      if(alt>=0){ assign(p,n,alt); ng++; }
    }
  }
  if(p->known[V_H]) p->flags|=C_ISA;
  /* keyword-implied values */
  if(has("sea level") && !p->known[V_H]){ prob_set(p,V_H,0,K_GIVEN,"(sea level)"); p->flags|=C_ISA; }
  if((has("elliptic")) && !p->known[V_E]) prob_set(p,V_E,1,K_GIVEN,"(elliptic)");
  if((has("symmetric")||has("flat plate airfoil")||has("thin flat plate")) && !p->known[V_AL0]) prob_set(p,V_AL0,0,K_GIVEN,"(symmetric)");
  if(has("mercury") && !p->known[V_RHOL]) prob_set(p,V_RHOL,13600,K_GIVEN,"(mercury)");
  else if(has("water") && (has("manometer")||has("column")) && !p->known[V_RHOL]) prob_set(p,V_RHOL,1000,K_GIVEN,"(water)");
  if(p->naca[0]){ double al0, cm, tc; char nb[72];
    if(naca4(p->naca,&al0,&cm,&tc)){
      snprintf(nb,sizeof nb,"(NACA %s, thin airfoil theory)",p->naca);
      if(!p->known[V_AL0]) prob_set(p,V_AL0,al0,K_GIVEN,nb);
      if(!p->known[V_CM]) prob_set(p,V_CM,cm,K_GIVEN,nb);
      if(!p->known[V_TC]) prob_set(p,V_TC,tc,K_GIVEN,nb);
    } }
  find_targets(p);
  return ng;
}

int find_mentioned_vars(const char *text, int *vars, int max){
  int n=0, k, j;
  strncpy(og,text,MAXT-8); og[MAXT-8]=0; L=(int)strlen(og);
  memcpy(lw,og,L+1);
  for(k=0;k<L;k++) lw[k]=(char)tolower((unsigned char)lw[k]);
  find_occ();
  for(k=0;k<nocc && n<max;k++){ int v=occ[k].var, d=0; if(v<0) continue;
    for(j=0;j<n;j++){ if(vars[j]==v) d=1; }
    if(!d) vars[n++]=v; }
  return n;
}
