#ifndef AEROAI_PLATFORM_H
#define AEROAI_PLATFORM_H
void plat_init(void);
void plat_end(void);
void out(const char *fmt, ...);          /* word-wrapped, paged output */
int  in_line(const char *prompt, char *buf, int n);  /* 0 on EOF */
void out_reset_pager(void);
void wait_any_key(void);
/* optional file output mirror (batch mode) */
void out_mirror(void *fp);
#endif
