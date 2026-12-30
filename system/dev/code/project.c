#include "code.h"
#include <sys/stat.h>
#include <unistd.h>
#include <errno.h>

char root[LINE],recipe[LINE],goal[LINE],binary[LINE];
static int custom;
enum { NODES=256, DEPTH=16 };
typedef struct {
    char name[48];
    unsigned char level,dir,open;
} Node;
static Node nodes[NODES];
static int count,top,grip,visible;
static desk_scroll bar;

int file_kind(const char *path) {
    const char *name=pek_leaf(path),*ext=strrchr(name,'.');
    if (!strcasecmp(name,"Makefile")) return KIND_MAKE;
    if (!ext) return KIND_TEXT;
    if (!strcasecmp(ext,".d2")) return KIND_D2;
    if (!strcasecmp(ext,".mk")) return KIND_MAKE;
    if (!strcasecmp(ext,".lua")) return KIND_LUA;
    if (!strcasecmp(ext,".asm")) return KIND_ASM;
    if (!strcasecmp(ext,".c") || !strcasecmp(ext,".h") || !strcasecmp(ext,".inc")) return KIND_C;
    return KIND_TEXT;
}

int join(char *out,const char *folder,const char *name) {
    if (name[0] && name[1]==':') return !pek_path(out,name);
    unsigned n=strlen(folder);
    return snprintf(out,LINE,"%s%s%s",folder,n && folder[n-1]!='/'?"/":"",name)<LINE;
}

void folder_of(char *out,const char *path) {
    int n=pek_leaf(path)-path;
    if (n>3) n--;
    memmove(out,path,n);
    out[n]=0;
}

int in_project(const char *path) {
    int n=strlen(root);
    return n && !strncasecmp(path,root,n) && (root[n-1]=='/' || path[n]=='/');
}

static int node_path(int i,char *path) {
    int parents[DEPTH+1],depth=nodes[i].level;
    for (int k=depth;k>=0;k--) {
        while (i>=0 && nodes[i].level!=k) i--;
        if (i<0) return 0;
        parents[k]=i--;
    }
    strcpy(path,root);
    for (int k=0;k<=depth;k++) {
        const char *name=nodes[parents[k]].name;
        int n=strlen(path);
        if (n+strlen(name)+1>=LINE) return 0;
        if (path[n-1]!='/') strcat(path,"/");
        strcat(path,name);
    }
    return 1;
}

static int listed(const char *name) {
    if (file_kind(name)!=KIND_TEXT) return 1;
    const char *ext=strrchr(name,'.');
    return ext && (!strcasecmp(ext,".txt") || !strcasecmp(ext,".md") || !strcasecmp(ext,".app") ||
                   !strcasecmp(ext,".lst") || !strcasecmp(ext,".map") || !strcasecmp(ext,".cfg"));
}

static void expand(int parent) {
    char dir[LINE];
    int level=0;
    if (parent<0) strcpy(dir,root);
    else {
        level=nodes[parent].level+1;
        if (level>DEPTH || !node_path(parent,dir)) { status="Слишком длинный путь"; return; }
        nodes[parent].open=1;
    }
    d2_dirent e;
    int pos=0,after=parent+1;
    while ((pos=d2_next(dir,pos,&e))>0) {
        int folder=e.type==2;
        if (!folder && !listed(e.name)) continue;
        if (count==NODES) { status="Показаны первые 256 элементов"; break; }
        int i=after;
        while (i>parent+1) {
            Node *prev=nodes+i-1;
            if (prev->dir>folder || (prev->dir==folder && strcasecmp(prev->name,e.name)<0)) break;
            i--;
        }
        memmove(nodes+i+1,nodes+i,(count-i)*sizeof(Node));
        nodes[i]=(Node){.level=level,.dir=folder};
        strcpy(nodes[i].name,e.name);
        count++;
        after++;
    }
    if (pos<0) status=problem(pos);
}

static void refresh(void) {
    int old=top;
    count=0;
    expand(-1);
    for (int i=0;i<count && in_project(file);i++) {
        char path[LINE];
        if (!node_path(i,path)) continue;
        int n=strlen(path);
        if (nodes[i].dir && !strncasecmp(file,path,n) && file[n]=='/') expand(i);
        if (!strcasecmp(file,path) && (i<old || i>=old+visible)) old=max(0,i-visible/2);
    }
    top=max(0,min(old,count-visible));
}

int project_content(const char *path) {
    for (int i=0;i<page_count;i++) if (!strcasecmp(page_path(i),path)) {
        int n;
        const char *text=page_text(i,&n);
        memcpy(buffer,text,n+1);
        return n;
    }
    int n=pek_read(path,NULL,buffer);
    if (n<0 || memchr(buffer,0,n)) return -1;
    return decode_text(buffer,n,NULL,NULL);
}

/* Leave variable expansion and recipes to MAKE. */
static void default_goal(void) {
    if (custom) return;
    *goal=0;
    if (!*recipe || project_content(recipe)<0) return;
    char *s=buffer;
    while (*s) {
        char *end=strchr(s,'\n');
        if (end) *end=0;
        if (*s!='\t') {
            while (*s==' ') s++;
            char *p=s;
            while (*p && !strchr("#:= \t$",*p)) p++;
            char *stop=p;
            while (*p==' ' || *p=='\t') p++;
            if (*p==':' && p[1]!='=' && stop>s && stop-s<LINE && *s!='.') {
                *stop=0;
                strcpy(goal,s);
                return;
            }
        }
        if (!end) break;
        s=end+1;
    }
}

static void set_root(const char *folder,const char *makefile) {
    if (strcasecmp(root,folder) || strcasecmp(recipe,makefile)) {
        top=grip=custom=0;
        *binary=0;
        strcpy(root,folder);
        strcpy(recipe,makefile);
    }
    default_goal();
    refresh();
}

void project_root(const char *folder) {
    char path[LINE],makefile[LINE];
    if (pek_path(path,folder)<0) { alert("Проверьте путь к папке"); return; }
    int n=strlen(path);
    while (n>3 && path[n-1]=='/') path[--n]=0;
    d2_dirent e;
    int rc=d2_next(path,0,&e);
    if (rc<0) { alert(problem(rc)); return; }
    if (!join(makefile,path,"Makefile") || access(makefile,F_OK)) *makefile=0;
    set_root(path,makefile);
}

void project_sync(int force) {
    if (!*file) {
        if (!*root) project_root(!access("C:/ex",F_OK)?"C:/ex":"C:/home/documents");
        else if (force) refresh();
        return;
    }
    char folder[LINE],path[LINE];
    folder_of(folder,file);
    if (file_kind(file)==KIND_MAKE) {
        set_root(folder,file);
        return;
    }
    int inside=in_project(file);
    if (inside && *recipe) {
        if (force) { default_goal(); refresh(); }
        return;
    }
    for (;;) {
        if (join(path,folder,"Makefile") && !access(path,F_OK)) {
            set_root(folder,path);
            return;
        }
        if (strlen(folder)<=3 || (inside && !strcasecmp(folder,root))) break;
        folder_of(folder,folder);
    }
    if (!inside) {
        folder_of(folder,file);
        set_root(folder,"");
    } else if (force) refresh();
}

void project_pick(void) {
    char name[LINE];
    if (desk_choose("Папка проекта",root,"/",name)==1 && *name) {
        project_root(name);
        hide_tree=width<510?-1:0;
    }
}

void project_target(void) {
    if (!*recipe) { alert("Откройте Makefile или файл .mk"); return; }
    char name[LINE];
    if (desk_ask(DESK_PROMPT,"Цель сборки",goal,name)!=1) return;
    custom=*name!=0;
    strcpy(goal,name);
    *binary=0;
    default_goal();
}

static int scan(const char *dir,int level,int (*visit)(const char *,const char *,int)) {
    d2_dirent e;
    int pos=0,partial=0;
    while ((pos=d2_next(dir,pos,&e))>0) {
        char path[LINE];
        if (!join(path,dir,e.name)) { partial=1; continue; }
        if (e.type==2) {
            if (level==DEPTH) { partial=1; continue; }
            int rc=scan(path,level+1,visit);
            if (rc>0) return rc;
            if (rc<0) partial=1;
        } else if (file_kind(path)!=KIND_D2 && listed(path)) {
            const char *ext=strrchr(e.name,'.');
            if (ext && !strcasecmp(ext,".map")) continue;
            int n=project_content(path);
            if (n<0) partial=1;
            else if (visit(path,buffer,n)) return 1;
        }
    }
    return pos<0 || partial?-1:0;
}

int project_scan(int (*visit)(const char *,const char *,int)) {
    return scan(root,0,visit);
}

void project_draw(desk_view *v,int budget) {
    if (!side || budget<5) return;
    char text[100],path[LINE];
    desk_rect(v,0,23,side-1,height-44,DESK_PAPER);
    desk_rect(v,side-1,23,1,height-44,DESK_EDGE);
    tool(v,TREE_UP,1,23,29,"..",0);
    const char *title=strlen(root)>3?pek_leaf(root):root;
    trim_label(text,sizeof(text),title,(side-57)/7);
    tool(v,TREE_REFRESH,31,23,side-56,text,0);
    tool(v,TREE_HIDE,side-24,23,22,"×",0);
    budget-=5;
    if (budget>3 && strlen(root)<120) {
        desk_hint(v,1,23,side-26,21,root);
        budget--;
    }
    if (!budget) return;
    visible=min((height-70)/18,budget>2 && count>budget?budget-2:budget);
    top=max(0,min(top,count-visible));
    for (int i=0;i<visible && top+i<count;i++) {
        Node *n=nodes+top+i;
        int x=5+min(n->level*10,side/3);
        int selected=node_path(top+i,path) && !strcasecmp(file,path);
        char name[64];
        trim_label(name,sizeof(name),n->name,(side-13-x)/8-2);
        snprintf(text,sizeof(text),"%s %s",n->dir?(n->open?"-":"+"):(selected?">":" "),name);
        label(v,TREE+i,x,47+i*18,side-x-11,text,selected?DESK_TEAL:n->dir?DESK_NAVY:DESK_INK);
    }
    if (!count) label(v,0,8,47,side-16,"Нет файлов",DESK_SLATE);
    bar=desk_track(side-9,46,height-69,count,visible,top);
    if (visible+2<=budget) draw_bar(v,&bar);
}

int project_input(desk_event *e) {
    if (!side) return 0;
    if (drag_bar(&bar,e,&grip,&top)) return 1;
    if (e->kind==DESK_WHEEL && e->x<side) {
        top=max(0,min(count-visible,top-3*e->value));
        return 1;
    }
    if (e->kind!=DESK_CLICK && e->kind!=DESK_DOUBLE) return 0;
    int k=e->value;
    char path[LINE];
    if (k==TREE_UP) {
        folder_of(path,root);
        project_root(path);
    } else if (k==TREE_REFRESH) project_root(root);
    else if (k==TREE_HIDE) hide_tree=1;
    else if (k>=TREE && k<TREE+visible && top+k-TREE<count) {
        int i=top+k-TREE;
        if (!node_path(i,path)) status="Слишком длинный путь";
        else if (!nodes[i].dir) open_file(path);
        else if (e->kind==DESK_DOUBLE) project_root(path);
        else if (!nodes[i].open) expand(i);
        else {
            int last=i+1;
            while (last<count && nodes[last].level>nodes[i].level) last++;
            memmove(nodes+i+1,nodes+last,(count-last)*sizeof(Node));
            count-=last-i-1;
            nodes[i].open=0;
        }
    } else return 0;
    return 1;
}

static const char program[]=
    "#include <stdio.h>\n#include \"sum.h\"\n\n"
    "int main(void) {\n    printf(\"2 + 3 = %d\\n\",sum(2,3));\n    return 0;\n}\n";
static const char rules[]=
    "hello.d2: main.o sum.o\n\t$(LD) $^ --symbols -o $@\n"
    "main.o: main.c sum.h\n\t$(CC) -c $< -o $@\n"
    "sum.o: sum.c sum.h\n\t$(CC) -c $< -o $@\n";
static const char assembly[]=
    ".func main() -> i\n    .regs i, i\n    iconst r1, message\n    call r2, puts, r1\n"
    "    iconst r1, 0\n    ret r1\n.end\n\n.local message\n.string message, \"Привет, PekOS!\"\n";
static const char window[]=
    "// @window\n#include <desk.h>\n#include <stdio.h>\n\nint main(void) {\n"
    "    int count=0;\n    for (;;) {\n        desk_view v;\n        char text[40];\n"
    "        desk_begin(&v,\"Счётчик\",180,64);\n        snprintf(text,sizeof(text),\"%d\",count);\n"
    "        desk_label(&v,80,7,text,DESK_NAVY);\n        desk_button(&v,1,42,32,96,\"Прибавить\");\n"
    "        if (desk_show(&v)<0) return 1;\n        desk_event e;\n"
    "        int rc;\n        while (!(rc=desk_poll(&e))) d2_sleep_ms(16);\n"
    "        if (rc<0 || e.kind==DESK_CLOSE) return 0;\n"
    "        if (e.kind==DESK_CLICK && e.value==1) count++;\n    }\n}\n";

void project_new(int kind) {
    char name[LINE],folder[LINE],path[LINE];
    if (!page_room()) { alert("Сначала закройте одну из вкладок"); return; }
    const char *initial=kind==PROJECT_ASM?"C:/home/documents/d2ir":"C:/home/documents/hello";
    if (desk_ask(DESK_PROMPT,"Новая папка проекта",initial,name)!=1 || !*name) return;
    if (pek_path(folder,name)<0 || strlen(folder)+10>=LINE || !*pek_leaf(folder)) {
        alert("Проверьте имя новой папки");
        return;
    }
    const char *names[]={"main.c","sum.c","sum.h","Makefile"};
    const char *body[]={program,"#include \"sum.h\"\n\nint sum(int a,int b) {\n    return a+b;\n}\n",
                        "int sum(int a,int b);\n",rules};
    if (kind==PROJECT_WINDOW) body[0]=window;
    if (kind==PROJECT_LUA) { names[0]="main.lua"; body[0]="print(\"Привет, PekOS!\")\n"; }
    if (kind==PROJECT_ASM) { names[0]="main.asm"; body[0]=assembly; }
    int total=kind==PROJECT_C?4:1;
    if (mkdir(folder,0)<0) { alert(errno==EEXIST?"Такая папка уже есть":problem(-errno)); return; }
    int created=0,rc=0;
    while (created<total) {
        join(path,folder,names[created]);
        FILE *f=fopen(path,"wbx");
        if (!f) { rc=-errno; break; }
        const char *source=body[created++];
        int ok=fwrite(source,1,strlen(source),f)==strlen(source);
        if (fclose(f) || !ok) { rc=-5; break; }
    }
    if (rc) {
        while (created) { join(path,folder,names[--created]); remove(path); }
        remove(folder);
        alert(problem(rc));
        return;
    }
    project_root(folder);
    hide_tree=panel=0;
    join(path,folder,names[0]);
    open_file(path);
}
