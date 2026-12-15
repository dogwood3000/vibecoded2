#include <stdio.h>
#include "../src/textproc.h"
static void pr(const char*s){ char t[200][TP_WLEN]; int f[400]; int n=tp_tokenize(s,t,200);
 int m=tp_features(t,n,f,400,1024),i; printf("["); for(i=0;i<m;i++) printf("%s%d",i?", ":"",f[i]); printf("]\n"); }
int main(){ pr("Induced drag decreases as the aspect ratio increases; what's the stall speed?");
 pr("Dynamically similar flows: e = 1.0, Re 5.20e5, convergent duct 0.30"); return 0; }
