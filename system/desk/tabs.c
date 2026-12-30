#include "files.h"

enum { MAX_TABS=6 };
static Folder *closed;

Folder *first_tab(Folder *f) {
    while (f->prev) f=f->prev;
    return f;
}

static int tab_count(Folder *f) {
    int count=0;
    for (f=first_tab(f);f;f=f->next) count++;
    return count;
}

static void insert_tab(Window *v,Folder *tab) {
    Folder *f=v->state;
    tab->stale=1;
    tab->prev=f;
    tab->next=f->next;
    if (tab->next) tab->next->prev=tab;
    f->next=tab;
    activate_tab(v,tab);
}

int can_reopen(void) { return closed!=NULL; }

void reopen_tab(Window *v) {
    if (!closed || tab_count(v->state)>=MAX_TABS) return;
    Folder *tab=closed;
    closed=NULL;
    if (!tab->disks && d2_media_generation(d2_drive_index(*tab->path))!=tab->generation)
        tab->disks=1;
    insert_tab(v,tab);
}

void new_tab(Window *v,const char *path) {
    Folder *f=v->state;
    if (tab_count(f)>=MAX_TABS) return;
    Folder *tab=calloc(1,sizeof(Folder));
    if (!tab) { error_box(-12); return; }
    strcpy(tab->path,path?path:f->path);
    strcpy(tab->history[0],tab->path);
    tab->disks=!path && f->disks;
    tab->list=f->list;
    tab->sort=f->sort;
    tab->descending=f->descending;
    tab->chosen=-1;
    insert_tab(v,tab);
}

static void remove_tab(Window *v,Folder *f) {
    Folder *next=f->next?f->next:f->prev;
    if (f->prev) f->prev->next=f->next;
    if (f->next) f->next->prev=f->prev;
    if (v->state==f) v->state=next;
    free(closed);
    closed=f;
    release_items(closed);
    activate_tab(v,v->state);
}

int close_tab(Window *v) {
    Folder *f=v->state;
    if (!tab_height(f)) return 0;
    remove_tab(v,f);
    return 1;
}

static int tab_width(Window *v,int count) { return min(144,(v->w-12)/count); }

void draw_tabs(Window *v) {
    Folder *active=v->state;
    int count=tab_count(active);
    int x=v->x+plus_x(v),y=v->y+30,color=count<MAX_TABS?INK:SHADE;
    if (count<MAX_TABS) tile(x,y,24,22,CANVAS,2);
    rect(x+7,y+10,11,2,color);
    rect(x+12,y+5,2,12,color);
    if (count==1) return;

    int w=tab_width(v,count);
    x=v->x+6;
    y=v->y+TAB_Y;
    for (Folder *f=first_tab(active);f;f=f->next,x+=w) {
        const char *name=f->disks?"Компьютер":f->bin?"Корзина":strlen(f->path)<=3?f->path:leaf(f->path);
        char title[FS_NAMES];
        short_name(title,name,w-28);
        tile(x,y,w-2,TAB_H,f==active?CANVAS:FAINT,2);
        if (f==active) rect(x+1,y,w-4,2,ACCENT);
        label(x+6,y+3,title,INK,w-28,0);
        line(x+w-16,y+8,x+w-10,y+14,SLATE);
        line(x+w-16,y+14,x+w-10,y+8,SLATE);
    }
}

void press_tab(Window *v,int x) {
    Folder *f=v->state;
    int w=tab_width(v,tab_count(f));
    x-=6;
    if (x<0) return;
    for (f=first_tab(f);f;f=f->next,x-=w) {
        if (x>=w) continue;
        if (x>=w-22) remove_tab(v,f);
        else activate_tab(v,f);
        return;
    }
}
