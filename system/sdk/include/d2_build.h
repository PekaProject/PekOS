#ifndef D2_BUILD_H
#define D2_BUILD_H
#include <d2_os.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

typedef struct {
    char output[256],message[208];
    int line; /* One-based, or zero without a source location. */
} d2_build;

static inline const char *d2_compiler(const char *path) {
    const char *s=strrchr(path,'.');
    if (!s) return NULL;
    if (!strcasecmp(s,".c")) return "cc";
    if (!strcasecmp(s,".lua")) return "lua";
    if (!strcasecmp(s,".asm")) return "asm";
    return NULL;
}

static inline int d2_source(const char *path) { return d2_compiler(path)!=NULL; }

/* Parse "file(line): message" without modifying the build log. */
static inline int d2_build_line(const char *text,char path[256],const char **message) {
    const char *end=strstr(text,"):");
    if (!end) return 0;
    const char *p=end;
    while (p>text && p[-1]>='0' && p[-1]<='9') p--;
    if (p==end || p<=text+1 || p[-1]!='(' || p-text>256) return 0;
    int line=strtol(p,NULL,10);
    if (line<=0) return 0;
    end+=2;
    while (*end==' ' || *end=='\t') end++;
    if (!strncmp(end,"warning:",8)) return 0;
    int n=p-text-1;
    for (int i=0;i<n;i++) path[i]=text[i]=='\\'?'/':text[i];
    path[n]=0;
    *message=end;
    return line;
}

static inline void d2_build_message(char *out,unsigned size,const char *s) {
    const char *name=strstr(s,"' undeclared"),*token=strstr(s,"' expected");
    const char *either=strstr(s,"' or `");
    int quoted=*s=='`' || *s=='\'';
    if (quoted && name && name!=s) snprintf(out,size,"Не объявлено имя %.*s",(int)(name-s-1),s+1);
    else if (quoted && token && either && either>s && either+6<token)
        snprintf(out,size,"Ожидалось %.*s или %.*s",(int)(either-s-1),s+1,(int)(token-either-6),either+6);
    else if (quoted && token && token!=s) snprintf(out,size,"Пропущен знак %.*s",(int)(token-s-1),s+1);
    else if (!strcmp(s,"unexpected token") || strstr(s,"unexpected symbol"))
        snprintf(out,size,"Неожиданный символ");
    else if (!strcmp(s,"ident expected")) snprintf(out,size,"Ожидалось имя");
    else if (!strcmp(s,"statement expected")) snprintf(out,size,"Ожидался оператор");
    else snprintf(out,size,"%s",s);
}

int build_file(const char *path,d2_build *report,void (*log)(const char *));
int build_project(const char *path,const char *target,d2_build *report,void (*log)(const char *));
#endif
