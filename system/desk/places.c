#include "files.h"
#include <sys/stat.h>

static const char *const keys[]={"item1","item2","item3","item4","item5","item6","item7","item8",
                                "app1","app2","app3","app4","app5","app6","app7","app8"};
static const char folders[]="C:/home/config/folders.ini",recent[]="C:/home/config/recent.ini";
static char favorites[PLACES][LINE],documents[PLACES][LINE],apps[PLACES][FS_NAMES];
static int loaded;

static int absolute(const char *path) {
    return *path && d2_drive_index(*path)>=0 && path[1]==':' && path[2]=='/' &&
           !strchr(path+3,':') && !strchr(path,'\n') && !strchr(path,'\r');
}

static int document(const char *path) {
    return absolute(path) && *leaf(path) && !in_trash(path) && !file_matches(path,"d2 bat lnk pek");
}

static void read_recent(const char *key,const char *path) {
    for (int i=0;i<PLACES;i++) {
        if (!strcmp(key,keys[i]) && document(path)) strcpy(documents[i],path);
        if (!strcmp(key,keys[PLACES+i]) && strlen(path)<FS_NAMES) strcpy(apps[i],path);
    }
}

static void read_folder(const char *key,const char *path) {
    for (int i=0;i<PLACES;i++) if (!strcmp(key,keys[i]) && absolute(path)) strcpy(favorites[i],path);
}

static void load(void) {
    if (loaded || !system_drive) return;
    ini_load(folders,read_folder);
    ini_load(recent,read_recent);
    loaded=1;
}

static int save(int files) {
    const char *values[2*PLACES];
    for (int i=0;i<PLACES;i++) {
        values[i]=files?documents[i]:favorites[i];
        values[PLACES+i]=apps[i];
    }
    return ini_merge(files?recent:folders,keys,values,files?2*PLACES:PLACES);
}

const char *place_path(int files,int i) {
    load();
    return files?documents[i]:favorites[i];
}

void recent_document(const char *app,const char *path) {
    struct stat st;
    if (!system_drive || !document(path) || stat(path,&st) || (st.st_mode&0040000)) return;
    load();
    int i=0;
    while (i<PLACES-1 && strcasecmp(documents[i],path)) i++;
    if (!i && !strcmp(apps[0],app)) return;
    memmove(documents+1,documents,i*LINE);
    memmove(apps+1,apps,i*FS_NAMES);
    strcpy(documents[0],path);
    strcpy(apps[0],app);
    save(1);
}

void clear_recent(void) {
    memset(documents,0,sizeof(documents));
    memset(apps,0,sizeof(apps));
    int rc=save(1);
    if (rc) {
        ini_load(recent,read_recent);
        error_box(rc);
    }
}

void last_folder(const char *app,const char *initial,char *out) {
    strcpy(out,initial);
    if (*initial && initial[1]==':' && *leaf(initial)) return;
    load();
    for (int i=0;i<PLACES;i++) {
        if (!*documents[i] || strcasecmp(apps[i],app)) continue;
        const char *path=documents[i];
        int n=leaf(path)-path;
        if (n+strlen(initial)>=LINE) continue;
        char dir[LINE];
        memcpy(dir,path,n);
        dir[n]=0;
        struct stat st;
        if (stat(dir,&st) || !(st.st_mode&0040000)) continue;
        strcpy(out,dir);
        strcat(out,leaf(initial));
        return;
    }
}

int favorite(const char *path) {
    load();
    for (int i=0;i<PLACES;i++) if (*favorites[i] && !strcasecmp(path,favorites[i])) return i;
    return -1;
}

void toggle_favorite(const char *path) {
    int i=favorite(path);
    if (i>=0) favorites[i][0]=0;
    else {
        for (i=0;i<PLACES && *favorites[i];i++);
        if (i==PLACES) { message("В избранном уже 8 папок. Удалите одну клавишей Del."); return; }
        strcpy(favorites[i],path);
    }
    int rc=save(0);
    if (rc) {
        memset(favorites,0,sizeof(favorites));
        loaded=0;
        error_box(rc);
    }
}
