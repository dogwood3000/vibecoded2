/* On-device NLP: int8 MLP topic classifier + hashed TF-IDF retrieval + MCQ reasoning */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <ctype.h>
#include "nlp.h"
#include "textproc.h"
#include "platform.h"
#include "parse.h"
#include "solver.h"
#include "kb_data.h"
#include "model_weights.h"

#define RDIM 4096
#define FMAX 64
#define MAXTOK 200

typedef struct { short idx[FMAX]; float w[FMAX]; int n; int par, pcount, stat; float norm; } FVec;
static FVec fv[KB_N];
static float idf[RDIM];
static char toks[MAXTOK][TP_WLEN];
static float qsim[KB_N];
static int fact_head[KB_N][3];

static int lower_has(const char *s, const char *w){
  char b[600]; int i; strncpy(b,s,599); b[599]=0; for(i=0;b[i];i++) b[i]=(char)tolower((unsigned char)b[i]);
  return strstr(b,w)!=0;
}
static int is_static(const char *s){
  static const char *W[]={"same","unchanged","constant","independent","no effect","not change","does not affect",
    "unaffected","does not depend","not depend",0};
  int k; for(k=0;W[k];k++) if(lower_has(s,W[k])) return 1; return 0;
}

static void main_clause(const char *src, char *dst, int n){
  static const char *CUT[]={" because ","(",";",", which",", so "," so that",", while"," while ",", but",": ",", making"," but ",0};
  int k, e; strncpy(dst,src,n-1); dst[n-1]=0; e=(int)strlen(dst);
  for(k=0;CUT[k];k++){ char *q=strstr(dst,CUT[k]); if(q && q-dst>12 && q-dst<e) e=(int)(q-dst); }
  dst[e]=0;
}
/* comparative facts "X ... than Y": +1 if option terms are on the X side, -1 if only on the Y side, 0 otherwise */
static int than_side(const char *fact, const char *content){
  static char before[400], ta[MAXTOK][TP_WLEN], tb[MAXTOK][TP_WLEN], tc[32][TP_WLEN];
  const char *q=strstr(fact," than "); int na, nb, nc, i, j, inb=0, ina=0;
  if(!q || !content[0]) return 0;
  i=(int)(q-fact); if(i>399) i=399; memcpy(before,fact,i); before[i]=0;
  na=tp_tokenize(before,ta,MAXTOK); nb=tp_tokenize(q+6,tb,MAXTOK); nc=tp_tokenize(content,tc,32);
  for(i=0;i<nc;i++){ int a=0,b=0; for(j=0;j<na;j++) if(!strcmp(tc[i],ta[j])) a=1; for(j=0;j<nb;j++) if(!strcmp(tc[i],tb[j])) b=1;
    if(a && !b) ina=1;
    if(b && !a) inb=1; }
  if(ina && !inb) return 1;
  if(inb && !ina) return -1;
  return 0;
}

static int text_feats(const char *s, int *feat, int maxf){
  int n=tp_tokenize(s,toks,MAXTOK);
  return tp_features(toks,n,feat,maxf,RDIM);
}

void nlp_init(void){
  static unsigned short df[RDIM];
  int i, f[400], n, k;
  memset(df,0,sizeof df);
  for(i=0;i<KB_N;i++){
    static unsigned char seen[RDIM]; memset(seen,0,sizeof seen);
    n=text_feats(KB_FACT[i],f,400);
    for(k=0;k<n;k++) if(!seen[f[k]]){ seen[f[k]]=1; df[f[k]]++; }
  }
  for(i=0;i<RDIM;i++) idf[i]=(float)(log((KB_N+1.0)/(df[i]+1.0))+1.0);
  for(i=0;i<KB_N;i++){
    static float acc[RDIM]; float norm=0; int j;
    n=text_feats(KB_FACT[i],f,400);
    fv[i].n=0;
    for(k=0;k<n;k++) acc[f[k]]=idf[f[k]];
    for(k=0;k<n;k++) if(acc[f[k]]>0 && fv[i].n<FMAX){
      fv[i].idx[fv[i].n]=(short)f[k]; fv[i].w[fv[i].n]=acc[f[k]]; fv[i].n++;
      norm+=acc[f[k]]*acc[f[k]]; acc[f[k]]=0; }
    for(k=0;k<n;k++) acc[f[k]]=0;
    norm=(float)sqrt(norm); fv[i].norm=norm; if(norm>0) for(j=0;j<fv[i].n;j++) fv[i].w[j]/=norm;
    { char mc[400]; main_clause(KB_FACT[i],mc,sizeof mc);
      fv[i].par=tp_polarity(mc,&fv[i].pcount);
    { int nt=tp_tokenize(KB_FACT[i],toks,MAXTOK), h;
      for(h=0;h<3;h++) fact_head[i][h] = h<nt ? (int)(tp_hash(toks[h])%RDIM) : -1; }
      fv[i].stat=is_static(mc); }
  }
}

/* ---- neural topic classifier ---- */
void nlp_classify(const char *text, float *prob){
  int f[400], n, i, j; float h[MODEL_HID], z[MODEL_OUT], mx, s=0;
  static unsigned char on[MODEL_DIM];
  int nt=tp_tokenize(text,toks,MAXTOK);
  n=tp_features(toks,nt,f,400,MODEL_DIM);
  memset(on,0,sizeof on);
  for(i=0;i<n;i++) on[f[i]]=1;
  for(j=0;j<MODEL_HID;j++) h[j]=0;
  for(i=0;i<MODEL_DIM;i++) if(on[i]) for(j=0;j<MODEL_HID;j++) h[j]+=MODEL_W1[i][j];
  for(j=0;j<MODEL_HID;j++){ h[j]=h[j]*MODEL_S1+MODEL_B1[j]; if(h[j]<0) h[j]=0; }
  for(i=0;i<MODEL_OUT;i++){ z[i]=MODEL_B2[i]; for(j=0;j<MODEL_HID;j++) z[i]+=h[j]*MODEL_W2[j][i]*MODEL_S2; }
  mx=z[0]; for(i=1;i<MODEL_OUT;i++) if(z[i]>mx) mx=z[i];
  for(i=0;i<MODEL_OUT;i++){ prob[i]=(float)exp(z[i]-mx); s+=prob[i]; }
  for(i=0;i<MODEL_OUT;i++) prob[i]/=s;
}

/* ---- retrieval ---- */
static float qacc[RDIM];
static void build_query(const char *a, float wa, const char *b, float wb){
  int f[400], n, k;
  memset(qacc,0,sizeof qacc);
  if(a){ n=text_feats(a,f,400); for(k=0;k<n;k++) qacc[f[k]]=wa*idf[f[k]]; }
  if(b){ n=text_feats(b,f,400); for(k=0;k<n;k++) if(qacc[f[k]]<wb*idf[f[k]]) qacc[f[k]]=wb*idf[f[k]]; }
  { double s=0; int i; for(i=0;i<RDIM;i++) s+=qacc[i]*qacc[i]; s=sqrt(s); if(s>0) for(i=0;i<RDIM;i++) qacc[i]/=(float)s; }
}
static float sim_fact(int i){ float s=0; int k; for(k=0;k<fv[i].n;k++) s+=qacc[fv[i].idx[k]]*fv[i].w[k]; return s; }

/* bonus when a query term is the subject of the fact (one of its first 3 terms) */
static float head_bonus(int i){
  int k; float b=0;
  for(k=0;k<3;k++){ int h=fact_head[i][k]; if(h>=0 && qacc[h]>0){ b=0.25f; break; } }
  return b;
}
static int concept_mode=0, causal_q=0;
static void top3(const float *prob, int *best, float *bs){
  int i, k;
  for(k=0;k<3;k++){ best[k]=-1; bs[k]=-1; }
  for(i=0;i<KB_N;i++){
    float s=sim_fact(i)*(1.0f+0.4f*prob[KB_TOPIC[i]]);
    if(concept_mode && s>0){ s*=(1.0f+head_bonus(i))*(float)sqrt(fv[i].norm/12.0f);
      if(causal_q && (strstr(KB_FACT[i],"caus")||strstr(KB_FACT[i],"because")||strstr(KB_FACT[i],"occurs when")||strstr(KB_FACT[i],"due to")||strstr(KB_FACT[i]," when "))) s*=1.2f; }
    for(k=0;k<3;k++) if(s>bs[k]){ int m; for(m=2;m>k;m--){ bs[m]=bs[m-1]; best[m]=best[m-1]; } bs[k]=s; best[k]=i; break; }
  }
}

int nlp_concept(const char *q){
  float prob[KB_TOPICS], bs[3]; int best[3], i, t=0, vars[6], nv, shown=0;
  nlp_classify(q,prob);
  for(i=1;i<KB_TOPICS;i++) if(prob[i]>prob[t]) t=i;
  build_query(q,1.0f,0,0);
  concept_mode=1; causal_q=lower_has(q,"why")||lower_has(q,"cause")||lower_has(q,"reason");
  top3(prob,best,bs);
  concept_mode=0;
#ifdef AERO_DEBUG
  { int z; for(z=0;z<3;z++) if(best[z]>=0) out("  [dbg %.3f %.50s]\n",bs[z],KB_FACT[best[z]]); }
#endif
  out("Topic: %s (%d%%)\n",KB_TOPIC_NAME[t],(int)(prob[t]*100+0.5f));
  if(best[0]<0 || bs[0]<0.10f){
    out("I'm not confident I have this in my knowledge base. Try rephrasing with key terms (e.g. 'induced drag', 'Reynolds number').\n");
    return 0;
  }
  out("ANSWER: %s\n",KB_FACT[best[0]]);
  for(i=1;i<3;i++) if(best[i]>=0 && bs[i]>0.55f*bs[0]){ if(i==1) out("ALSO:\n"); out("- %s\n",KB_FACT[best[i]]); }
  nv=find_mentioned_vars(q,vars,6);
  for(i=0;i<nv && shown<4;i++){ int e;
    for(e=0;e<eq_count() && shown<4;e++) if(eq_has_var(e,vars[i]) && vars[i]!=V_P && vars[i]!=V_RHO && vars[i]!=V_V){
      if(!shown){ out("RELATED EQUATIONS:\n"); }
      out("  %s\n",eq_disp(e)); shown++; break; } }
  return 1;
}

/* ---- multiple choice ---- */
/* option text with direction words removed; returns # content tokens */
static int content_only(const char *opt, char *dst, int n){
  static char t[MAXTOK][TP_WLEN]; int m=tp_tokenize(opt,t,MAXTOK), i, c=0; dst[0]=0;
  for(i=0;i<m;i++) if(!tp_is_direction(t[i])){ if((int)(strlen(dst)+strlen(t[i])+2)<n){ strcat(dst,t[i]); strcat(dst," "); } c++; }
  return c;
}
static double disp_val(int var, double si, int english){
  static const double EF[D_NDIM]={1,515.379,47.880259,5.0/9,0.3048,0.3048,0.09290304,4.448222,14.5939,47.880259,0.09290304,1,1,1.355818,14.5939,14.5939};
  int d=VARS[var].dim;
  if(d==D_ANG) return si*57.29577951308;
  if(english) return si/EF[d];
  return si;
}
static double relerr(double a, double b){ double d=fabs(a-b), m=fabs(b)>1e-30?fabs(b):1e-30; return d/m; }

static int mcq_numeric(const char *q, char opts[][OPT_LEN], int nopt){
  static Problem p; double ov[MAXOPT]; int od[MAXOPT], oe, i, v, nok=0, bestopt=-1, bestvar=-1; double besterr=1e9;
  for(i=0;i<nopt;i++){ if(parse_value(opts[i],&ov[i],&od[i],&oe)) nok++; else od[i]=-1; }
  if(nok*2<nopt) return -1;
  prob_init(&p);
  if(parse_problem(q,&p)==0) return -1;
  solve_problem(&p,1);
  for(i=0;i<nopt;i++){
    if(od[i]<0) continue;
    for(v=0;v<NV;v++){
      double e; int k, istarget=0;
      if(!p.known[v] || p.known[v]==K_GIVEN) continue;
      for(k=0;k<p.ntargets;k++) if(p.targets[k]==v) istarget=1;
      if(p.ntargets && !istarget) continue;
      if(od[i]!=D_NONE && VARS[v].dim!=od[i]) continue;
      if(od[i]==D_NONE) e=fmin(relerr(ov[i],disp_val(v,p.val[v],0)),relerr(ov[i],disp_val(v,p.val[v],1)));
      else e=relerr(ov[i],p.val[v]);
      if(e<besterr){ besterr=e; bestopt=i; bestvar=v; }
    }
  }
  if(bestopt<0 || besterr>0.15) return -1;
  p.ntargets=1; p.targets[0]=bestvar;
  out("ANSWER: (%c) %s\n",'A'+bestopt,opts[bestopt]);
  out("Computed %s = %.4g (match within %.1f%%)\n",VARS[bestvar].sym,disp_val(bestvar,p.val[bestvar],p.english&&VARS[bestvar].dim!=D_ANG),besterr*100);
  print_solution(&p);
  return bestopt;
}

int nlp_mcq(const char *q, char opts[][OPT_LEN], int nopt){
  float prob[KB_TOPICS], sc[MAXOPT], mx, sum=0; int i, k, t=0, neg, pick=0, why[MAXOPT];
  int r=mcq_numeric(q,opts,nopt);
  if(r>=0) return r;
  nlp_classify(q,prob);
  for(i=1;i<KB_TOPICS;i++) if(prob[i]>prob[t]) t=i;
  neg = lower_has(q," not ")||lower_has(q,"except")||lower_has(q,"false")||lower_has(q,"incorrect")||
        lower_has(q,"least")||lower_has(q,"untrue")||lower_has(q,"isn't")||lower_has(q,"is not");
  /* question-relevant candidate facts */
  { int cand[8]; float qs[8]; int c;
    build_query(q,1.0f,0,0);
    for(c=0;c<8;c++){ cand[c]=-1; qs[c]=-1; }
    for(k=0;k<KB_N;k++){ float s=sim_fact(k)*(1.0f+0.4f*prob[KB_TOPIC[k]]); qsim[k]=s;
      for(c=0;c<8;c++) if(s>qs[c]){ int m; for(m=7;m>c;m--){ qs[m]=qs[m-1]; cand[m]=cand[m-1]; } qs[c]=s; cand[c]=k; break; } }
    for(i=0;i<nopt;i++){
      static char comb[OPT_LEN+600]; int pc, par, best[3], ost, bf=-1, bsg=1, opc=0; float bs[3], s=0, A=0, br=-1;
      static const float W[3]={1.0f,0.5f,0.25f};
      why[i]=-1;
      if(lower_has(opts[i],"all of the above")||lower_has(opts[i],"none of the above")||lower_has(opts[i],"both")){ sc[i]=-99; continue; }
      snprintf(comb,sizeof comb,"%s %s",q,opts[i]);
      par=tp_polarity(comb,&pc);
      if(neg && lower_has(q," not ")) par=-par;
      ost=is_static(opts[i]);
      { int dummy; tp_polarity(opts[i],&opc); (void)dummy; }
      /* A: option terms against question-relevant facts */
      { char co[OPT_LEN]; int nc=content_only(opts[i],co,OPT_LEN);
      if(nc) build_query(co,1.0f,0,0);
      for(c=0;c<8;c++) if(cand[c]>=0){
        int f=cand[c], sign=1; float os = nc ? sim_fact(f) : (fv[f].pcount>0 ? 0.3f : 0.0f);
        float r=qs[c]*((nc?0.1f:0.25f)+os);
        if(ost) sign = fv[f].stat?1:(fv[f].pcount>0?-1:1);
        else if(pc>0 && fv[f].pcount>0 && par!=fv[f].par) sign=-1;
        if(nc && !ost && opc==0 && !isdigit((unsigned char)co[0])){ int ts=than_side(KB_FACT[f],co); if(ts<0) sign=-sign; }
        if(r>br){ br=r; bf=f; bsg=sign; }
      } }
      A = bsg*br;
      /* B: combined query retrieval */
      { char co3[OPT_LEN]; static float ovl[KB_N]; int nc3=content_only(opts[i],co3,OPT_LEN), z;
        if(nc3){ build_query(co3,1.0f,0,0); for(z=0;z<KB_N;z++) ovl[z]=sim_fact(z); }
        else for(z=0;z<KB_N;z++) ovl[z]=1;
      build_query(q,0.4f,opts[i],1.0f);
      top3(prob,best,bs);
      for(k=0;k<3;k++) if(best[k]>=0){
        int f=best[k], sign=1;
        if(ovl[f]<=0) bs[k]*=0.3f;
        if(ost) sign = fv[f].stat?1:(fv[f].pcount>0?-1:1);
        else if(pc>0 && fv[f].pcount>0 && par!=fv[f].par) sign=-1;
        { float g = qs[0]>0 ? qsim[f]/qs[0] : 0; if(g>1) g=1;
          s+=W[k]*sign*bs[k]*g; }
      } }
      /* word-order bonus: question ends "...thrust equals", fact contains "thrust equals drag" */
      { static char tq[MAXTOK][TP_WLEN], to[32][TP_WLEN], tf[MAXTOK][TP_WLEN]; int nq=tp_tokenize(q,tq,MAXTOK);
        char co2[OPT_LEN]; int no; content_only(opts[i],co2,OPT_LEN); no=tp_tokenize(co2,to,32);
        if(nq>=2 && no>=1) for(c=0;c<3;c++) if(cand[c]>=0){
          int nf=tp_tokenize(KB_FACT[cand[c]],tf,MAXTOK), a;
          for(a=0;a+2<nf;a++) if(!strcmp(tf[a],tq[nq-2]) && !strcmp(tf[a+1],tq[nq-1]) &&
             (!strcmp(tf[a+2],to[0]) || (a+3<nf && !strcmp(tf[a+3],to[0])))){ A+=0.3f*qs[c]; c=3; break; }
        } }
      sc[i]=A+0.35f*s;
#ifdef AERO_DEBUG
      out("  [dbg %c A=%.3f B=%.3f par=%d pc=%d best=%d sg=%d: %.60s]\n",'A'+i,A,s,par,pc,bf,bsg,bf>=0?KB_FACT[bf]:"");
#endif
      if(bf>=0) why[i]= bsg>0 ? bf : -(bf+1);
      if(best[0]>=0 && bsg>0 && qsim[best[0]]>0.5f*qs[0]) why[i]=best[0];
    }
  }
  /* all / none of the above */
  for(i=0;i<nopt;i++) if(sc[i]==-99){
    float mn=1e9, mxo=-1e9; int j;
    for(j=0;j<nopt;j++) if(j!=i && sc[j]!=-99){ if(sc[j]<mn) mn=sc[j]; if(sc[j]>mxo) mxo=sc[j]; }
    if(lower_has(opts[i],"none")) sc[i]=0.12f-mxo;
    else sc[i]= mn>0.18f ? mxo+0.05f : mn-0.1f;
  }
  for(i=1;i<nopt;i++){ if(neg ? sc[i]<sc[pick] : sc[i]>sc[pick]) pick=i; }
  mx=-1e9; for(i=0;i<nopt;i++){ float v=neg?-sc[i]:sc[i]; if(v>mx) mx=v; }
  { float ex[MAXOPT]; for(i=0;i<nopt;i++){ ex[i]=(float)exp(10.0f*((neg?-sc[i]:sc[i])-mx)); sum+=ex[i]; }
    out("ANSWER: (%c) %s\n",'A'+pick,opts[pick]);
    out("Confidence: %d%%   Topic: %s\n",(int)(100*ex[pick]/sum+0.5f),KB_TOPIC_NAME[t]); }
  if(why[pick]>=0) out("WHY: %s\n",KB_FACT[why[pick]]);
  else if(why[pick]<0) out("WHY: this statement conflicts with: %s\n",KB_FACT[-why[pick]-1]);
  if(neg) out("(Question asks for the statement that is NOT true.)\n");
  return pick;
}

/* split "question A) x B) y" style text; returns # options (0 if none) */
static int split_pass(char *text, char opts[][OPT_LEN], int paren_only);
int split_options(char *text, char opts[][OPT_LEN]){
  int n=split_pass(text,opts,1);
  if(n<2) n=split_pass(text,opts,0);
  return n;
}
static int split_pass(char *text, char opts[][OPT_LEN], int paren_only){
  int n=0, i, L=(int)strlen(text), cut=-1;
  int pos[MAXOPT+1];
  char want='a';
  for(i=0;i<L && n<MAXOPT;i++){
    char c=(char)tolower((unsigned char)text[i]);
    if(c!=want) continue;
    if(i>0 && isalnum((unsigned char)text[i-1])) continue;
    if(i>0 && text[i-1]=='(' && text[i+1]==')'){ pos[n++]=i-1; want++; continue; }
    if((text[i+1]==')'||(!paren_only && (text[i+1]=='.'||text[i+1]==':'))) && (text[i+2]==' '||text[i+2]==0) &&
       (i==0||text[i-1]==' '||text[i-1]=='\n')){ pos[n++]=i; want++; }
  }
  if(n<2) return 0;
  pos[n]=L; cut=pos[0];
  for(i=0;i<n;i++){
    int s=pos[i], e=pos[i+1], k=0;
    while(s<e && text[s]!=')' && text[s]!='.' && text[s]!=':') s++;
    s++; while(s<e && text[s]==' ') s++;
    while(e>s && (text[e-1]==' '||text[e-1]=='\n')) e--;
    for(;s<e && k<OPT_LEN-1;s++) opts[i][k++]=text[s]=='\n'?' ':text[s];
    opts[i][k]=0;
  }
  text[cut]=0;
  return n;
}
