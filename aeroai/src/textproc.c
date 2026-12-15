/* Tokenizer / stemmer / hashing. Must stay identical to tools/train.py */
#include <string.h>
#include <ctype.h>
#include "textproc.h"

static const char *STOP[] = {
 "a","an","the","of","to","in","is","are","be","for","on","at","by","with","as",
 "and","or","that","this","which","what","it","its","from","into","than","then",
 "their","there","these","those","does","do","can","how","why","when","where",
 "will","would","should","could","has","have","had","was","were","been","being",
 "if","so","such","any","all","each","also","only","about","following","statement",
 "true","correct","best","describes","called","one","s","t",0};

/* raw token -> replacement tokens (space separated) */
static const char *SYN[][2] = {
 {"speed","velocity"},{"airspeed","velocity"},{"ar","aspect ratio"},
 {"aoa","angle attack"},{"bl","boundary layer"},{"cl","lift coefficient"},
 {"cd","drag coefficient"},{"cdi","induced drag coefficient"},
 {"cp","pressure coefficient"},{"re","reynolds"},{"reynold","reynolds"},
 {"lifting","lift"},{"bigger","higher"},{"greater","higher"},{"larger","higher"},{"more","higher"},{"less","lower"},{"smaller","lower"},{"fewer","lower"},{"rises","increases"},
 {"raises","increases"},{"grows","increases"},{"reduces","decreases"},
 {"reduced","decreased"},{"lowers","decreases"},{"drops","decreases"},
 {"falls","decreases"},{"centre","center"},{"aerofoil","airfoil"},
 {"vortices","vortex"},{"wingtip","tip"},{"l","lift"},{"d","drag"},{"ld","lift drag"},{"convergent","area decreases"},{"converging","area decreases"},{"divergent","area increases"},{"diverging","area increases"},{0,0}};

int tp_is_stop(const char *w){ int i; for(i=0;STOP[i];i++) if(!strcmp(STOP[i],w)) return 1; return 0; }

static int ends(const char *w, int n, const char *suf){
  int k=(int)strlen(suf); return n>k && !strcmp(w+n-k,suf);
}

void tp_stem(char *w){
  int n=(int)strlen(w);
  if(isdigit((unsigned char)w[0]) && strchr(w,'.')){ /* 1.50 -> 1.5, 1.0 -> 1 */
    int k; for(k=0;w[k];k++) if(!isdigit((unsigned char)w[k]) && w[k]!='.') return;
    while(n>0 && w[n-1]=='0') w[--n]=0;
    if(n>0 && w[n-1]=='.') w[--n]=0;
    return;
  }
  if(n<=3) return;
  if(ends(w,n,"sses")){ w[n-2]=0; n-=2; }
  else if(ends(w,n,"ies") && n>4){ w[n-3]='y'; w[n-2]=0; n-=2; }
  else if(w[n-1]=='s' && w[n-2]!='s' && w[n-2]!='u' && w[n-2]!='i' && n>3){ w[n-1]=0; n--; }
  if(ends(w,n,"ing") && n>5){ w[n-3]=0; n-=3; }
  else if(ends(w,n,"edly") && n>6){ w[n-4]=0; n-=4; }
  else if(ends(w,n,"ed") && n>4){ w[n-2]=0; n-=2; }
  else if(ends(w,n,"ally") && n>6){ w[n-4]=0; n-=4; }
  else if(ends(w,n,"ly") && n>4){ w[n-2]=0; n-=2; }
  else if(ends(w,n,"ation") && n>6){ w[n-3]=0; n-=3; }
  else if(ends(w,n,"ity") && n>6){ w[n-3]=0; n-=3; }
  if(n>4 && w[n-1]=='e'){ w[n-1]=0; n--; }
}

unsigned long tp_hash(const char *s){
  unsigned long h=2166136261UL;
  while(*s){ h^=(unsigned char)*s++; h=(h*16777619UL)&0xFFFFFFFFUL; }
  return h;
}

static int push(char out[][TP_WLEN], int n, int max, const char *w){
  char tmp[TP_WLEN];
  if(n>=max) return n;
  strncpy(tmp,w,TP_WLEN-1); tmp[TP_WLEN-1]=0;
  if(tp_is_stop(tmp)) return n;
  tp_stem(tmp);
  if(!tmp[0]) return n;
  strcpy(out[n],tmp); return n+1;
}

int tp_tokenize(const char *s, char out[][TP_WLEN], int max){
  int n=0; char w[TP_WLEN]; int k=0;
  for(;;){
    int c=(unsigned char)*s;
    if(c && (isalnum(c) || (c=='.' && k>0 && isdigit((unsigned char)w[k-1]) && isdigit((unsigned char)s[1])))){ if(k<TP_WLEN-1) w[k++]=(char)tolower(c); }
    else{
      if(k){
        int i, done=0; w[k]=0;
        for(i=0;SYN[i][0];i++) if(!strcmp(SYN[i][0],w)){
          char buf[64]; char *p,*q; strcpy(buf,SYN[i][1]); p=buf;
          while(p){ q=strchr(p,' '); if(q)*q=0; n=push(out,n,max,p); p=q?q+1:0; }
          done=1; break;
        }
        if(!done) n=push(out,n,max,w);
        k=0;
      }
      if(!c) break;
    }
    s++;
  }
  return n;
}

/* Relation polarity of a sentence: sign of the first direction word, multiplied by the
   second only when the two are linked ("A decreases AS B increases", "Increasing A raises B").
   Negations flip the result. */
int tp_polarity(const char *s, int *count){
  static const char *POS[]={"increase","increases","increased","increasing","higher","more","larger",
    "greater","rise","rises","raise","raises","raising","raised","grow","grows","bigger","faster","thicker","stronger","steeper","divergent","diverging",0};
  static const char *NEG[]={"decrease","decreases","decreased","decreasing","lower","less","smaller",
    "reduce","reduces","reduced","reducing","drop","drops","fall","falls","shrink","shrinks","fewer","slower",
    "thinner","weaker","shallower","inversely","lowering","lowered","decline","declines","convergent","converging","contracting",0};
  static const char *NOT[]={"not","no","never","cannot","doesn","isn","aren","don","won",0};
  static const char *LINK[]={"as","with","when","if","while","whenever","where",0};
  static const char *LEAD[]={"increasing","decreasing","raising","lowering","reducing","higher","lower","more",
    "less","larger","smaller","greater","convergent","converging","divergent","diverging","contracting",0};
  int par=1, c=0, nd=0, d1=0, d2=0, lead=0, link=0, nneg=0; char w[TP_WLEN]; int k=0;
  for(;;){
    int ch=(unsigned char)*s;
    if(ch && isalnum(ch)){ if(k<TP_WLEN-1) w[k++]=(char)tolower(ch); }
    else{
      if(k){ int i, sg=0; w[k]=0;
        for(i=0;POS[i];i++) if(!strcmp(POS[i],w)){ sg=1; break; }
        if(!sg) for(i=0;NEG[i];i++) if(!strcmp(NEG[i],w)){ sg=-1; break; }
        for(i=0;NOT[i];i++) if(!strcmp(NOT[i],w)) nneg++;
        if(nd<2) for(i=0;LINK[i];i++) if(!strcmp(LINK[i],w)) link=1;
        if(sg){ c++;
          if(nd<2) for(i=0;LEAD[i];i++) if(!strcmp(LEAD[i],w)) lead=1;
          if(nd==0) d1=sg; else if(nd==1) d2=sg;
          nd++; }
        k=0; }
      if(!ch) break;
    }
    s++;
  }
  if(nd>=1) par=d1;
  if(nd>=2 && (link||lead)) par=d1*d2;
  if(nneg&1) par=-par;
  if(count) *count=c+nneg;
  return par;
}

int tp_features(char toks[][TP_WLEN], int n, int *feat, int maxf, int dim){
  int i, m=0; char bg[2*TP_WLEN+2];
  for(i=0;i<n && m<maxf;i++) feat[m++]=(int)(tp_hash(toks[i])%(unsigned long)dim);
  for(i=0;i+1<n && m<maxf;i++){
    strcpy(bg,toks[i]); strcat(bg,"_"); strcat(bg,toks[i+1]);
    feat[m++]=(int)(tp_hash(bg)%(unsigned long)dim);
  }
  return m;
}

int tp_is_direction(const char *w){
  static const char *D[]={"increas","decreas","higher","lower","reduc","rais","rise","drop","fall","grow",
    "shrink","faster","slower","thicker","thinner","stronger","weaker","it","becom","become","get",0};
  int k; for(k=0;D[k];k++) if(!strcmp(D[k],w)) return 1; return 0;
}
