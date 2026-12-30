#include <desk.h>
#include <d2_devices.h>
#include <pek_app.h>
#include <d2_document.h>
unsigned cells_in(const char *text);

enum { WIDTH=572, HEIGHT=258, FIRST=100 };
static int width=WIDTH,height=HEIGHT,side=164,rows=9;
static desk_view view;

enum { MAX_TOPICS=64, LINES=9, SEARCH=1, CLEAR, UP, DOWN, BACK, NEXT, ACTION };
typedef struct {
    char *id,*name,*title,*label,*action,*line[LINES];
    int lines;
} Topic;
static char book[28672],query[80];
static Topic topics[MAX_TOPICS];
static int total,common,order[MAX_TOPICS],matches,top,current,typing;

static char *take(char **source,char delimiter) {
    char *p=*source;
    if (!p) return NULL;
    *source=strchr(p,delimiter);
    if (*source) { **source=0; (*source)++; }
    return p;
}

static int chapters(char *p) {
    char *s;
    Topic *t=NULL;
    while ((s=take(&p,'\n'))) {
        int len=strlen(s);
        if (len && s[len-1]=='\r') s[len-1]=0;
        if (*s=='#') {
            if (total==MAX_TOPICS) return 0;
            s++;
            t=&topics[total];
            t->id=take(&s,'|');
            t->name=take(&s,'|');
            t->title=s;
            if (!s || !*t->id || !*t->name || !*t->title || strlen(t->title)>=120 || strlen(t->name)>=120) return 0;
            for (int i=0;i<total;i++) if (!strcasecmp(t->id,topics[i].id)) return 0;
            total++;
        } else if (t && *s=='@') {
            s++;
            t->label=take(&s,'|');
            if (!s || !*t->label || (common && strncmp(s,"page ",5))) return 0;
            t->action=s;
        } else if (t && t->lines<LINES && (*s || p)) {
            t->line[t->lines++]=s;
        }
    }
    return total;
}

static void read_book(void) {
    char path[256];
    if (pek_resource(path,"book.txt")) return;
    FILE *f=fopen(path,"rb");
    if (!f) return;
    int n=fread(book,1,sizeof(book),f);
    fclose(f);
    if (n<1 || n>=(int)sizeof(book) || !chapters(book)) { total=0; return; }
    common=total;
    int caps=d2_machine_caps();
    if (caps<0 || !(caps&D2_CAP_MANUAL)) return;
    char *extra=book+n+1;
    d2_manual_page page;
    int offset=0;
    for (;;) {
        int count=d2_manual_read(offset,&page);
        if (count<0 || count>(int)sizeof(page.data) || n+1+offset+count>=(int)sizeof(book)) return;
        if (!count) break;
        memcpy(extra+offset,page.data,count);
        offset+=count;
    }
    if (!chapters(extra)) total=common;
}

static int lower(int ch) {
    if ((ch>='A' && ch<='Z') || (ch>=1040 && ch<=1071)) ch+=32;
    return ch==1025 || ch==1105?1077:ch;
}

static int contains(const char *text) {
    while (*text) {
        const char *a=text,*b=query;
        while (*a && *b) {
            int m=utf8_get(&b),n=utf8_get(&a);
            if (lower(m)!=lower(n)) goto skip;
        }
        if (!*b) return 1;
skip:
        utf8_get(&text);
    }
    return 0;
}

static void collect(const char *id,int start,int end) {
    for (int i=start;i<end;i++) {
        Topic *t=topics+i;
        int found=!*query || contains(t->title) || contains(t->name);
        for (int j=0;j<t->lines && !found;j++) found=contains(t->line[j]);
        if (found) {
            if (id && !strcasecmp(t->id,id)) current=matches;
            order[matches++]=i;
        }
    }
}

static void filter(const char *id) {
    matches=top=current=0;
    if (!total) return;
    collect(id,0,1);
    collect(id,common,total);
    collect(id,1,common);
    if (current>=rows) top=current-rows+1;
}

static void select_topic(int i) {
    if (!matches) return;
    if (i<0) i=0;
    if (i>=matches) i=matches-1;
    current=i;
    if (current<top) top=current;
    if (current>=top+rows) top=current-rows+1;
}

static int first_topic(void) {
    if (matches<=rows) return 0;
    return top+rows>matches?matches-rows:top;
}

static desk_scroll contents(void) {
    return desk_track(side-10,32,rows*22-1,matches,rows,first_topic());
}

/* A book line is at most 47 cells wide, and a page has at most nine lines. */
static int large_page(void) { return width>=944 && height>=480; }

static int show(void) {
    desk_view *v=&view;
    desk_begin(v,"Гайд",width,height);
    desk_resize(v,WIDTH,HEIGHT);
    v->features|=DESK_TRACK;
    desk_add(v,DESK_BACKDROP,0,side,0,width-side,height,"",DESK_PAPER);
    desk_rect(v,side-1,0,1,height,DESK_EDGE);
    desk_control(v,DESK_FIELD,SEARCH,6,6,side-14,*query || typing?query:"Поиск",typing?(int)cells_in(query)+1:0);
    if (*query) desk_add(v,DESK_LABEL,CLEAR,side-26,8,14,16,"×",DESK_SLATE);
    int first=first_topic();
    for (int i=0;i<rows && first+i<matches;i++)
        desk_control(v,DESK_MENU,FIRST+i,5,32+i*22,side-18,topics[order[first+i]].name,first+i==current);
    desk_scrollbar(v,contents());
    char count[28];
    snprintf(count,sizeof(count),"%d / %d",matches?current+1:0,matches);
    desk_label(v,11,height-25,count,DESK_SLATE);
    if (first) {
        desk_button(v,UP,side-66,height-28,25,"↑");
        desk_hint(v,side-66,height-28,25,21,"Страница вверх");
    }
    if (first+rows<matches) {
        desk_button(v,DOWN,side-36,height-28,25,"↓");
        desk_hint(v,side-36,height-28,25,21,"Страница вниз");
    }
    Topic *t=matches?topics+order[current]:NULL;
    int large=t && large_page(),size=large?32:16;
    const char *title=t?t->title:total?"Совпадений нет":"Не удалось открыть книгу";
    desk_add(v,DESK_CAPTION,0,side+14,10,width-side-28,size,title,DESK_INK);
    if (t) {
        int start=large?62:38,step=large?42:height>=310?22:18;
        for (int i=0;i<t->lines;i++) {
            char *line=t->line[i];
            int code=*line=='>';
            if (*line) desk_add(v,code?DESK_MONO:DESK_LABEL,0,side+14,start+i*step,width-side-28,size,
                                line+code,code?DESK_NAVY:DESK_INK);
        }
        if (t->action) desk_button(v,ACTION,side+14,height-35,201,t->label);
        if (current) desk_button(v,BACK,width-172,height-35,76,"Назад");
        if (current+1<matches) desk_button(v,NEXT,width-89,height-35,76,"Дальше");
        desk_rect(v,side+14,height-46,width-side-28,1,DESK_FAINT);
    } else {
        desk_label(v,side+14,38,total?"Попробуйте другое слово.":"Рядом с программой нужен файл book.txt.",DESK_SLATE);
        if (total) desk_button(v,CLEAR,side+14,72,153,"К оглавлению");
    }
    return desk_show(v);
}

static void run(void) {
    if (!matches) return;
    char *s=topics[order[current]].action;
    if (!s) return;
    if (!strncmp(s,"term ",5)) desk_terminal(s+5);
    else if (!strncmp(s,"open ",5)) desk_open(s+5);
    else if (!strncmp(s,"edit ",5)) desk_ask(DESK_OPEN_EDITOR,"Изменить",s+5,NULL);
    else if (!strncmp(s,"page ",5)) { query[0]=0; filter(s+5); }
}

static int input(desk_event *e) {
    static int grip;
    int k=e->value;
    if (desk_scrolling(contents(),e,&grip,&top)) return 1;
    if (e->kind==DESK_SIZE) {
        int visible=current>=first_topic() && current<first_topic()+rows;
        width=e->x;
        height=e->y;
        rows=(height-60)/22;
        side=164+(width-WIDTH)/6;
        if (large_page() && side>width-780) side=width-780;
        if (visible && (current<first_topic() || current>=first_topic()+rows)) select_topic(current);
    } else if (e->kind==DESK_CLICK || e->kind==DESK_DOUBLE) {
        typing=k==SEARCH;
        if (k==CLEAR) { *query=0; filter(NULL); }
        if (k==UP || k==DOWN) {
            top=first_topic()+(k==UP?-rows:rows);
            if (top<0) top=0;
            top=first_topic();
            select_topic(top);
        }
        if (k>=FIRST) select_topic(first_topic()+k-FIRST);
        if (k==ACTION) run();
        if (k==NEXT || k==BACK) select_topic(current+(k==NEXT?1:-1));
    } else if (e->kind==DESK_WHEEL) {
        select_topic(current-k);
    } else if (e->kind==DESK_KEY) {
        if (k==27) {
            if (!*query && !typing) return 0;
            typing=0; *query=0; filter(NULL);
        } else if (k==6 || (k=='/' && !typing)) typing=1;
        else if (k==D2_UP_ARROW || k==D2_LEFT_ARROW) select_topic(current-1);
        else if (k==D2_DOWN_ARROW || k==D2_RIGHT_ARROW) select_topic(current+1);
        else if (k==D2_HOME) select_topic(0);
        else if (k==D2_END) select_topic(matches-1);
        else if (k==D2_PAGE_UP || k==D2_PAGE_DOWN) select_topic(current+(k==D2_PAGE_UP?-rows:rows));
        else if (k==13) {
            if (typing) typing=0;
            else run();
        } else if (k==8 || (k>=32 && k<0x110000)) {
            typing=1;
            int n=strlen(query);
            if (k==8 && n) {
                while (--n && ((unsigned char)query[n]&192)==128) {}
                query[n]=0;
            } else if (k!=8 && n+4<(int)sizeof(query) && cells_in(query)<15) {
                n+=utf8_put(query+n,k);
                query[n]=0;
            }
            filter(NULL);
        }
    }
    return 1;
}

int main(void) {
    char arg[256]={0};
    read_book();
    pek_argument(arg);
    filter(arg);
    while (show()>=0) {
        desk_event e;
        int rc;
        while ((rc=desk_poll(&e))==0) d2_sleep_ms(22);
        do {
            if (rc<0 || !input(&e)) return 0;
        } while ((rc=desk_poll(&e))>0);
    }
    return 0;
}
