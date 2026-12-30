/* The terminal owns the input line but shares parsing and execution with BIN/SHELL.D2. */
#include "ui.h"
#include "../os/commands.h"
#include "../os/tty.h"
#include <d2_build.h>

enum { SAVED=96, MARKS=SAVED+1, CAPACITY=5120, VISIBLE=256 };
static Terminal tty;
static d2_cell current[MAX_W/8],archive[CAPACITY];
static int start[MARKS],tail;
static struct Span { int pos,len; } lines[VISIBLE];
static int columns,count;
static History history;
static char cwd[LINE];
static int first,row,skip,tab;
static Field command;
static int reading,running;
static unsigned displayed;

static int rows(Window *v) { return (v->h-52)/16; }

/* Mark hard line breaks only. Resizing must not change the history length. */
static d2_cell *advance(int soft) {
    int n=tty.end,offset=tail%CAPACITY;
    int part=min(n,CAPACITY-offset);
    memcpy(archive+offset,current,part*sizeof(*current));
    if (n>part) memcpy(archive,current+part,(n-part)*sizeof(*current));
    tail+=n;
    if (!soft) {
        if (row-first==SAVED) first++;
        start[++row%MARKS]=tail;
    }
    if (tail-start[first%MARKS]>CAPACITY) {
        while (first<row && tail-start[(first+1)%MARKS]>=CAPACITY) first++;
        int pos=tail-CAPACITY;
        if (archive[pos%CAPACITY].symbol&D2_TRAIL) pos++;
        start[first%MARKS]=pos;
    }
    if (tail>=2*CAPACITY) {
        tail-=CAPACITY;
        for (int i=first;i<=row;i++) start[i%MARKS]-=CAPACITY;
    }
    columns=0;
    memset(current,0,sizeof(current));
    return current;
}

/* Reflow lines without decoding UTF-8 again or losing color. */
static void reflow(int width) {
    if (columns==width) return;
    columns=width;
    count=0;
    for (int i=first;i<=row;i++) {
        int begin=start[i%MARKS],pos=begin%CAPACITY;
        int len=(i==row?tail:start[(i+1)%MARKS])-begin;
        if (i==row && !len) break;
        do {
            int n=min(len,width);
            if (n>1 && n<len && (archive[(pos+n)%CAPACITY].symbol&D2_TRAIL)) n--;
            lines[count%VISIBLE]=(struct Span){pos,n};
            count++;
            pos=(pos+n)%CAPACITY;
            len-=n;
        } while (len);
    }
}

static void newline(void) { term_next(&tty); }

static void clear_buffer(int width) {
    row=first=skip=tail=start[0]=columns=count=0;
    memset(current,0,sizeof(current));
    term_begin(&tty,width,current,advance);
}

static void append(const char *s,int color) {
    term_write(&tty,s,strlen(s),color,NIGHT);
}

int shell_tty(unsigned op,const char *s,int color) {
    if (op==D2_CLEAR) {
        clear_buffer(tty.width);
    } else if (op==D2_OUTPUT) {
        int opened=running==1;
        if (opened) {
            if (!open_window(TERM)) return FS_BUSY;
            skip=0;
            running=2;
        }
        append(s,color==PINK?24:color==SKY?44:color==GRAY?TERM_SOFT:color==YELLOW?19:TERM_INK);
        if (running && (opened || ((d2_millis()-displayed)&0x7fffffffu)>=70)) {
            displayed=d2_millis();
            refresh_desktop();
        }
    }
    return 0;
}

int shell_interactive(void) { return 0; }

int execute(const char *name,const char *args,int background,int term) {
    const char *file=leaf(name);
    if (!strcasecmp(file,"DESK") || !strcasecmp(file,"DESK.D2")) {
        if (term) append("Рабочий стол уже открыт\n",19);
        else message("Рабочий стол уже открыт");
        return 0;
    }
    d2_app info;
    if (d2_app_info(name,&info) && info.kind==D2_WINDOW) {
        if (shell_redirected()) return FS_INVALID;
        int rc=start_app(name,args,app_icon(info.icon));
        if (rc<0 && !term) error_box(rc);
        return rc;
    }
    if (background) return d2_exec(name,args,1);
    d2_input_mode(D2_INPUT_ESCAPE);
    running=1;
    displayed=d2_millis();
    int rc=shell_stream(name,args);
    term_reset(&tty);
    running=0;
    desktop_input();
    folder_changed();
    if (rc<0) {
        if (!term) error_box(rc);
        return rc;
    }
    if (tty.end) newline();
    if (rc>0 && !shell_redirected()) {
        if (!term) open_window(TERM);
        print("Код завершения   %d\n",rc);
    }
    return rc;
}

/* Forward a key or line to the program waiting for input. */
int shell_read(int event,const char *prefix,char *line) {
    Window *v=open_window(TERM);
    if (!v) return event==D2_ASK_KEY?27:-1;
    if (tty.end) newline();
    if (*prefix) { append(prefix,TERM_INK); newline(); }
    reading=event;
    skip=0;
    Field saved=command;
    input_set(&command,"");
    int key=0;
    for (;;) {
        refresh_desktop();
        while ((key=d2_getkey())<=0) d2_sleep_ms(16);
        if (event==D2_ASK_KEY || key==27 || key==3 || key==13) break;
        input_key(&command,key);
    }
    if (event!=D2_ASK_KEY) {
        if (key==13) { strcpy(line,command.value); append(line,TERM_INK); newline(); key=strlen(line); }
        else key=-1;
    }
    command=saved;
    reading=0;
    return key;
}

int shell_launch(const char *name,const char *args,int background) {
    return execute(name,args,background,1);
}

static const char *prompt_name(void) {
    if (d2_getcwd(cwd,LINE)) strcpy(cwd,"?");
    return (int)cells_in(cwd)>tty.width-10?"...":cwd;
}

int terminal_prefill(const char *text) {
    if (strlen(text)>=LINE || reading || running) return 0;
    for (const unsigned char *p=(const unsigned char *)text;*p;p++) if (*p<32 || *p==127) return 0;
    if (!open_window(TERM)) return 0;
    if (command.value[0] && strcmp(command.value,text)) {
        message("В терминале осталась незаконченная команда");
        return 0;
    }
    input_set(&command,text);
    command.selected=skip=tab=history.offset=history.searching=0;
    dirty=1;
    return 1;
}

void terminal_here(const char *path) {
    if (!open_window(TERM)) return;
    if (command.value[0] || history.searching) {
        message("В терминале осталась незаконченная команда");
        return;
    }
    int rc=change_dir(path);
    if (rc) error_box(rc);
    skip=tab=history.offset=0;
}

/* Preserve the rest of the line and quote the path for the shell parser.
 * The user still presses Enter to run the command. */
void terminal_insert(const char *path) {
    if (reading || running || history.searching) return;
    char arg[2*LINE+4];
    int at=command.selected?0:command.at,n=0,quoted=0;
    const char *rest=command.selected?"":command.value+at;
    for (int i=0;i<at;i++) if (command.value[i]=='"') quoted=!quoted;
    if (!quoted) {
        if (at && command.value[at-1]!=' ') arg[n++]=' ';
        arg[n++]='"';
    }
    for (;*path;path++) {
        if (*path=='"' || (unsigned char)*path<32 || *path==127) { error_box(FS_INVALID); return; }
        if (*path=='%') arg[n++]='%';
        arg[n++]=*path;
    }
    if (!quoted || !strchr(rest,'"')) arg[n++]='"';
    if (!quoted && *rest && *rest!=' ') arg[n++]=' ';
    if (at+n+strlen(rest)>=LINE) { error_box(FS_LONG); return; }
    memmove(command.value+at+n,rest,strlen(rest)+1);
    memcpy(command.value+at,arg,n);
    command.at=at+n;
    command.selected=skip=tab=history.offset=0;
    activate(find_window(TERM));
}

static void submit(Window *v) {
    char text[LINE];
    strcpy(text,command.value);
    skip=0;
    append(prompt_name(),ACCENT);
    append("> ",ACCENT);
    append(text,TERM_INK);
    newline();
    history_add(&history,text);
    input_set(&command,"");
    if (!shell_command(text,cwd)) close_window(v);
    else if (tty.end) newline();
    term_reset(&tty);
    folder_changed();
}

static void draw_terminal(Window *v,int active) {
    int x=v->x+12,y=v->y+34,width=v->w-24,height=rows(v);
    tty.width=max(2,width/8);
    rect(v->x+2,v->y+25,v->w-4,v->h-27,NIGHT);
    terminal_palette();
    reflow(tty.width);
    skip=min(skip,max(0,min(count,VISIBLE)-height));
    int from=max(0,count-height-skip);
    int i=0;
    for (;i<height && from+i<count;i++) {
        struct Span span=lines[(from+i)%VISIBLE];
        int part=min(span.len,CAPACITY-span.pos);
        draw_cells(x,y+i*16,archive+span.pos,part);
        if (part<span.len) draw_cells(x+part*8,y+i*16,archive,span.len-part);
    }
    y+=i*16;
    if (skip) {
        char remaining[24];
        snprintf(remaining,sizeof(remaining),"↓ %d",skip);
        mono(x,y,remaining,TERM_SOFT,width,0);
    } else if (running || reading) {
        if (reading && reading!=D2_ASK_KEY) input_draw(&command,x,y,width,TERM_INK,NIGHT);
        else if (tty.end) draw_cells(x,y,current,min(tty.end,tty.width));
    } else {
        const char *name=prompt_name();
        char search[LINE];
        if (history.searching) {
            history_prompt(&history,search,tty.width/2);
            name=search;
        }
        int n=cells_in(name)*8;
        mono(x,y,name,ACCENT,width,0);
        mono(x+n,y,">",ACCENT,8,0);
        if (active) input_draw(&command,x+n+16,y,width-n-16,TERM_INK,NIGHT);
        else mono(x+n+16,y,command.value,TERM_INK,width-n-16,0);
    }
}

void terminal(Window *v,int op,int a,int b) {
    (void)b;
    if (op==OPEN) {
        clear_buffer((v->w-24)/8);
        memset(&history,0,sizeof(history));
        tab=0;
        input_set(&command,"");
    } else if (op==DRAW) draw_terminal(v,a);
    else if (op==WHEEL || (op==KEY && (a==D2_PAGE_UP || a==D2_PAGE_DOWN))) {
        int delta=op==WHEEL?a*3:a==D2_PAGE_UP?rows(v):-rows(v);
        skip=clamp(skip+delta,0,max(0,min(count,VISIBLE)-rows(v)));
    } else if (op==KEY) {
        skip=0;
        int again=tab;
        tab=a==9;
        if (history_key(&history,a,command.value,&command.at)) command.selected=0;
        else if (a==13) submit(v);
        else if (a==9) {
            command.at=shell_complete(command.value,command.at,again);
            command.selected=0;
        } else if (a==27 || a==3) input_set(&command,"");
        else input_key(&command,a);
    }
}

/* Keep the end of long logs, where the failing command and diagnostics are. */
static char *capture;
static int capacity,used;
static void build_output(const char *s) {
    append(s,TERM_INK);
    if (capture) {
        int n=strlen(s);
        if (n>=capacity) {
            s+=n-capacity+1;
            n=capacity-1;
            used=0;
        }
        if (used+n>=capacity) {
            int drop=used+n-capacity+1;
            while (drop<used && capture[drop-1]!='\n') drop++;
            memmove(capture,capture+drop,used-drop);
            used-=drop;
        }
        memcpy(capture+used,s,n+1);
        used+=n;
    }
    if (((d2_millis()-displayed)&0x7fffffffu)>=70) {
        displayed=d2_millis();
        refresh_desktop();
    }
}

void build_document(Window *editor,const char *path,const char *target,int run,char *log,int size) {
    d2_build report={0};
    char answer[LINE],dir[LINE],saved[LINE];
    int len=leaf(path)-path;
    if (len<3 || len>=LINE || path[1]!=':' || d2_getcwd(saved,LINE)<0) {
        client_answer(editor,NULL);
        return;
    }
    memcpy(dir,path,len);
    dir[len]=0;
    int rc=change_dir(dir);
    if (!rc) {
        if (!open_window(TERM)) rc=FS_BUSY;
        else {
            if (tty.end) newline();
            skip=0;
            append("Сборка    Ctrl+C  Прервать\n",ACCENT);
            refresh_desktop();
            d2_input_mode(D2_INPUT_ESCAPE);
            capture=log;
            capacity=size;
            used=0;
            rc=build_project(leaf(path),target,&report,build_output);
            capture=NULL;
            desktop_input();
            folder_changed();
            if (!rc) {
                append(report.message,ACCENT);
                newline();
                if (run) rc=has_extension(report.output,"d2")?execute(report.output,"",0,1):FS_INVALID;
            }
        }
        if (change_dir(saved)) change_dir("C:/");
    }
    if (rc && (!*report.message || !strncmp(report.message,"Собрано",sizeof("Собрано")-1)))
        snprintf(report.message,sizeof(report.message),"%s",rc<0?problem(rc):"Программа завершилась с ошибкой");
    if (rc || !run) activate(editor);
    snprintf(answer,sizeof(answer),"%d %s",report.line,report.message);
    if (log) client_form(editor,!rc,answer,report.output);
    else client_answer(editor,answer);
}
