#ifndef AEROAI_TEXTPROC_H
#define AEROAI_TEXTPROC_H
#define TP_WLEN 24
int tp_tokenize(const char *s, char out[][TP_WLEN], int max);
void tp_stem(char *w);
int tp_is_stop(const char *w);
unsigned long tp_hash(const char *s);
int tp_polarity(const char *s, int *count);
int tp_features(char toks[][TP_WLEN], int n, int *feat, int maxf, int dim);
int tp_is_direction(const char *stemmed);
#endif
