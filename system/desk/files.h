#ifndef DESK_FILES_H
#define DESK_FILES_H
#include "ui.h"

typedef struct {
    d2_dirent file;
    int icon,marked,app;
    char *caption;
    char *parent;
} Item;

enum { VISITS=12 };

typedef struct Folder {
    struct Folder *prev,*next;
    Item *items;
    const char *types;
    int count,allocated,chosen,first,list,disks,error,stale;
    int sort,descending,anchor,marked;
    unsigned capacity,generation,free_entries,revision,checked,media[VOLUMES];
    char path[LINE],pattern[LINE],original[LINE];
    char history[VISITS][LINE];
    int current,last;
    int bin,preview;
} Folder;

enum { TAB_Y=56, TAB_H=22 };

static inline int tab_height(const Folder *f) { return f->prev || f->next?TAB_H:0; }
static inline int plus_x(const Window *v) { return v->w-(((Folder *)v->state)->bin?32:70); }

Folder *first_tab(Folder *f);
void activate_tab(Window *v,Folder *f);
void free_folder(Folder *f);
void release_items(Folder *f);
void read_dir(Folder *f);
void new_tab(Window *v,const char *path);
int can_reopen(void);
void reopen_tab(Window *v);
enum { PLACES=8 };
const char *place_path(int recent,int i);
int favorite(const char *path);
void toggle_favorite(const char *path);
void clear_recent(void);
void draw_tabs(Window *v);
void press_tab(Window *v,int x);
int can_preview(const Item *item);
int preview_select(Window *v,int step,char *path);
void preview_begin(Window *v);
void preview_end(Window *v);
#endif
