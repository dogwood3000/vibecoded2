/* AeroAI - offline low-speed aerodynamics assistant for TI-Nspire CX II (Ndless) */
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "platform.h"
#include "solver.h"
#include "parse.h"
#include "nlp.h"

#define QLEN 1536
static char q[QLEN];
static char opts[MAXOPT][OPT_LEN];
static Problem prob;

static int count_digits(const char *s){ int n=0; while(*s){ if(isdigit((unsigned char)*s)) n++; s++; } return n; }

/* Answer anything: MCQ (inline options), calculation, or concept */
static void answer(char *text, int nopt){
  out_reset_pager();
  if(nopt<=0) nopt=split_options(text,opts);
  if(nopt>=2){ nlp_mcq(text,opts,nopt); return; }
  if(count_digits(text)>0){
    int ng; prob_init(&prob);
    ng=parse_problem(text,&prob);
    if(ng>0 && prob.ntargets==0){
      static char t[160], tmp[QLEN+200];
      if(in_line("Find what? (e.g. lift, CL, V): ",t,sizeof t) && t[0]){
        snprintf(tmp,sizeof tmp,"%s. Find %s",text,t);
        prob_init(&prob); ng=parse_problem(tmp,&prob);
      }
    }
    if(ng>0 && prob.ntargets>0){ solve_problem(&prob,1); print_solution(&prob); return; }
  }
  nlp_concept(text);
}

static void mode_ask(void){
  out("ASK: type a question or problem. Options may be inline: '... A) x B) y'. Empty line = back.\n");
  for(;;){
    if(!in_line("\n> ",q,QLEN) || !q[0]) return;
    answer(q,0);
  }
}

static void mode_mcq(void){
  int n;
  out("MULTIPLE CHOICE. Empty line = back.\n");
  for(;;){
    if(!in_line("\nQuestion: ",q,QLEN) || !q[0]) return;
    for(n=0;n<MAXOPT;n++){
      char pr[24]; snprintf(pr,sizeof pr,"Option %c (blank=done): ",'A'+n);
      if(!in_line(pr,opts[n],OPT_LEN) || !opts[n][0]) break;
    }
    if(n<2){ out("Need at least 2 options.\n"); continue; }
    answer(q,n);
  }
}

static void mode_guided(void){
  static char line[256], all[QLEN];
  int i;
  out("GUIDED SOLVER. Enter knowns as  sym=value unit  (comma separated, several lines OK). Type ? for symbols, blank line when done.\n");
  all[0]=0;
  for(;;){
    if(!in_line("knowns> ",line,sizeof line)) return;
    if(!line[0]) break;
    if(!strcmp(line,"?")){ for(i=0;i<NV;i++) out("%s=%s [%s]%s",VARS[i].sym,VARS[i].name,dim_si_unit(VARS[i].dim),(i%2)?"\n":"; "); out("\n"); continue; }
    if(strlen(all)+strlen(line)+3<QLEN){ strcat(all,line); strcat(all,", "); }
  }
  if(!all[0]) return;
  if(!in_line("find (symbols)> ",line,sizeof line) || !line[0]) return;
  if(strlen(all)+strlen(line)+8<QLEN){ strcat(all," find "); strcat(all,line); }
  out_reset_pager();
  prob_init(&prob);
  parse_problem(all,&prob);
  solve_problem(&prob,1);
  print_solution(&prob);
  wait_any_key();
}

/* batch file: problems separated by blank lines; option lines start with A) B) ... */
static void run_file(const char *in, const char *outp){
  FILE *f=fopen(in,"r"), *fo=0; char line[512]; int len=0, nq=0;
  if(!f){ out("Cannot open %s\n",in); return; }
  if(outp){ fo=fopen(outp,"w"); out_mirror(fo); }
  q[0]=0;
  for(;;){
    char *r=fgets(line,sizeof line,f);
    int blank = !r || strspn(line," \t\r\n")==strlen(line);
    if(r && !blank){
      int k=(int)strlen(line); while(k && (line[k-1]=='\n'||line[k-1]=='\r')) line[--k]=0;
      if(len+k+2<QLEN){ if(len){ q[len++]='\n'; } memcpy(q+len,line,k); len+=k; q[len]=0; }
    }
    if(blank && len){
      nq++; out("\n==== Q%d ====\n%s\n----\n",nq,q);
      answer(q,0);
      len=0; q[0]=0;
    }
    if(!r) break;
  }
  fclose(f);
  if(fo){ out_mirror(0); fclose(fo); out("\nAnswers saved to %s\n",outp); }
}

static void help(void){
  out("AeroAI answers low-speed aerodynamics questions fully offline.\n"
      "- Calculations: describe the problem in words, e.g. 'A wing with S=16 m^2 and AR=8 flies at 60 m/s at sea level, CL=0.5, e=0.9. Find lift and induced drag.' Units: SI or English (ft, slug, lb, mph, knots, deg).\n"
      "- Theory MCQ: 'Which reduces induced drag? A) lower AR B) higher AR C) more camber'\n"
      "- Concepts: 'why does a wing stall?'\n"
      "- Assumptions (sea level, e=1, a0=2pi, symmetric airfoil) are only used when needed and are always listed.\n"
      "- Batch: put questions in /documents/aeroai/questions.txt.tns (blank line between problems); answers go to answers.txt.tns.\n");
}

int main(int argc, char **argv){
  char ch[16];
  plat_init();
  nlp_init();
#ifndef _TINSPIRE
  if(argc>1){ run_file(argv[1], argc>2?argv[2]:0); plat_end(); return 0; }
#else
  (void)argc; (void)argv;
#endif
  out("AeroAI v1.0 - low-speed aerodynamics (offline)\n");
  for(;;){
    out("\n1 Ask / solve   2 Multiple choice\n3 Guided solver 4 Equation list\n5 Batch file    6 Help    0 Quit\n");
    if(!in_line("choice: ",ch,sizeof ch)) break;
    if(ch[0]=='0'||ch[0]=='q') break;
    out_reset_pager();
    switch(ch[0]){
      case '1': mode_ask(); break;
      case '2': mode_mcq(); break;
      case '3': mode_guided(); break;
      case '4': print_equations(); break;
      case '5':
#ifdef _TINSPIRE
        run_file("/documents/aeroai/questions.txt.tns","/documents/aeroai/answers.txt.tns");
#else
        { char path[256]; if(in_line("file: ",path,sizeof path)) run_file(path,0); }
#endif
        break;
      case '6': help(); break;
    }
  }
  plat_end();
  return 0;
}
