#include "system.h"
#include <d2_build.h>

static void diagnostic(d2_build *r,const char *path,const char *msg) {
    if (!*msg || r->line || strstr(msg,"warning:")) return;
    if (!*r->message) snprintf(r->message,sizeof(r->message),"%s",msg);
    char name[LINE];
    const char *reason;
    int line=d2_build_line(msg,name,&reason);
    if (!line || strcasecmp(path,name)) return;
    d2_build_message(r->message,sizeof(r->message),reason);
    r->line=line;
}

int build_project(const char *name,const char *target,d2_build *r,void (*log)(const char *)) {
    memset(r,0,sizeof(*r));
    char path[LINE],args[LINE],line[2*LINE];
    const char *suffix=strrchr(name,'.');
    int make=!strcasecmp(name,"Makefile") || (suffix && !strcasecmp(suffix,".mk"));
    const char *command=make?"make":d2_compiler(name);
    if (!command || strchr(name,'"')) return FS_INVALID;
    if (strlen(name)>=LINE-2) return FS_LONG;
    strcpy(path,name);
    for (char *s=path;*s;s++) if (*s=='\\') *s='/';
    char tool[64];
    snprintf(tool,sizeof(tool),"C:/apps/dev/bin/%s.d2",command);
    if (make) {
        if (!*target || *target=='-' || strchr(target,'"') || strchr(target,'=') ||
            strchr(target,'\n') || strchr(target,'\r')) return FS_INVALID;
        if (snprintf(args,LINE,"-f \"%s\" \"%s\"",path,target)>=LINE) return FS_LONG;
        strcpy(r->output,target);
    } else {
        strcpy(r->output,path);
        strcpy(strrchr(r->output,'.'),".d2");
        const char *flags=*target && strcmp(command,"lua")?" --symbols":"";
        if (snprintf(args,LINE,"\"%s\" -o \"%s\"%s",path,r->output,flags)>=LINE) return FS_LONG;
    }
    snprintf(line,sizeof(line),"%s %s\n",command,args);
    log(line);
    char *buf=malloc(D2_CALL_MAX+1);
    if (!buf) return -12;
    int n=d2_run(tool,args,D2_STREAM,buf,D2_CALL_MAX),pos=0;
    if (n==FS_MISSING) strcpy(r->message,"Установите Peka Dev");
    while (n>0) {
        buf[n]=0;
        log(buf);
        for (int i=0;i<n;i++) {
            if (buf[i]=='\n') {
                line[pos]=0;
                diagnostic(r,path,line);
                pos=0;
            } else if (buf[i]!='\r' && pos<(int)sizeof(line)-1) line[pos++]=buf[i];
        }
        n=d2_request(D2_ANSWER,0,0,0,buf,0,D2_CALL_MAX);
    }
    if (pos) {
        line[pos]=0;
        diagnostic(r,path,line);
    }
    if (n==D2_ENDED) memcpy(&n,buf,sizeof(n));
    free(buf);
    if (!n) {
        r->line=0;
        snprintf(r->message,sizeof(r->message),"Собрано   %s",r->output);
    } else if (!*r->message) strcpy(r->message,n<0?problem(n):"Ошибка сборки");
    return n;
}

int build_file(const char *name,d2_build *r,void (*log)(const char *)) {
    return build_project(name,"",r,log);
}
