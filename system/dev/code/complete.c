#include "code.h"

enum { HEADERS=96, SYMBOLS=1024, CHOICES=80, SHOWN=4 };
static const char include[]="C:/apps/dev/include";
typedef struct {
    unsigned short path,line,offset,length;
} Symbol;
static Symbol sdk[SYMBOLS];
static char headers[HEADERS][48],names[49152];
static int loaded,files,symbols,bytes;

static void record(const char *s,int n,int line,const char *end) {
    if (symbols==SYMBOLS || n<2 || n>=48 || bytes+120>(int)sizeof(names)) return;
    int pos=bytes;
    memcpy(names+bytes,s,n);
    bytes+=n;
    s+=n;
    if (end) {
        while (s<end && bytes-pos<116) {
            if (isspace((unsigned char)*s)) {
                if (names[bytes-1]!=' ' && names[bytes-1]!='(') names[bytes++]=' ';
            } else names[bytes++]=*s;
            s++;
        }
    }
    names[bytes++]=0;
    sdk[symbols++]=(Symbol){files,line,pos,n};
}

static void declarations(const char *s) {
    int line=0,enumeration=0;
    while (*s) {
        line++;
        const char *end=strchr(s,'\n');
        if (!end) end=s+strlen(s);
        const char *p=s;
        while (*p==' ' || *p=='\t') p++;
        if (!strncmp(p,"enum ",5) && memchr(p,'{',end-p)) enumeration=1;
        if (enumeration) {
            while (p<end && *p!='}') {
                if (!isupper((unsigned char)*p)) { p++; continue; }
                const char *name=p++;
                while (ident(*p)) p++;
                record(name,p-name,line,NULL);
                while (p<end && *p!=',' && *p!='}') p++;
            }
            if (*p=='}') enumeration=0;
        } else if (!strncmp(p,"#define ",8)) {
            p+=8;
            const char *name=p;
            while (ident(*p)) p++;
            if (p-name>2 && strncmp(p-2,"_H",2)) record(name,p-name,line,NULL);
        } else if (p==s && isalpha((unsigned char)*s) && strncmp(s,"typedef ",8)) {
            while (p<end && *p!='(' && *p!='{' && *p!=';') p++;
            if (*p=='(') {
                const char *name=p;
                while (name>s && ident(name[-1])) name--;
                int depth=1;
                const char *last=p+1;
                while (*last && depth && last-p<320) {
                    if (*last=='(') depth++;
                    if (*last==')') depth--;
                    last++;
                }
                if (!depth && name>s) record(name,p-name,line,last);
            }
        }
        s=end+(*end!=0);
    }
}

static void sdk_index(void) {
    if (loaded) return;
    loaded=1;
    int pos=0;
    d2_dirent e;
    while (files<HEADERS && (pos=d2_next(include,pos,&e))>0) {
        const char *ext=strrchr(e.name,'.');
        if (!ext || strcasecmp(ext,".h") || e.type!=1) continue;
        char path[LINE];
        if (!join(path,include,e.name)) continue;
        int n=pek_read(path,NULL,buffer);
        if (n<0) continue;
        buffer[n]=0;
        strcpy(headers[files],e.name);
        declarations(buffer);
        files++;
    }
}

static Symbol *lookup(const char *s,int n) {
    sdk_index();
    for (int i=0;i<symbols;i++) {
        Symbol *sym=sdk+i;
        if (n==sym->length && !memcmp(s,names+sym->offset,n)) return sym;
    }
    return NULL;
}

int sdk_location(const char *name,char *path,int *line) {
    Symbol *sym=lookup(name,strlen(name));
    if (!sym) return 0;
    *line=sym->line;
    return join(path,include,headers[sym->path]);
}

static char choices[CHOICES][48],tip[120];
static int count,index,first,begin,request,argument;

void assist_close(void) {
    count=index=first=request=0;
    *tip=0;
}

static void candidate(const char *s,int size) {
    int prefix=doc.caret-begin;
    if (size<=prefix || size>=48 || memcmp(s,doc.text+begin,prefix)) return;
    for (int i=0;i<count;i++) if (!strncmp(s,choices[i],size) && !choices[i][size]) return;
    if (count==CHOICES) return;
    memcpy(choices[count],s,size);
    choices[count++][size]=0;
}

static void words(const char *s,int size) {
    int i=0;
    while (i<size && count<CHOICES) {
        if (!ident(s[i]) || isdigit((unsigned char)s[i])) { i++; continue; }
        int start=i++;
        while (i<size && ident(s[i])) i++;
        if (s==doc.text && (start==begin || literal(colors[start]))) continue;
        candidate(s+start,i-start);
    }
}

static void included_words(void) {
    char folder[LINE];
    if (!*file) return;
    folder_of(folder,file);
    int scanned=0;
    for (int i=0;i<doc.lines && scanned<12 && count<CHOICES;i++) {
        const char *s=doc.text+doc.first[i];
        while (*s==' ' || *s=='\t') s++;
        if (strncmp(s,"#include",8)) continue;
        s+=8;
        while (*s==' ' || *s=='\t') s++;
        if (*s!='"') continue;
        const char *end=strchr(++s,'"');
        if (!end || end-s>=LINE || end>=doc.text+doc.first[i+1]) continue;
        char name[LINE],path[LINE];
        memcpy(name,s,end-s);
        name[end-s]=0;
        if (!join(path,folder,name)) continue;
        scanned++;
        int n=project_content(path);
        if (n>0) words(buffer,n);
    }
}

static void complete(int mode,int lua) {
    begin=doc.caret;
    if (ident(doc.text[begin]) || anchor!=doc.caret) return;
    while (begin && ident(doc.text[begin-1])) begin--;
    if (begin==doc.caret || doc.caret-begin<(mode==2?1:3) || literal(colors[begin])) return;
    words(doc.text,doc.len);
    int kind=lua?KIND_LUA:KIND_C;
    for (int i=0;i<page_count;i++) if (i!=active && file_kind(page_path(i))==kind) {
        int n;
        const char *s=page_text(i,&n);
        words(s,n);
    }
    if (!lua) {
        if (mode==2 || !count) included_words();
        sdk_index();
        for (int i=0;i<symbols && count<CHOICES;i++) candidate(names+sdk[i].offset,sdk[i].length);
    }
    const char *language=keywords(lua);
    words(language,strlen(language));
    if (lua) {
        static const char functions[]="print require pairs ipairs tostring tonumber";
        words(functions,sizeof(functions)-1);
    }
    if (!count && mode==2) status="Нет подсказок";
}

static void signature(void) {
    int p=doc.caret,depth=0,arg=1,limit=max(0,p-512);
    while (p>limit) {
        p--;
        if (literal(colors[p])) continue;
        char ch=doc.text[p];
        if (ch==')') depth++;
        if (ch=='(') {
            if (!depth) break;
            depth--;
        }
        if (!depth && ch==',') arg++;
        if (!depth && (ch==';' || ch=='{' || ch=='}')) return;
    }
    if (doc.text[p]!='(' || depth) return;
    while (p && isspace((unsigned char)doc.text[p-1])) p--;
    int end=p;
    while (p && ident(doc.text[p-1])) p--;
    if (p==end) return;
    Symbol *sym=lookup(doc.text+p,end-p);
    if (!sym || !names[sym->offset+sym->length]) return;
    strcpy(tip,names+sym->offset);
    argument=arg;
}

void assist_update(void) {
    if (!request) return;
    int mode=request;
    assist_close();
    int kind=file_kind(file);
    if (menu) return;
    if (kind==KIND_ASM) {
        argument=assembly_assist(mode,&begin,candidate,tip);
        if (count) *tip=0;
        return;
    }
    if (kind!=KIND_C && kind!=KIND_LUA && *file) return;
    if (mode>0) complete(mode,kind==KIND_LUA);
    if (!count && kind!=KIND_LUA) signature();
}

static void accept(int which) {
    const char *name=choices[which];
    change(begin,doc.caret,name,strlen(name));
    assist_close();
}

int assist_input(desk_event *e) {
    int k=e->value;
    if (e->kind==DESK_CLICK || e->kind==DESK_DOUBLE) {
        if (k>=SUGGEST && k<SUGGEST+SHOWN && first+k-SUGGEST<count) {
            accept(first+k-SUGGEST);
            return 1;
        }
        assist_close();
    }
    if (e->kind==DESK_FOCUS || e->kind==DESK_SIZE) assist_close();
    if (e->kind!=DESK_KEY) return 0;
    if ((count || *tip) && k==27) { assist_close(); return 1; }
    if (count && !e->x) {
        if (k==D2_UP_ARROW || k==D2_DOWN_ARROW) {
            index=(index+count+(k==D2_UP_ARROW?-1:1))%count;
            first=min(first,index);
            first=max(first,index-SHOWN+1);
            return 1;
        }
        if (k==9 || (k==13 && index>0)) { accept(index); return 1; }
    }
    assist_close();
    if (k==12 || (e->x && k==32)) { request=2; return 1; }
    if (k==8 || (k>=' ' && k<=126)) request=1;
    if (k==D2_LEFT_ARROW || k==D2_RIGHT_ARROW) request=-1;
    return 0;
}

int assist_items(void) { return count || *tip?6:0; }

static void signature_line(desk_view *v,int x,int y,int start,int end) {
    char line[120];
    memcpy(line,tip+start,end-start);
    line[end-start]=0;
    label(v,0,x,y,(end-start)*8,line,DESK_NAVY);
    int depth=0,number=1,from=0;
    if (file_kind(file)==KIND_ASM) {
        from=strchr(tip,' ')-tip+1;
        depth=1;
    }
    for (int i=from;;i++) {
        if (tip[i]=='(' && !depth++) from=i+1;
        if (depth==1 && (tip[i]==',' || tip[i]==')' || !tip[i])) {
            if (number++==argument) {
                while (tip[from]==' ') from++;
                int left=max(start,from),right=min(end,i);
                if (right>left) desk_rect(v,x+8*(left-start),y+15,(right-left)*8,2,DESK_TEAL);
                return;
            }
            from=i+1;
        }
        if (!tip[i]) break;
        if (tip[i]==')') depth--;
    }
}

void assist_draw(desk_view *v) {
    if ((!count && !*tip) || menu || canvas.caret_y<0 || canvas.caret_y>=canvas.rows) return;
    int size=strlen(tip),cols=(width-18)/8,split=min(size,cols);
    if (size>cols) {
        while (split>cols/2 && tip[split-1]!=',') split--;
        if (tip[split-1]!=',') split=cols;
    }
    int rows=count?min(SHOWN,count):1+(size>split);
    int w=count?207:12+8*min(cols,max(split,size-split)),h=rows*21+2;
    int x=canvas.x+7+edit_gutter()+canvas.caret_x*8;
    int y=canvas.y+12+canvas.caret_y*17;
    x=max(2,min(x,width-w-2));
    y=y+18+h>height?y-h-1:y+18;
    if (y<0) return;
    desk_rect(v,x,y,w,h,DESK_NAVY);
    desk_rect(v,x+1,y+1,w-2,h-2,DESK_PAPER);
    if (count) {
        for (int i=0;i<rows;i++)
            tool(v,SUGGEST+i,x+1,y+1+i*21,w-2,choices[first+i],index==first+i);
    } else {
        signature_line(v,x+6,y+3,0,split);
        if (split<size) signature_line(v,x+6,y+24,split,min(size,split+cols));
    }
}
