/* I/O layer: nspireio console on the calculator (Ndless), stdio on a PC. */
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include "platform.h"

#ifdef _TINSPIRE
#include <os.h>
#include <nspireio/nspireio.h>
static nio_console con;
#define COLS 52
#define PAGE 27
#else
#include <unistd.h>
#define COLS 78
#define PAGE 0
#endif

static int col=0, lines=0;
static FILE *mirror=0;
void out_mirror(void *fp){ mirror=(FILE*)fp; }

static void raw_puts(const char *s){
#ifdef _TINSPIRE
  nio_fputs(s,&con);
#else
  fputs(s,stdout);
#endif
  if(mirror) fputs(s,mirror);
}

void wait_any_key(void){
#ifdef _TINSPIRE
  wait_no_key_pressed(); wait_key_pressed(); wait_no_key_pressed();
#endif
}

void out_reset_pager(void){ lines=0; }

static void newline(void){
  raw_puts("\n"); col=0; lines++;
  if(PAGE && lines>=PAGE){
    raw_puts("-- more: press a key --");
    wait_any_key();
    raw_puts("\n"); lines=0;
  }
}

/* word wrap at COLS; continuation lines indented 3 */
void out(const char *fmt, ...){
  char buf[1024]; const char *s; va_list ap;
  va_start(ap,fmt); vsnprintf(buf,sizeof buf,fmt,ap); va_end(ap);
  s=buf;
  while(*s){
    if(*s=='\n'){ newline(); s++; continue; }
    if(*s==' '){
      if(col>=COLS){ newline(); raw_puts("   "); col=3; s++; continue; }
      raw_puts(" "); col++; s++; continue;
    }
    { /* word */
      int len=0; char w[128];
      while(s[len] && s[len]!=' ' && s[len]!='\n' && len<120) len++;
      if(col+len>COLS && col>3){ newline(); raw_puts("   "); col=3; }
      while(len>COLS-col){ int k=COLS-col; memcpy(w,s,k); w[k]=0; raw_puts(w); s+=k; len-=k; newline(); raw_puts("   "); col=3; }
      memcpy(w,s,len); w[len]=0; raw_puts(w); col+=len; s+=len;
    }
  }
}

int in_line(const char *prompt, char *buf, int n){
  int k;
  out("%s",prompt);
  lines=0;
#ifdef _TINSPIRE
  if(!nio_fgets(buf,n,&con)) return 0;
#else
  fflush(stdout);
  if(!fgets(buf,n,stdin)) return 0;
#endif
  if(mirror){ fputs(buf,mirror); }
  k=(int)strlen(buf);
  while(k>0 && (buf[k-1]=='\n'||buf[k-1]=='\r')) buf[--k]=0;
#ifndef _TINSPIRE
  if(!isatty(0)){ fputs(buf,stdout); fputs("\n",stdout); }   /* echo piped input */
#endif
  col=0;
  return 1;
}

void plat_init(void){
#ifdef _TINSPIRE
  nio_init(&con, NIO_MAX_COLS, NIO_MAX_ROWS, 0, 0, NIO_COLOR_WHITE, NIO_COLOR_BLACK, TRUE);
  nio_set_default(&con);
  nio_clear(&con);
#endif
}

void plat_end(void){
#ifdef _TINSPIRE
  nio_free(&con);
#endif
}
