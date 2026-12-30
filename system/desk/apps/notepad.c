#include "../edit/edit.h"

static int width=476,height=248,menu,hide_status;

const char *suggestion(void) { return "note.txt"; }

static int action(int k) {
    error_line=0;
    if (k==27 || k==23) return close_page();
    if (k==15) {
        char name[LINE];
        if (desk_choose("Открыть файл",file,"TXT INI CFG MD LOG",name)==1 && name[0]) open_page(name);
    } else if (k==D2_F8) hide_status=!hide_status;
    else edit_key(k);
    return 0;
}

static const struct { const char *label; int x,w; } tabs[]={
    {"Файл",0,47},{"Правка",48,61},{"Поиск",110,54},{"Вид",165,41}
};
static const struct { const char *label; int action; } options[][7]={
    {{"Новый       Ctrl+N",14},{"Открыть     Ctrl+O",15},{"Сохранить   Ctrl+S",19},
     {"Сохранить как   F4",D2_F4},{"Закрыть     Ctrl+W",23}},
    {{"Отменить    Ctrl+Z",26},{"Повторить   Ctrl+Y",25},{"Вырезать    Ctrl+X",24},{"Копировать  Ctrl+C",3},
     {"Вставить    Ctrl+V",22},{"Выделить всё Ctrl+A",1}},
    {{"Найти       Ctrl+F",6},{"Найти далее     F3",D2_F3},{"Заменить    Ctrl+R",18},{"К строке    Ctrl+G",7}},
    {{"Строка состояния",D2_F8}},
};

int show(void) {
    desk_view *v=&canvas.view;
    char title[80],pos[48],name[32];
    snprintf(title,sizeof(title),"%s%s  -  Блокнот",doc.dirty?"* ":"",page_name(active,name));
    desk_begin(v,title,width,height);
    desk_resize(v,288,154);
    v->features|=DESK_ON_CLOSE|DESK_ON_FOCUS|DESK_TRACK|(doc.dirty?DESK_DIRTY:0);
    int room=page_room();
    if (room) desk_accept(v,"TXT INI CFG APP MD LOG C H LUA BAT",room);
    v->features|=DESK_TABS;
    int w=min(142,(width-28)/page_count);
    for (int i=0;page_count>1 && i<page_count;i++) {
        const char *label=page_name(i,name);
        int dirty=page_dirty(i);
        if (dirty) v->features|=DESK_DIRTY;
        char text[64];
        if (w<56) snprintf(text,sizeof(text),"%d%s",i+1,dirty?"*":"");
        else snprintf(text,sizeof(text),"%s%s",dirty?"*":"",label);
        desk_control(v,DESK_MENU,TAB+i,i*w,22,w-20,text,i==active);
        const char *path=page_path(i);
        desk_hint(v,i*w,22,w-20,21,*path && strlen(path)<sizeof(v->items[0].text)?path:label);
        desk_control(v,DESK_MENU,CLOSE_TAB+i,(i+1)*w-20,22,20,"×",i==active);
        desk_hint(v,(i+1)*w-20,22,20,21,"Закрыть вкладку");
    }
    if (page_count<PAGES) {
        int x=page_count>1?w*page_count+2:width-26,y=page_count>1?22:0;
        desk_button(v,ADD_TAB,x,y,24,"+");
        desk_hint(v,x,y,24,21,"Новая вкладка  Ctrl+T");
    }
    int y=page_count>1?45:22;
    edit_area(0,y,width,height-y-(hide_status?0:20),0);
    edit_view(NULL);
    for (int i=0;i<4;i++) desk_control(v,DESK_MENU,i+1,tabs[i].x,0,tabs[i].w,tabs[i].label,menu==i+1);
    if (!hide_status) {
        snprintf(pos,sizeof(pos),"%d, %d     UTF-8",doc.number+1,doc.column+1);
        char note[48];
        const char *description=!strcmp(status,"UTF-8")?"Текст":status;
        int n=strlen(description);
        if (n>47) {
            n=47;
            while ((description[n]&192)==128) n--;
        }
        memcpy(note,description,n);
        note[n]=0;
        int right=width-83-7*max(0,(int)strlen(pos)-14);
        desk_add(v,DESK_LABEL,0,5,height-16,right-10,16,note,error_line?DESK_RED:DESK_SLATE);
        desk_label(v,right,height-16,pos,DESK_SLATE);
    }
    if (menu) {
        int mw=177;
        int x=min(width-mw,tabs[menu-1].x),n=0;
        while (options[menu-1][n].label) n++;
        desk_rect(v,x,21,mw,n*21+2,DESK_NAVY);
        desk_rect(v,x+1,22,mw-2,n*21,DESK_PAPER);
        for (int i=0;i<n;i++) desk_control(v,menu==4?DESK_CHECK:DESK_MENU,
            11+i,x+3,22+i*21,mw-6,options[menu-1][i].label,menu==4 && !hide_status);
    }
    return desk_present(&canvas);
}

int handle(desk_event *e,const char *drop) {
    int k=e->value;
    if (e->kind==DESK_CLOSE) return close_all();
    if (e->kind==DESK_DROP) {
        menu=tracking=0;
        open_page(drop);
        return 0;
    }
    if (e->kind==DESK_SIZE) {
        width=e->x;
        height=e->y;
    }
    if (e->kind==DESK_FOCUS && !k) menu=tracking=0;
    if (e->kind==DESK_KEY) {
        if (menu && k==27) { menu=0; return 0; }
        menu=0;
        if (tab_key(e) || move_cursor(k,e->x,e->y)) return 0;
        return action(k);
    }
    if (e->kind==DESK_CLICK || e->kind==DESK_DOUBLE) {
        tracking=0;
        if (k>=1 && k<=4) { menu=menu==k?0:k; return 0; }
        if (menu) {
            int which=menu-1;
            menu=0;
            if (k>=11 && k<=16 && options[which][k-11].label)
                return action(options[which][k-11].action);
            return 0;
        }
        if (k==ADD_TAB) { open_page(""); return 0; }
        if (k>=TAB && k<TAB+PAGES) { switch_page(k-TAB); return 0; }
        if (k>=CLOSE_TAB && k<CLOSE_TAB+PAGES && switch_page(k-CLOSE_TAB)) return close_page();
    }
    edit_pointer(e);
    return 0;
}

int main(void) {
    char arg[LINE];
    if (pek_argument(arg)<0 || !load(arg)) return 1;
    return edit_run();
}
