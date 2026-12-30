#include "files.h"
#include <sys/stat.h>

/* Share sorting, icons and media checks with the file manager. */
static Folder picker;
static char pick_types[LINE];
static int pick_list,folders;
static const char *pick_error;
enum { PICK_ROWS=7 };
static int resolve(Field *field,int program,int descend);

static void pick_dir(const char *path) {
    if (path!=picker.path) strcpy(picker.path,path);
    picker.first=0;
    picker.chosen=-1;
    pick_error=NULL;
    if (folders) pick_list=0;
    for (int i=0;i<VOLUMES;i++) picker.media[i]=d2_media_generation(i);
    read_dir(&picker);
}

void picker_begin(Field *field,const char *types) {
    char dir[LINE],title[LINE];
    folders=!strcmp(types,"/");
    strcpy(pick_types,types);
    picker.types=*pick_types?pick_types:NULL;
    const char *path=field->value,*name=leaf(path);
    if (folders && *path && path[1]==':') name=path+strlen(path);
    if (*path && path[1]==':' && name>path+2) {
        memcpy(dir,path,name-path);
        dir[name-path]=0;
        int n=strlen(dir);
        if (n>3 && (dir[n-1]=='/' || dir[n-1]=='\\')) dir[n-1]=0;
    } else if (d2_getcwd(dir,sizeof(dir))) strcpy(dir,system_drive?"C:/":"A:/");
    for (char *p=dir;*p;p++) if (*p=='\\') *p='/';
    if (d2_drive_index(*dir)>=0) dir[0]=d2_drive_letter(d2_drive_index(*dir));
    strcpy(title,name);
    if (name!=path && (path[1]!=':' || name<=path+2)) strcpy(title,path);
    input_set(field,title);
    pick_list=0;
    pick_dir(dir);
}

void picker_end(void) {
    release_items(&picker);
    memset(&picker,0,sizeof(picker));
}

void picker_draw(int x,int y,Field *field) {
    Folder *f=&picker;
    int left=15;
    for (int i=0;i<VOLUMES;i++) {
        if (!f->media[i]) continue;
        char disk[]={d2_drive_letter(i),':',0};
        button(x+left-3,y+32,36,disk,f->path[0]==*disk);
        left+=40;
    }
    int width=332-left;
    box(x+left,y+32,width,21,CANVAS,EDGE);
    path_label(x+left+6,y+34,width-12,f->path);
    button(x+338,y+32,66,"Вверх",0);
    box(x+12,y+60,392,144,CANVAS,pick_list?SEA:EDGE);
    if (f->error || !f->count)
        middle(x+208,y+120,f->error?problem(f->error):folders?"Нет вложенных папок":
               picker.types?"Нет подходящих файлов":"Папка пуста",SLATE,370);
    for (int i=0;i<PICK_ROWS && f->first+i<f->count;i++) {
        Item *e=f->items+f->first+i;
        int selected=f->first+i==f->chosen,row=y+62+20*i;
        if (selected) rect(x+14,row,380,20,pick_list?SELECT:FACE);
        int fg=selected && pick_list?LIGHT:INK;
        icon(x+20,row+2,e->icon,1);
        label(x+44,row+2,e->file.name,fg,244,0);
        char size[36];
        snprintf(size,sizeof(size),"%u Б",e->file.size);
        label(x+295,row+2,e->file.type==FS_DIR?"Папка":size,fg==LIGHT?LIGHT:SLATE,96,0);
    }
    scrollbar(x+395,y+63,138,f->count,PICK_ROWS,f->first);
    label(x+13,y+216,folders?"Папка":"Имя файла",INK,94,0);
    box(x+102,y+213,302,22,CANVAS,pick_list?EDGE:SEA);
    if (!pick_list) input_draw(field,x+107,y+216,292,INK,CANVAS);
    else mono(x+107,y+216,field->value,INK,292,0);
    if (pick_error) label(x+13,y+250,pick_error,22,162,0);
    else if (folders) label(x+13,y+250,"→  Открыть папку",SLATE,162,0);
    else if (*pick_types) button(x+12,y+248,164,picker.types?pick_types:"Все файлы",0);
}

static void pick_parent(void) {
    char *end=strrchr(picker.path,'/');
    if (!end || end==picker.path+2) picker.path[3]=0;
    else *end=0;
    pick_dir(picker.path);
}

static void pick_select(Field *field,int row) {
    pick_list=1;
    picker.chosen=clamp(row,0,picker.count-1);
    if (picker.chosen<0) return;
    if (picker.chosen<picker.first) picker.first=picker.chosen;
    if (picker.chosen>=picker.first+PICK_ROWS) picker.first=picker.chosen-PICK_ROWS+1;
    Item *item=picker.items+picker.chosen;
    if (folders || item->file.type==FS_FILE) input_set(field,item->file.name);
}

void picker_key(Field *field,int key) {
    pick_error=NULL;
    int i=picker.chosen;
    if (pick_list && folders && key==D2_RIGHT_ARROW) resolve(field,0,1);
    else if (key==6 && *pick_types && !folders) {
        picker.types=picker.types?NULL:pick_types;
        pick_dir(picker.path);
        pick_list=0;
    } else if (key==9) {
        if (pick_list) pick_list=0;
        else pick_select(field,max(0,i));
    } else if (key==D2_UP_ARROW || key==D2_DOWN_ARROW) pick_select(field,i+(key==D2_UP_ARROW?-1:1));
    else if (key==D2_PAGE_UP || key==D2_PAGE_DOWN) pick_select(field,i+(key==D2_PAGE_UP?-PICK_ROWS:PICK_ROWS));
    else if (key==D2_F5) pick_dir(picker.path);
    else if (pick_list && key==8) {
        pick_parent();
        if (folders) input_set(field,"");
    } else if (pick_list && (key==D2_HOME || key==D2_END)) pick_select(field,key==D2_HOME?0:picker.count-1);
    else {
        pick_list=0;
        picker.chosen=-1;
        input_key(field,key);
    }
}

void picker_scroll(int delta) {
    picker.first=clamp(picker.first-delta*3,0,max(0,picker.count-PICK_ROWS));
    dirty=1;
}

int picker_track(int op,int x,int y) {
    return scroll_input(NULL,op,x,y,395,63,138,picker.count,PICK_ROWS,&picker.first);
}

int picker_press(Field *field,int x,int y,int twice) {
    pick_error=NULL;
    int left=12;
    for (int i=0;i<VOLUMES;i++) {
        if (!picker.media[i]) continue;
        if (inside(x,y,left,32,36,21)) {
            char disk[]={d2_drive_letter(i),':','/',0};
            pick_dir(disk);
            if (folders) input_set(field,"");
            return 0;
        }
        left+=40;
    }
    if (*pick_types && !folders && inside(x,y,12,248,164,21)) picker_key(field,6);
    else if (inside(x,y,338,32,66,21)) {
        pick_parent();
        if (folders) input_set(field,"");
    } else if (inside(x,y,102,213,302,22)) {
        pick_list=0;
        field->selected=0;
        field->at=byte_at(field->value,(x-103)/8);
    } else if (inside(x,y,14,62,380,140)) {
        int i=picker.first+(y-62)/20;
        if (i>=picker.count) return 0;
        int again=twice && pick_list && picker.chosen==i;
        pick_select(field,i);
        if (again && folders) resolve(field,0,1);
        else if (again) return 1;
    }
    return 0;
}

static int resolve(Field *field,int program,int descend) {
    char full[LINE];
    const char *name=field->value;
    if (pick_list && picker.chosen>=0) name=picker.items[picker.chosen].file.name;
    if (!*name && folders) name=picker.path;
    if (!*name) { pick_error="Введите имя"; return 0; }
    int explicit=*name=='/' || *name=='\\' || name[1]==':';
    if (name[1]==':') strcpy(full,name);
    else if (explicit) {
        if (strlen(name)+2>=LINE) { pick_error="Длинный путь"; return 0; }
        memcpy(full,picker.path,2);
        strcpy(full+2,name);
    } else if (join_path(full,picker.path,name)) { pick_error="Длинный путь"; return 0; }
    int drive=d2_drive_index(*full);
    unsigned gen=drive<0?0:explicit?picker.media[drive]:picker.generation;
    if ((!explicit && picker.error) || !gen || d2_media_generation(drive)!=gen) {
        pick_dir(picker.path);
        pick_error="Проверьте диск";
        return 0;
    }
    struct stat s;
    if (!stat(full,&s) && (s.st_mode&0040000)) {
        if (program && package_main(full,field->value)) return 1;
        char cwd[LINE],dest[LINE];
        if (d2_getcwd(cwd,LINE)) strcpy(cwd,system_drive?"C:/":"A:/");
        if (change_dir(full)) { pick_error="Проверьте папку"; return 0; }
        int rc=d2_getcwd(dest,LINE);
        if (change_dir(cwd)) change_dir(system_drive?"C:/":"A:/");
        if (rc) { pick_error="Длинный путь"; return 0; }
        if (folders && !descend) { strcpy(field->value,dest); return 1; }
        pick_dir(dest);
        if (!pick_list) input_set(field,"");
        return 0;
    }
    if (folders) { pick_error="Проверьте папку"; return 0; }
    strcpy(field->value,full);
    return 1;
}

int picker_result(Field *field,int program) { return resolve(field,program,0); }
