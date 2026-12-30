#include "code.h"

enum { HITS=64, DIAGNOSTICS=32, LOG_LINES=384, BACK_LINKS=16 };
typedef struct {
    char path[LINE];
    int line,column,bytes;
} Location;
typedef struct {
    Location at;
    int display_column;
    char text[120];
} Item;
static Item errors[DIAGNOSTICS],matches[HITS];
static Location history[BACK_LINKS],definition;
static char query[LINE],needle[LINE],summary[120];
static int depth,rank,found,failed,lines,top[4],grip,visible,selected[4];
static desk_scroll bar;
static desk_build_result build;
static char failed_target[LINE];
static char *output[LOG_LINES];
int panel,panel_y;

static void remember(void) {
    if (!*file) return;
    if (depth==BACK_LINKS) {
        depth--;
        memmove(history,history+1,depth*sizeof(Location));
    }
    Location *place=history+depth++;
    strcpy(place->path,file);
    place->line=doc.number+1;
    place->column=doc.caret-doc.first[doc.number];
    place->bytes=0;
}

static int go(Location *place) {
    if (!open_file(place->path)) return 0;
    show_line(place->line,place->column,place->bytes);
    return 1;
}

void definition_back(void) {
    if (!depth) { status="Нет предыдущего перехода"; return; }
    if (go(history+depth-1)) depth--;
}

static int previous(const char *text,int before,const char *word) {
    while (before && isspace((unsigned char)text[before-1])) before--;
    int p=before-strlen(word);
    return p>=0 && (!p || !ident(text[p-1])) && !memcmp(text+p,word,before-p);
}

static int control(const char *word) {
    return !strcmp(word,"if") || !strcmp(word,"while") || !strcmp(word,"for") ||
           !strcmp(word,"switch") || !strcmp(word,"sizeof") || !strcmp(word,"return");
}

static const char *spaces(const char *p) {
    while (isspace((unsigned char)*p)) p++;
    return p;
}

/* Prefer the function body over its prototype. */
static int declaration(const char *text,int pos,int len,int lua) {
    const char *after=spaces(text+pos+len);
    if (lua) {
        if (previous(text,pos,"function")) return 5;
        if (*after=='=' && !strncmp(spaces(after+1),"function",8)) return 5;
        return previous(text,pos,"local")?3:0;
    }
    if (previous(text,pos,"define")) return 5;
    int i=pos;
    while (i && (isspace((unsigned char)text[i-1]) || text[i-1]=='*')) i--;
    if (!i || !ident(text[i-1]) || previous(text,i,"return") || previous(text,i,"case")) return 0;
    if (*after=='(') {
        int count=1;
        for (after++;*after && count;after++) {
            if (*after=='(') count++;
            if (*after==')') count--;
        }
        after=spaces(after);
        if (*after=='{') return 5;
        if (*after==';') return 2;
    } else if (strchr(";=,)[",*after)) return 3;
    return 0;
}

void current_function(char *name) {
    *name=0;
    if (file_kind(file)!=KIND_C) return;
    int level=0;
    for (int i=0;i<doc.len && i<doc.first[doc.number+1];) {
        if (literal(colors[i])) { i++; continue; }
        if (doc.text[i]=='{') level++;
        if (doc.text[i]=='}' && level>0) level--;
        if (level || !ident(doc.text[i])) { i++; continue; }
        int start=i++;
        while (ident(doc.text[i])) i++;
        if (i-start>=LINE || *spaces(doc.text+i)!='(') continue;
        if (declaration(doc.text,start,i-start,0)==5) {
            memcpy(name,doc.text+start,i-start);
            name[i-start]=0;
        }
    }
}

static unsigned char *syntax;
static int locate(const char *path,const char *text,int n) {
    int kind=file_kind(path);
    if (kind==KIND_ASM) {
        if (!assembly_definition(text,needle,&definition.line,&definition.column)) return 0;
        strcpy(definition.path,path);
        definition.bytes=strlen(needle);
        rank=5;
        return 1;
    }
    if (kind!=KIND_C && kind!=KIND_LUA) return 0;
    int size=strlen(needle),line=1,first=0;
    const char *p=strstr(text,needle);
    if (!p) return 0;
    highlight(text,syntax,kind);
    int scanned=0;
    for (;p;p=strstr(p+size,needle)) {
        int at=p-text;
        if ((at && ident(p[-1])) || ident(p[size]) || literal(syntax[at])) continue;
        int score=declaration(text,at,size,kind==KIND_LUA);
        if (score<=rank) continue;
        rank=score;
        while (scanned<at) if (text[scanned++]=='\n') { line++; first=scanned; }
        strcpy(definition.path,path);
        definition.line=line;
        definition.column=at-first;
        definition.bytes=size;
        if (rank==5) return 1;
    }
    (void)n;
    return 0;
}

int find_definition(const char *word) {
    if (!*word || strlen(word)>=LINE || (file_kind(file)!=KIND_ASM && control(word))) return 0;
    strcpy(needle,word);
    syntax=malloc(D2_CALL_MAX+1);
    if (!syntax) { status="Мало памяти"; return 0; }
    rank=0;
    if (!*file || !locate(file,doc.text,doc.len)) project_scan(locate);
    free(syntax);
    if (!rank) {
        if (!sdk_location(word,definition.path,&definition.line)) return 0;
        definition.column=definition.bytes=0;
    }
    remember();
    return go(&definition);
}

static void result_text(Item *item,const char *s,int size) {
    while (size && (*s==' ' || *s=='\t')) { s++; size--; }
    size=min(size,(int)sizeof(item->text)-1);
    while (size && (s[size]&192)==128) size--;
    memcpy(item->text,s,size);
    item->text[size]=0;
    for (char *p=item->text;*p;p++) if (*p=='\r' || *p=='\t') *p=' ';
}

static int search_file(const char *path,const char *text,int n) {
    int size=strlen(query),line=1,first=0,scanned=0;
    const char *p=text;
    while ((p=strstr(p,query))) {
        int at=p-text;
        while (scanned<at) if (text[scanned++]=='\n') { line++; first=scanned; }
        Item *item=matches+found++;
        strcpy(item->at.path,path);
        item->at.line=line;
        item->at.column=at-first;
        item->at.bytes=size;
        const char *end=strchr(p,'\n');
        result_text(item,text+first,(end?end-text:n)-first);
        if (found==HITS) return 1;
        p+=size;
    }
    return 0;
}

void project_search(int jump) {
    int a=start(),b=end();
    if (jump && a==b) {
        while (a && ident(doc.text[a-1])) a--;
        while (ident(doc.text[b])) b++;
    }
    char text[LINE]={0};
    if (b>a && b-a<LINE && !memchr(doc.text+a,'\n',b-a)) memcpy(text,doc.text+a,b-a);
    if (jump) {
        int line,column;
        if (file_kind(file)==KIND_ASM && *text && assembly_label(text,&line,&column)) {
            remember();
            show_line(line,column,strlen(text));
            return;
        }
        if (!find_definition(text)) status="Определение не найдено";
        return;
    }
    if (desk_ask(DESK_PROMPT,"Найти в проекте",*text?text:query,text)!=1 || !*text) return;
    strcpy(query,text);
    found=top[MATCHES]=0;
    selected[MATCHES]=-1;
    int rc=project_scan(search_file);
    set_status(rc>0?"Первые %d совпадения":rc<0?"Найдено %d, часть файлов пропущена":"Найдено %d",found);
    panel=MATCHES;
}

/* CC and ASM print a caret with one space per source byte. */
static void error_span(Location *at,const char *source) {
    at->column=at->bytes=0;
    const char *end=source?strchr(source,'\n'):NULL;
    if (!end) return;
    const char *p=end+1;
    while (*p==' ' || *p=='\t') p++;
    if (*p!='^' || p-end-1>end-source) return;
    int n=1;
    while (p[n]=='~') n++;
    if (p[n] && p[n]!='\n' && p[n]!='\r') return;
    at->column=p-end-1;
    at->bytes=n;
}

static void diagnostic(const char *dir,const char *s,const char *source) {
    if (failed==DIAGNOSTICS) return;
    char path[LINE];
    const char *reason;
    int line=d2_build_line(s,path,&reason);
    if (!line) return;
    const char *name=path;
    while (!strncmp(name,"./",2)) name+=2;
    Item *item=errors+failed;
    if (!*name || !join(item->at.path,dir,name)) return;
    item->at.line=line;
    error_span(&item->at,source);
    if (item->at.bytes) item->display_column=doc_columns(&doc,source,item->at.column)+1;
    char message[LINE];
    d2_build_message(message,sizeof(message),reason);
    result_text(item,message,strlen(message));
    for (int i=0;i<failed;i++) {
        Item *other=errors+i;
        if (other->at.line==line && other->at.column==item->at.column &&
            !strcasecmp(other->at.path,item->at.path) && !strcmp(other->text,item->text)) return;
    }
    failed++;
}

int build_failed(const char *target) {
    return *failed_target && !strcasecmp(target,failed_target);
}

void project_build(int run) {
    if (!*file && (doc.dirty || !*recipe)) {
        if (!save(0)) return;
        project_sync(1);
    }
    if (!*recipe) project_sync(0);
    if (!save_all(1)) return;
    if (*recipe && in_project(file)) project_sync(1);
    if (*recipe && !*goal) project_target();
    if (*recipe && !*goal) return;
    if (!*recipe && !d2_source(file)) { alert("Откройте C, Lua, ASM или Makefile"); return; }
    if (*recipe && run && file_kind(goal)!=KIND_D2) {
        alert("Для запуска выберите цель с расширением .d2");
        return;
    }
    desk_question q={.magic=DESK_QUESTION,.kind=run?DESK_RUN:DESK_BUILD,.title="Код"};
    strcpy(q.initial,*recipe?recipe:file);
    strcpy(q.second,*recipe?goal:pek_leaf(file));
    char dir[LINE];
    folder_of(dir,q.initial);
    memset(&build,0,sizeof(build));
    failed=lines=error_line=0;
    selected[OUTPUT]=selected[ERRORS]=-1;
    top[OUTPUT]=top[ERRORS]=0;
    *binary=0;
    int ok=desk_exchange(&q,&build,sizeof(build));
    build.log[sizeof(build.log)-1]=0;
    char *s=build.log;
    while (*s) {
        char *next=strchr(s,'\n');
        if (next) *next=0;
        int n=strlen(s);
        if (n && s[n-1]=='\r') s[--n]=0;
        if (n) {
            diagnostic(dir,spaces(s),next?next+1:NULL);
            if (lines==LOG_LINES-1) {
                lines--;
                memmove(output,output+1,lines*sizeof(char *));
            }
            output[lines++]=s;
        }
        if (!next) break;
        s=next+1;
    }
    char *end;
    int line=strtol(build.result.text,&end,10);
    const char *message=spaces(end);
    if (!*message) message=ok<0?problem(ok):"Не удалось выполнить сборку";
    trim_label(summary,sizeof(summary),message,100);
    if (file_kind(build.result.second)==KIND_D2) {
        char target[LINE];
        if (join(target,dir,build.result.second)) {
            if (ok==1) strcpy(binary,target);
            if (ok!=1 && (failed || !run)) strcpy(failed_target,target);
            else if (build_failed(target)) *failed_target=0;
        }
    }
    if (failed && !line) snprintf(summary,sizeof(summary),"Ошибок  %d",failed);
    if (!lines || strcmp(output[lines-1],summary)) output[lines++]=summary;
    if (in_project(file) || !*file) project_sync(1);
    panel=ok!=1 && failed?ERRORS:OUTPUT;
    top[OUTPUT]=max(0,lines-max(1,min(9,(height-102)/51)));
    if (panel==ERRORS && go(&errors[0].at)) {
        selected[ERRORS]=0;
        error_line=errors[0].at.line;
    }
    status=summary;
}

void toggle_panel(int which) {
    if (which==ASSEMBLY) inspect_build();
    else panel=panel==which?0:which;
}

static int total(void) { return panel==OUTPUT?lines:panel==ERRORS?failed:found; }

void panel_draw(desk_view *v) {
    visible=max(1,min(9,(height-102)/51));
    panel_y=height-21-(panel?visible*17+6:0);
    int x=side,w=width-x;
    char text[120],tab[32];
    tool(v,BOTTOM+OUTPUT,x,panel_y,57,"Вывод",panel==OUTPUT);
    snprintf(tab,sizeof(tab),"Ошибки %d",failed);
    tool(v,BOTTOM+ERRORS,x+57,panel_y,80,tab,panel==ERRORS);
    snprintf(tab,sizeof(tab),"Поиск %d",found);
    tool(v,BOTTOM+MATCHES,x+137,panel_y,71,tab,panel==MATCHES);
    tool(v,BOTTOM+ASSEMBLY,x+208,panel_y,53,"D2IR",0);
    if (w>350) {
        snprintf(text,sizeof(text),"%d, %d",doc.number+1,doc.column+1);
        label(v,0,width-86,panel_y+3,84,text,DESK_SLATE);
    }
    if (!panel) return;
    int y=panel_y+21,n=total();
    desk_rect(v,x,y,w,height-y,DESK_PAPER);
    top[panel]=max(0,min(top[panel],n-visible));
    if (!n) label(v,0,x+6,y+3,w-12,panel==OUTPUT?"F7   Собрать":panel==ERRORS?"Нет ошибок":"Нет совпадений",DESK_SLATE);
    for (int i=0;i<visible && top[panel]+i<n;i++) {
        int row=top[panel]+i;
        const char *src;
        char line[LINE];
        if (panel==OUTPUT) src=output[row];
        else {
            Item *item=(panel==ERRORS?errors:matches)+row;
            const char *name=item->at.path;
            if (in_project(name)) {
                name+=strlen(root);
                if (*name=='/') name++;
            }
            if (panel==ERRORS && item->at.bytes)
                snprintf(line,sizeof(line),"%s(%d,%d)  %s",name,item->at.line,item->display_column,item->text);
            else snprintf(line,sizeof(line),"%s(%d)  %s",name,item->at.line,item->text);
            src=line;
        }
        trim_label(text,sizeof(text),src,(w-20)/8);
        int color=panel==ERRORS?DESK_RED:panel==OUTPUT?DESK_SLATE:DESK_INK;
        if (row==selected[panel]) color=DESK_TEAL;
        label(v,RESULT+i,x+6,y+3+i*17,w-17,text,color);
    }
    bar=desk_track(width-9,y+2,height-y-4,n,visible,top[panel]);
    draw_bar(v,&bar);
}

int panel_input(desk_event *e) {
    if (panel && drag_bar(&bar,e,&grip,top+panel)) return 1;
    if (panel && e->kind==DESK_WHEEL && e->y>=panel_y && e->x>=side) {
        top[panel]=max(0,min(total()-visible,top[panel]-3*e->value));
        return 1;
    }
    if (e->kind!=DESK_CLICK && e->kind!=DESK_DOUBLE) return 0;
    int k=e->value;
    if (k>BOTTOM && k<=BOTTOM+ASSEMBLY) { toggle_panel(k-BOTTOM); return 1; }
    if (!panel || k<RESULT || k>=RESULT+visible) return 0;
    int row=top[panel]+k-RESULT;
    if (row>=total()) return 1;
    selected[panel]=row;
    if (panel==OUTPUT) {
        char text[sizeof(((desk_question *)0)->title)];
        trim_label(text,sizeof(text),output[row],sizeof(text)-1);
        alert(text);
    } else {
        Item *item=(panel==ERRORS?errors:matches)+row;
        remember();
        if (go(&item->at)) {
            if (panel==ERRORS) error_line=item->at.line;
            status=item->text;
        }
    }
    return 1;
}
