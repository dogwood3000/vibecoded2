#ifndef AEROAI_NLP_H
#define AEROAI_NLP_H
#define MAXOPT 6
#define OPT_LEN 256
void nlp_init(void);
void nlp_classify(const char *text, float *prob);
int  nlp_concept(const char *q);
int  nlp_mcq(const char *q, char opts[][OPT_LEN], int nopt);
int  split_options(char *text, char opts[][OPT_LEN]);
#endif
