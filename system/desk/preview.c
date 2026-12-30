#include "files.h"
#include "workspace.h"
#include "../os/picture.h"

enum { TEXT_LIMIT=8192, IMAGE_W=240, IMAGE_H=160 };

typedef struct {
    char data[TEXT_LIMIT+1];
    unsigned short start[TEXT_LIMIT+1];
    int lines,first;
} Text;

static struct {
    Window *owner;
    char path[LINE];
    unsigned size;
    int icon;
    const char *message;
    Text *text;
    desk_region image;
    unsigned char *pixels;
} preview;

static int width(void) { return 464+(W-640)/2; }
static int height(void) { return BAR-48; }
static int rows(void) { return (height()-76)/16; }

int preview_active(void) { return preview.owner!=NULL; }

void preview_end(Window *v) {
    if (v!=preview.owner) return;
    free(preview.text);
    free(preview.pixels);
    memset(&preview,0,sizeof(preview));
    dirty=1;
}

/* Index wrapped lines once. Scrolling and repainting never touch the disk. */
static const char *text_line(const char *s,char *out) {
    int col=0,limit=(width()-32)/8;
    /* Combining marks can have zero width. Bound code points as well as cells. */
    for (int i=0;i<limit && *s && *s!='\n' && *s!='\r';i++) {
        const char *next=s;
        int ch=utf8_get(&next);
        int n=ch=='\t'?4-col%4:cell_width(ch);
        if (col+n>limit) break;
        if (out) {
            if (ch=='\t') { memset(out,' ',n); out+=n; }
            else out+=utf8_put(out,ch);
        }
        col+=n;
        s=next;
    }
    if (out) *out=0;
    if (*s=='\r') s++;
    if (*s=='\n') s++;
    return s;
}

static const char *read_text(void) {
    Text *t=preview.text=malloc(sizeof(Text));
    if (!t) return problem(-12);
    FILE *file=fopen(preview.path,"rb");
    if (!file) return problem(FS_MISSING);
    unsigned n=fread(t->data,1,TEXT_LIMIT,file);
    fclose(file);
    if (n<preview.size && n<TEXT_LIMIT) return "Не удалось прочитать файл";
    if (!n) return "Файл пуст";
    t->data[n]=0;
    for (unsigned i=0;i<n;i++) {
        unsigned char c=t->data[i];
        if (c<32 && c!='\t' && c!='\n' && c!='\r') return "Нет просмотра для этого файла";
    }
    const char *s=t->data;
    if (n>=3 && !memcmp(s,"\xef\xbb\xbf",3)) s+=3;
    t->lines=t->first=0;
    while (*s) {
        t->start[t->lines++]=s-t->data;
        s=text_line(s,NULL);
    }
    return NULL;
}

static const char *read_picture(void) {
    desk_region *r=&preview.image;
    int rc=picture_read(r,NULL,preview.path);
    if (rc) return picture_error(rc);
    /* PNG has to inflate every scanline, even for a small preview. */
    if (is_png(preview.path) && r->original_w*r->original_h>524288)
        return "Большой PNG. Откройте в программе";
    r->maxw=IMAGE_W;
    r->maxh=IMAGE_H;
    preview.pixels=malloc(IMAGE_W*IMAGE_H);
    if (!preview.pixels) return problem(-12);
    rc=picture_read(r,preview.pixels,preview.path);
    return rc?picture_error(rc):NULL;
}

int can_preview(const Item *item) {
    const char *path=item->file.name;
    if (has_extension(path,"D2")) return 0;
    return item->icon==ICON_TEXT || item->icon==ICON_CODE || item->icon==ICON_TERM ||
           is_png(path) || has_extension(path,"bmp");
}

static void show(Window *v,int step) {
    char path[LINE];
    if (!preview_select(v,step,path)) { preview_end(v); return; }
    if (step && !strcmp(path,preview.path)) return;
    preview_end(v);
    Folder *f=v->state;
    Item *item=f->items+f->chosen;
    preview.owner=v;
    preview.icon=item->icon;
    preview.size=item->file.size;
    strcpy(preview.path,path);
    if (is_png(path) || has_extension(path,"bmp")) preview.message=read_picture();
    else if (can_preview(item)) preview.message=read_text();
    else preview.message="Нет просмотра для этого файла";
    dirty=1;
}

void preview_begin(Window *v) {
    cancel_drag();
    show(v,0);
}

static void draw_text(int x,int y,int w,int h) {
    Text *t=preview.text;
    char line[MAX_W/8*4+1];
    for (int i=0;i<rows() && i+t->first<t->lines;i++) {
        text_line(t->data+t->start[i+t->first],line);
        mono(x+14,y+33+i*16,line,INK,w-32,0);
    }
    scrollbar(x+w-9,y+28,h-66,t->lines,rows(),t->first);
}

int preview_track(int op,int x,int y) {
    Text *t=preview.text;
    if (!t || preview.message) return 0;
    int w=width(),h=height();
    return scroll_input(NULL,op,x,y,(W-w)/2+w-9,(BAR-h)/2+28,h-66,t->lines,rows(),&t->first);
}

void preview_draw(void) {
    int w=width(),h=height(),x=(W-w)/2,y=(BAR-h)/2;
    char title[FS_NAMES],info[96];
    short_name(title,leaf(preview.path),w-62);
    panel(x,y,w,h,FACE);
    heading(x,y,w,title);
    int image=!preview.message && preview.pixels;
    rect(x+1,y+25,w-2,h-60,image?NIGHT:CANVAS);
    snprintf(info,sizeof(info),"%u Б",preview.size);
    if (preview.message) {
        icon(x+w/2-16,y+h/2-36,preview.icon,0);
        middle(x+w/2,y+h/2+6,preview.message,SLATE,w-24);
    } else if (image) {
        desk_region *r=&preview.image;
        Viewport a=fit_view(w-18,h-76,r->w,r->h);
        bitmap(x+9+a.x,y+33+a.y,a.w,a.h,preview.pixels,r->w,r->h);
        snprintf(info,sizeof(info),"%d × %d    %u Б",r->original_w,r->original_h,preview.size);
    } else {
        draw_text(x,y,w,h);
        if (preview.size>TEXT_LIMIT) snprintf(info,sizeof(info),"Первые 8 КиБ из %u Б",preview.size);
    }
    int bar=y+h-28;
    button(x+8,bar,32,"←",0);
    button(x+44,bar,32,"→",0);
    label(x+87,bar+2,info,SLATE,w-197,0);
    button(x+w-101,bar,93,"Открыть",1);
}

void preview_input(int key,int x,int y) {
    Window *v=preview.owner;
    if (!key) {
        int w=width(),h=height();
        x-=(W-w)/2;
        y-=(BAR-h)/2;
        if (!inside(x,y,0,0,w,h) || inside(x,y,w-24,2,22,22)) key=27;
        else if (inside(x,y,8,h-28,32,21)) key=D2_LEFT_ARROW;
        else if (inside(x,y,44,h-28,32,21)) key=D2_RIGHT_ARROW;
        else if (inside(x,y,w-101,h-28,93,21)) key=13;
        else return;
    }
    if (key==27 || key==' ' || key==prefs.key[CLOSE_KEY]) preview_end(v);
    else if (key==13) {
        char path[LINE];
        int open=preview_select(v,0,path) && !strcmp(path,preview.path);
        preview_end(v);
        if (open) open_path(path);
    } else if (key==D2_LEFT_ARROW || key==D2_RIGHT_ARROW)
        show(v,key==D2_LEFT_ARROW?-1:1);
    else if (preview.text && !preview.message) {
        Text *t=preview.text;
        if (key==D2_UP_ARROW) t->first--;
        if (key==D2_DOWN_ARROW) t->first++;
        if (key==D2_PAGE_UP) t->first-=rows();
        if (key==D2_PAGE_DOWN) t->first+=rows();
        if (key==D2_HOME) t->first=0;
        if (key==D2_END) t->first=t->lines;
        t->first=clamp(t->first,0,max(0,t->lines-rows()));
        dirty=1;
    }
}
