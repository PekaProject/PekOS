#include "code.h"
#include <stdarg.h>

static const char types[]="C H INC LUA ASM =MAKEFILE MK D2 TXT APP MD LST MAP CFG";
int width=604,height=306,side,menu,hide_tree;
enum { MENU_FILE=1, MENU_EDIT, MENU_SEARCH, MENU_PROJECT, MENU_VIEW,
       OPTION=11, RUN=70, BUILD, TARGET };

static const struct { const char *label; int x,w; } tabs[]={
    {"Файл",0,47},{"Правка",48,61},{"Поиск",110,54},{"Проект",165,63},{"Вид",229,41}
};

static const struct { const char *label; int action; } options[][10]={
    {{"Новый файл    Ctrl+N",14},{"Открыть файл  Ctrl+O",15},{"Сохранить     Ctrl+S",19},
     {"Сохранить как     F4",D2_F4},{"Сохранить всё",SAVE_ALL},{"Закрыть       Ctrl+W",23}},
    {{"Отменить       Ctrl+Z",26},{"Повторить      Ctrl+Y",25},{"Вырезать       Ctrl+X",24},
     {"Копировать    Ctrl+C",3},{"Вставить       Ctrl+V",22},{"Выделить всё  Ctrl+A",1},
     {"Дублировать   Ctrl+D",4},{"Комментарий  Ctrl+K",11},{"Подсказки     Ctrl+L",12}},
    {{"Найти         Ctrl+F",6},{"Далее              F3",D2_F3},{"Заменить      Ctrl+R",18},
     {"В проекте  Ctrl+Shift+F",FIND_PROJECT},{"К строке       Ctrl+G",7},
     {"К определению Ctrl+J",10},{"Назад          Ctrl+U",21}},
    {{"Открыть папку  Ctrl+P",16},{"Новый проект C",PROJECT_C},{"Новое окно C",PROJECT_WINDOW},
     {"Новый проект Lua",PROJECT_LUA},{"Новый проект D2IR",PROJECT_ASM},
     {"Цель сборки",SET_TARGET},{"Собрать          F7",D2_F7},
     {"Запустить         F5",D2_F5}},
    {{"Дерево файлов Ctrl+B",2},{"Вывод сборки     F8",SHOW_OUTPUT},{"Ошибки",SHOW_ERRORS},
     {"Результаты поиска",SHOW_MATCHES},{"Дизассемблер     F9",D2_F9},{"Открыть .d2",OPEN_IMAGE}}
};

void trim_label(char *out,int cap,const char *src,int cells) {
    const char *p=src;
    int n=0;
    while (*p && n<cells) {
        const char *next=p;
        utf8_get(&next);
        if (next-src>=cap) break;
        p=next;
        n++;
    }
    int cut=*p && n>1;
    if (cut) {
        for (int i=0;i<2;i++) {
            do p--; while (p>src && (*p&192)==128);
        }
    }
    memcpy(out,src,p-src);
    out[p-src]=0;
    if (cut) strcat(out,"..");
}

void set_status(const char *format,...) {
    static char note[LINE];
    va_list ap;
    va_start(ap,format);
    vsnprintf(note,sizeof(note),format,ap);
    va_end(ap);
    status=note;
}

void tool(desk_view *v,int id,int x,int y,int w,const char *text,int selected) {
    desk_control(v,DESK_MENU,id,x,y,w,text,selected);
}

void label(desk_view *v,int id,int x,int y,int w,const char *text,int color) {
    desk_add(v,DESK_MONO,id,x,y,w,16,text,color);
}

/* Keep the D2 calling convention scalar across translation units. */
void draw_bar(desk_view *v,desk_scroll *bar) {
    desk_scrollbar(v,*bar);
}

int drag_bar(const desk_scroll *bar,desk_event *e,int *grip,int *first) {
    return desk_scrolling(*bar,e,grip,first);
}

int open_file(const char *path) {
    if (file_kind(path)==KIND_D2) return inspect_open(path,NULL);
    if (!open_page(path)) return 0;
    if (inspecting()) inspect_close();
    assist_close();
    if (width<420) hide_tree=0;
    if (strncasecmp(file,"C:/apps/dev/include/",20)) project_sync(0);
    return 1;
}

void show_line(int line,int column,int bytes) {
    if (line<1 || line>doc.lines) { status="Нет такой строки"; return; }
    int last=doc.first[line]-1;
    anchor=min(last,doc.first[line-1]+column);
    while (anchor>doc.first[line-1] && (doc.text[anchor]&192)==128) anchor--;
    doc.caret=min(last,anchor+bytes);
    while (doc.caret<last && (doc.text[doc.caret]&192)==128) doc.caret++;
    error_line=0;
    scroll();
}

const char *suggestion(void) {
    static char name[LINE];
    return *root && join(name,root,"main.c")?name:"main.c";
}

int save_all(int project) {
    int index=active;
    for (int i=0;i<page_count;i++) if (page_dirty(i)) {
        if (project && (i!=index || *recipe) && !in_project(page_path(i))) continue;
        if (!switch_page(i) || !save(0)) return 0;
    }
    return switch_page(index);
}

static int action(int k,int shift) {
    error_line=0;
    if (k==27 && panel) { panel=0; return 0; }
    if (k==27 || k==23) {
        if (close_page()) return 1;
        project_sync(0);
    } else if (k==15) {
        char name[LINE];
        char path[LINE];
        if (!join(path,root,"")) *path=0;
        if (desk_choose("Открыть файл",*file?file:path,types,name)==1 && *name) open_file(name);
    } else if (k==16) project_pick();
    else if (k==SET_TARGET) project_target();
    else if (k>=PROJECT_C && k<=PROJECT_ASM) project_new(k);
    else if (k==SAVE_ALL) { if (save_all(0)) project_sync(1); }
    else if (k==2) hide_tree=side?1:-1;
    else if (k==D2_F7 || k==D2_F5) project_build(k==D2_F5);
    else if (k==D2_F9) inspect_build();
    else if (k==OPEN_IMAGE) inspect_pick();
    else if (k==D2_F8 || k==SHOW_OUTPUT) toggle_panel(OUTPUT);
    else if (k==SHOW_ERRORS) toggle_panel(ERRORS);
    else if (k==SHOW_MATCHES) toggle_panel(MATCHES);
    else if (k==10) project_search(1);
    else if (k==FIND_PROJECT || (shift && k==6)) project_search(0);
    else if (k==21) definition_back();
    else if (k==12) {
        desk_event hint={DESK_KEY,12,1,0};
        assist_input(&hint);
    } else {
        unsigned was=revision;
        edit_command(k,shift);
        if (revision!=was && (k==19 || k==D2_F2 || k==D2_F4)) project_sync(1);
    }
    return 0;
}

static void toolbar(desk_view *v) {
    for (int i=0;i<MENU_VIEW;i++) tool(v,i+1,tabs[i].x,0,tabs[i].w,tabs[i].label,menu==i+1);
    if (width>=444) {
        desk_button(v,BUILD,width-173,0,94,"F7 Собрать");
        desk_button(v,RUN,width-77,0,77,"F5 Пуск");
        if (width>545 && *goal) {
            char text[64];
            trim_label(text,sizeof(text),goal,(width-460)/8);
            tool(v,TARGET,width-175-min(156,width-448),0,min(156,width-448),text,0);
        }
    } else if (width>=350) {
        desk_button(v,BUILD,width-77,0,37,"F7");
        desk_button(v,RUN,width-38,0,38,"F5");
    }
    desk_rect(v,0,21,width,1,DESK_EDGE);
}

static void documents(desk_view *v) {
    int room=page_room();
    if (room) desk_accept(v,types,room);
    else desk_accept(v,"D2",1);
    int w=min(142,(width-side-26)/page_count);
    for (int i=0;i<page_count;i++) {
        char name[32],text[64],leaf[52];
        const char *src=page_name(i,name);
        int dirty=page_dirty(i);
        if (dirty) v->features|=DESK_DIRTY;
        int x=side+i*w;
        if (w<54) snprintf(text,sizeof(text),"%d%s",i+1,dirty?"*":"");
        else {
            trim_label(leaf,sizeof(leaf),src,max(1,(w-29)/7-dirty));
            snprintf(text,sizeof(text),"%s%s",dirty?"*":"",leaf);
        }
        tool(v,TAB+i,x,23,w-19,text,i==active);
        tool(v,CLOSE_TAB+i,x+w-19,23,19,"×",i==active);
    }
    int x=side+page_count*w;
    if (page_count<PAGES) desk_button(v,ADD_TAB,x+1,23,23,"+");
    if (width-x>88) {
        int kind=file_kind(file);
        const char *s=status;
        if (!strcmp(s,"UTF-8")) {
            if (kind==KIND_LUA) s="Lua";
            else if (kind==KIND_ASM) s="D2IR";
            else if (kind==KIND_MAKE) s="Makefile";
            else s=kind==KIND_TEXT && *file?"Текст":"C";
        }
        char note[120];
        trim_label(note,sizeof(note),s,(width-x-42)/7);
        desk_add(v,DESK_LABEL,0,x+34,26,width-x-38,16,note,error_line?DESK_RED:DESK_SLATE);
    }
}

static void tab_hints(desk_view *v) {
    int w=min(142,(width-side-26)/page_count);
    for (int i=0;i<page_count && v->count<DESK_ITEMS;i++) {
        const char *path=page_path(i);
        if (*path) desk_hint(v,side+i*w,23,w-19,21,strlen(path)<sizeof(v->items[0].text)?path:pek_leaf(path));
    }
}

static int options_count(void) {
    int n=0;
    if (menu) while (options[menu-1][n].label) n++;
    return n;
}

static void popup(desk_view *v) {
    int mw=192,x=min(width-mw,tabs[menu-1].x),n=options_count();
    desk_rect(v,x,21,mw,n*21+2,DESK_NAVY);
    desk_rect(v,x+1,22,mw-2,n*21,DESK_PAPER);
    for (int i=0;i<n;i++) tool(v,OPTION+i,x+3,22+i*21,mw-6,options[menu-1][i].label,0);
}

int show(void) {
    if (inspecting()) return inspect_show();
    desk_view *v=&canvas.view;
    char title[80],name[32];
    snprintf(title,sizeof(title),"%s%s  -  Код",doc.dirty?"* ":"",page_name(active,name));
    desk_begin(v,title,width,height);
    desk_resize(v,288,214);
    v->features|=DESK_ON_CLOSE|DESK_ON_FOCUS|DESK_TRACK|DESK_TABS;
    int drawer=width<420 && hide_tree<0;
    side=hide_tree>0 || drawer || (!hide_tree && width<510)?0:min(216,width/4);
    toolbar(v);
    documents(v);
    panel_draw(v);
    edit_area(side,45,width-side,panel_y-45,1);
    bracket_colors();
    edit_view(colors);
    assist_update();
    int reserve=menu?options_count()+2:assist_items();
    if (drawer) side=192;
    project_draw(v,DESK_ITEMS-v->count-reserve);
    if (menu) popup(v);
    else assist_draw(v);
    if (!drawer && !menu) tab_hints(v);
    return desk_present(&canvas);
}

int handle(desk_event *e,const char *drop) {
    int k=e->value;
    if (e->kind==DESK_CLOSE) {
        inspect_close();
        return close_all();
    }
    if (e->kind==DESK_SIZE) {
        width=e->x;
        height=e->y;
    }
    if (e->kind==DESK_FOCUS && !k) menu=tracking=0;
    if (e->kind==DESK_DROP) {
        menu=tracking=0;
        open_file(drop);
        return 0;
    }
    if (inspecting()) { inspect_input(e); return 0; }
    if (assist_input(e)) return 0;
    if (e->kind==DESK_KEY) {
        if (menu && k==27) { menu=0; return 0; }
        if (width<420 && side) {
            hide_tree=0;
            if (k==27 || k==2) return 0;
        }
        menu=0;
        if (tab_key(e)) { project_sync(0); return 0; }
        if (move_cursor(k,e->x,e->y)) return 0;
        return action(k,e->y);
    }
    if (e->kind==DESK_CLICK || e->kind==DESK_DOUBLE) {
        tracking=0;
        if (k>=MENU_FILE && k<=MENU_VIEW) { menu=menu==k?0:k; return 0; }
        if (menu) {
            int command=k>=OPTION && k<OPTION+options_count()?options[menu-1][k-OPTION].action:0;
            menu=0;
            return command?action(command,0):0;
        }
        if (width<420 && side && e->y>=22) {
            if (e->x>=side || e->y>=height-21) hide_tree=0;
            else project_input(e);
            return 0;
        }
        if (k==ADD_TAB) { open_page(""); return 0; }
        if (k>=TAB && k<TAB+PAGES) { if (switch_page(k-TAB)) project_sync(0); return 0; }
        if (k>=CLOSE_TAB && k<CLOSE_TAB+PAGES && switch_page(k-CLOSE_TAB)) return action(23,0);
        if (k==BUILD || k==RUN) return action(k==BUILD?D2_F7:D2_F5,0);
        if (k==TARGET) return action(SET_TARGET,0);
    }
    if (project_input(e) || panel_input(e)) return 0;
    edit_pointer(e);
    return 0;
}

int main(void) {
    char arg[LINE];
    if (pek_argument(arg)<0 || !load("")) return 1;
    if (*arg) {
        if (!open_file(arg)) return 1;
        if (inspecting()) {
            char folder[LINE],path[LINE];
            if (!pek_path(path,arg)) {
                folder_of(folder,path);
                project_root(folder);
            }
        }
    } else project_sync(0);
    int rc=edit_run();
    inspect_close();
    return rc;
}
