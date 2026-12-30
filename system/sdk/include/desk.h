#ifndef PEKA_DESK_H
#define PEKA_DESK_H

/* The application owns the document. The desktop keeps the last view. */
#include <d2_os.h>
#include <string.h>
#include <stddef.h>

enum {
    DESK_VERSION=4, DESK_ITEMS=56, DESK_EVENTS=16, DESK_LABEL=1, DESK_BUTTON, DESK_RECT, DESK_FIELD,
    DESK_CHECK, DESK_MENU, DESK_PROGRESS, DESK_MONO, DESK_ICON, DESK_BACKDROP, DESK_CAPTION, DESK_ACCEPT, DESK_HINT,
    DESK_DISK=1, DESK_BRUSH, DESK_ERASER, DESK_FILL, DESK_LINE, DESK_BOX, DESK_SELECTION, DESK_OVAL, DESK_PICKER,
    DESK_CLICK=1, DESK_KEY, DESK_WHEEL, DESK_FOCUS, DESK_SIZE, DESK_CLOSE,
    DESK_DRAG, DESK_RELEASE, DESK_DOUBLE, DESK_RESULT, DESK_MOVE, DESK_DROP, DESK_DROP_MAX=32,
    DESK_RESIZABLE=1, DESK_ON_FOCUS=2, DESK_ON_CLOSE=4, DESK_TRACK=8, DESK_DIRTY=16, DESK_ILLUSTRATION=32,
    DESK_INK=1, DESK_LIGHT=2, DESK_FACE=3, DESK_PAPER=4, DESK_EDGE=5, DESK_SLATE=7, DESK_NAVY=8,
    DESK_TEAL=9, DESK_FAINT=11, DESK_MINT=12, DESK_AMBER=19, DESK_RED=22, DESK_ACCENT=23,
    DESK_TEXT=1, DESK_BITMAP, DESK_CODE, DESK_PIXELS=24576, DESK_IMAGE_LIMIT=65536,
    DESK_QUESTION=0x3244514e, DESK_ALERT=1, DESK_CONFIRM, DESK_PROMPT, DESK_OPEN, DESK_SAVE, DESK_BUILD, DESK_RUN,
    DESK_CHANGES, DESK_REPLACE, DESK_OPEN_EDITOR, DESK_OPEN_PATH, DESK_TERMINAL, DESK_LAUNCH, DESK_DOCUMENT
};

typedef struct {
    unsigned short kind,id,x,y,w,h,color,value;
    char text[120];
} desk_item;

typedef struct {
    unsigned version,w,h,count,features,minw,minh,content;
    char title[80];
    desk_item items[DESK_ITEMS];
} desk_view;

/* A focused bitmap client may request the native 320x200 screen after input.
 * DESK_FOCUS advertises support in x. Esc always returns to the desktop. */
#define DESK_FULLSCREEN 64
#define DESK_TABS 128

/* DESK_KEY captures Ctrl in x and Shift in y at the time of the key event. */
typedef struct { int kind,value,x,y; } desk_event;
typedef struct { desk_event event; char path[256]; } desk_drop;

/* One optional rectangle behind the controls. Text selections use UTF-8 byte offsets.
 * DESK_CODE appends one color index per byte after the NUL terminator. Pixel data uses the
 * PekOS palette. */
typedef struct {
    desk_view view;
    int x,y,w,h,cols,rows,caret_x,caret_y;
    unsigned first,last,total,scroll,bytes;
    unsigned char data[DESK_PIXELS];
} desk_canvas;

typedef struct {
    unsigned magic,kind;
    char title[128],initial[256],second[256];
} desk_question;
typedef struct { desk_event event; char text[256],second[256]; } desk_response;
/* A nonempty second field requests the log with a DESK_BUILD or DESK_RUN reply. */
typedef struct { desk_response result; char log[8192]; } desk_build_result;

_Static_assert(offsetof(desk_view,items)+14*sizeof(desk_item)<=D2_PACKET,"desk_view");
_Static_assert(sizeof(desk_canvas)<=D2_CALL_MAX,"desk_canvas");

static inline void desk_begin(desk_view *v,const char *title,unsigned width,unsigned height) {
    v->version=DESK_VERSION;
    v->count=v->features=v->content=0;
    v->w=v->minw=width;
    v->h=v->minh=height;
    strncpy(v->title,title,sizeof(v->title)-1);
    v->title[sizeof(v->title)-1]=0;
}

static inline void desk_resize(desk_view *v,unsigned w,unsigned h) {
    v->features|=DESK_RESIZABLE;
    v->minw=w;
    v->minh=h;
}

static inline int desk_add(desk_view *v,int kind,int id,int x,int y,int w,int h,
                           const char *text,int color) {
    if (v->count>=DESK_ITEMS || x<0 || y<0 || w<=0 || h<=0 ||
        (unsigned)x>=v->w || (unsigned)y>=v->h || (unsigned)w>v->w-x || (unsigned)h>v->h-y ||
        (unsigned)id>65535 || ((unsigned)color>=48 && !(kind==DESK_RECT && color>=64 && color<=243)) ||
        strlen(text)>=sizeof(v->items[0].text)) return -22;
    desk_item *item=v->items+v->count++;
    item->kind=kind;
    item->id=id;
    item->x=x;
    item->y=y;
    item->w=w;
    item->h=h;
    item->color=color;
    item->value=0;
    strncpy(item->text,text,sizeof(item->text));
    return 0;
}

static inline int desk_label(desk_view *v,int x,int y,const char *text,int color) {
    return desk_add(v,DESK_LABEL,0,x,y,v->w-x,16,text,color);
}

static inline int desk_button(desk_view *v,int id,int x,int y,int width,const char *text) {
    return desk_add(v,DESK_BUTTON,id,x,y,width,21,text,DESK_FACE);
}

static inline int desk_rect(desk_view *v,int x,int y,int w,int h,int color) {
    return desk_add(v,DESK_RECT,0,x,y,w,h,"",color);
}

static inline int desk_control(desk_view *v,int kind,int id,int x,int y,int width,const char *text,int value) {
    int rc=desk_add(v,kind,id,x,y,width,21,text,DESK_FACE);
    if (!rc) v->items[v->count-1].value=value;
    return rc;
}

/* Separate extensions with spaces. Prefix exact names with '='. An empty list accepts any file. */
static inline int desk_accept(desk_view *v,const char *types,unsigned limit) {
    if (!limit || limit>DESK_DROP_MAX) return -22;
    return desk_control(v,DESK_ACCEPT,0,0,0,1,types,limit);
}

static inline int desk_hint(desk_view *v,int x,int y,int w,int h,const char *text) {
    return desk_add(v,DESK_HINT,0,x,y,w,h,text,0);
}

typedef struct { int x,y,h,last,thumb,start; } desk_scroll;

/* Painting and hit testing use the same track. The thumb has a two-pixel
 * margin on each side for grabbing it, including on narrow screens. */
static inline desk_scroll desk_track(int x,int y,int h,int total,int rows,int first) {
    desk_scroll s={.x=x,.y=y,.h=h};
    if (total<=rows || rows<=0 || h<=8) return s;
    s.last=total-rows;
    s.thumb=h*rows/total;
    if (s.thumb<8) s.thumb=8;
    if (first<0) first=0;
    if (first>s.last) first=s.last;
    s.start=(h-s.thumb)*first/s.last;
    return s;
}

static inline void desk_scrollbar(desk_view *v,desk_scroll s) {
    if (!s.last) return;
    desk_rect(v,s.x,s.y,6,s.h,DESK_FAINT);
    desk_rect(v,s.x,s.y+s.start,6,s.thumb,DESK_SLATE);
}

/* Keep one zero-initialized grip per scrollable control. */
static inline int desk_scrolling(desk_scroll s,const desk_event *e,int *grip,int *first) {
    int click=e->kind==DESK_CLICK || e->kind==DESK_DOUBLE;
    if (click || !s.last || e->kind==DESK_SIZE || e->kind==DESK_KEY ||
        e->kind==DESK_RELEASE || e->kind==DESK_FOCUS) *grip=0;
    if (!s.last) return 0;
    int pos=e->y-s.y;
    if (click) {
        if (e->x<s.x-2 || e->x>=s.x+8 || pos<0 || pos>=s.h) return 0;
        if (pos>=s.start && pos<s.start+s.thumb) {
            *grip=pos-s.start+1;
            return 1;
        }
        *grip=1+s.thumb/2;
    } else if (e->kind!=DESK_DRAG || !*grip) return 0;
    pos-=*grip-1;
    int span=s.h-s.thumb;
    *first=pos<=0?0:pos>=span?s.last:(pos*s.last+span/2)/span;
    return 1;
}

/* Omit unused items when sending short forms. */
static inline int desk_send(const void *p,unsigned bytes) {
    int rc;
    while ((rc=d2_post(0,p,bytes))==-16) d2_sleep_ms(4);
    return rc;
}

static inline int desk_show(const desk_view *v) {
    if (v->content || v->count>DESK_ITEMS) return -22;
    return desk_send(v,offsetof(desk_view,items)+v->count*sizeof(desk_item));
}

static inline int desk_present(const desk_canvas *c) {
    if (!c->view.content || c->bytes>DESK_PIXELS) return -22;
    return desk_send(c,offsetof(desk_canvas,data)+c->bytes);
}

/* Upload large bitmaps in chunks. Present only complete frames. */
static inline int desk_bitmap(desk_canvas *c,const unsigned char *pixels) {
    if (c->cols<1 || c->rows<1 || c->cols>DESK_IMAGE_LIMIT/c->rows) return -22;
    unsigned n=c->cols*c->rows;
    c->view.content=DESK_BITMAP;
    for (unsigned pos=0;pos<n;pos+=DESK_PIXELS) {
        c->first=pos;
        c->bytes=n-pos>DESK_PIXELS?DESK_PIXELS:n-pos;
        memcpy(c->data,pixels+pos,c->bytes);
        int rc=desk_present(c);
        if (rc<0) return rc;
    }
    return 0;
}

typedef struct {
    union { desk_drop drop; desk_event list[DESK_EVENTS]; } data;
    int pending,ack,at,total;
} desk_input;

/* Dialogs and polling must share one queue across translation units. */
static inline desk_input *desk_packet(void) {
#ifdef DESK_SHARED_INPUT
    extern desk_input DESK_SHARED_INPUT;
    return &DESK_SHARED_INPUT;
#else
    static desk_input packet;
    return &packet;
#endif
}

/* Copy the path before polling again. DESK_DROP carries the one-based index
 * in value, the batch size in x and the media generation in y. */
static inline const char *desk_drop_path(void) { return desk_packet()->data.drop.path; }

static inline desk_event *desk_events(int *remaining) {
    desk_input *packet=desk_packet();
    if (!remaining) { packet->total=packet->at=0; return NULL; }
    /* Polling again releases the current path. A dialog opened by its
     * handler must not consume the next file in the batch. */
    if (packet->ack) {
        int rc=d2_post(0,&packet->data.drop.event,sizeof(desk_event));
        if (rc) { *remaining=rc==-16?0:rc; return NULL; }
        packet->ack=0;
    }
    if (packet->at==packet->total) {
        int n=packet->pending?(int)sizeof(desk_drop):d2_receive(0,&packet->data,sizeof(packet->data));
        packet->pending=0;
        if (n<=0) { *remaining=n; return NULL; }
        if (n==sizeof(desk_drop)) {
            desk_drop *drop=&packet->data.drop;
            if (drop->event.kind!=DESK_DROP || drop->path[255]) { *remaining=-22; return NULL; }
            packet->ack=drop->event.value<drop->event.x;
            *remaining=1;
            return &drop->event;
        }
        if (n%sizeof(desk_event)) { *remaining=-22; return NULL; }
        packet->total=n/sizeof(desk_event);
        packet->at=0;
    }
    *remaining=packet->total-packet->at;
    return packet->data.list+packet->at++;
}

/* Nonblocking. Returns 1 for an event and 0 for an empty queue. */
static inline int desk_poll(desk_event *e) {
    int n;
    desk_event *event=desk_events(&n);
    if (!event) return n;
    *e=*event;
    return 1;
}

static inline int desk_exchange(const desk_question *q,void *reply,unsigned capacity) {
    desk_response *answer=reply;
    if (capacity<sizeof(*answer)) return -22;
    int rc=desk_send(q,sizeof(*q));
    if (rc<0) return rc;
    desk_events(NULL);
    for (;;) {
        int n=d2_receive(0,reply,capacity);
        if (n<0) return n;
        if (!n) { d2_sleep_ms(12); continue; }
        if (n==sizeof(desk_drop) && answer->event.kind==DESK_DROP) {
            desk_input *packet=desk_packet();
            memcpy(&packet->data.drop,answer,n);
            packet->pending=1;
            continue;
        }
        if (n<(int)sizeof(*answer) || answer->event.kind!=DESK_RESULT) continue;
        answer->text[255]=answer->second[255]=0;
        return answer->event.value;
    }
}

/* Up to 255 bytes. Only the requesting application waits for the dialog. */
static inline int desk_form(unsigned kind,const char *title,const char *value,char *out,char *second) {
    desk_question q={.magic=DESK_QUESTION,.kind=kind};
    if (strlen(title)>=sizeof(q.title) || (value && strlen(value)>=sizeof(q.initial))) return -36;
    strcpy(q.title,title);
    if (value) strcpy(q.initial,value);
    if (second) {
        if (strlen(second)>=sizeof(q.second)) return -36;
        strcpy(q.second,second);
    }
    desk_response answer;
    int rc=desk_exchange(&q,&answer,sizeof(answer));
    if (rc<0) return rc;
    if (out) strcpy(out,answer.text);
    if (second) strcpy(second,answer.second);
    return rc;
}

static inline int desk_ask(unsigned kind,const char *title,const char *value,char *out) {
    return desk_form(kind,title,value,out,NULL);
}

/* Use "/" for directories, or the same filter as desk_accept for files. */
static inline int desk_choose(const char *title,const char *path,const char *types,char *out) {
    char filter[256];
    if (strlen(types)>=sizeof(filter)) return -36;
    strcpy(filter,types);
    return desk_form(DESK_OPEN,title,path,out,filter);
}

/* Notify Desk only after a document has been read or saved successfully. */
static inline int desk_document(const char *path) {
    desk_question q={.magic=DESK_QUESTION,.kind=DESK_DOCUMENT,.title="Document"};
    if (strlen(path)>=sizeof(q.initial)) return -36;
    strcpy(q.initial,path);
    return desk_send(&q,sizeof(q));
}

/* Desktop requests must originate from a key or button event. */
static inline int desk_open(const char *path) {
    return desk_ask(DESK_OPEN_PATH,"Открыть",path,NULL);
}

static inline int desk_terminal(const char *command) {
    return desk_ask(DESK_TERMINAL,"Терминал",command,NULL);
}

static inline int desk_launch(const char *program,const char *args) {
    char text[256];
    if (args && strlen(args)>=sizeof(text)) return -36;
    strcpy(text,args?args:"");
    return desk_form(DESK_LAUNCH,"Запустить",program,NULL,text);
}

/* Return 1 to save, 0 to discard or -1 to resume editing. */
static inline int desk_changes(const char *question) {
    char answer[256];
    if (desk_ask(DESK_CHANGES,question,"",answer)!=1) return -1;
    return strcmp(answer,"discard")!=0;
}
#endif
