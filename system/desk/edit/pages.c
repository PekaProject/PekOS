#include "edit.h"

Document doc;
desk_input editor_input;
desk_canvas canvas;
char file[LINE],buffer[D2_CALL_MAX+1];
static char needle[LINE],substitute[LINE],original[D2_CALL_MAX+1];
static int original_size,bom,crlf;
int active,page_count=1,anchor,tracking,error_line;
const char *status="UTF-8";
unsigned revision;

typedef struct { int offset,at,removed,inserted,caret,mark; } Change;
enum { HISTORY=128 };
static Change changes[HISTORY];
/* Replacing the whole document needs space for both versions. */
static char history[2*D2_CALL_MAX];
static int cursor,count;
static unsigned generation;

/* Only the active tab needs a line index and full-size buffers. */
typedef struct {
    char name[LINE];
    char *data;
    int dirty,len,caret,mark,top,left,bytes,bom,crlf,count,cursor,history,follow,backup;
    unsigned generation;
} Page;
static Page pages[PAGES];

static void set_text(const char *text,int n) {
    doc_init(&doc,text,n);
    doc.tab_width=TAB_WIDTH;
}

int edit_gutter(void) { return canvas.view.content==DESK_CODE?(doc.lines>9999?48:38):0; }
static int columns(void) { return max(1,(canvas.w-22-edit_gutter())/8); }
static int rows(void) { return max(1,(canvas.h-22)/17); }
void scroll(void) { doc_scroll(&doc,columns(),rows()); }
static int in_view(void) { return doc.number>=doc.top && doc.number<doc.top+rows(); }

int page_room(void) { return PAGES-page_count+(!*file && !doc.dirty && !doc.len); }
int page_dirty(int i) { return i==active?doc.dirty:pages[i].dirty; }
const char *page_path(int i) { return i==active?file:pages[i].name; }

const char *page_text(int i,int *len) {
    *len=i==active?doc.len:pages[i].len;
    return i==active?doc.text:pages[i].data;
}

const char *page_name(int i,char *name) {
    const char *path=page_path(i);
    if (*path) return pek_leaf(path);
    if (page_count==1) return "Без имени";
    snprintf(name,32,"%d. Без имени",i+1);
    return name;
}

static int discard(void) {
    if (!doc.dirty) return 1;
    char title[128],name[32];
    if (page_count>1 && show()<0) return 0;
    snprintf(title,sizeof(title),"Сохранить изменения?\n%s",page_name(active,name));
    int action=desk_changes(title);
    if (action<=0) return !action;
    save(0);
    return !doc.dirty;
}

int decode_text(char *text,int size,int *bom_size,int *has_crlf) {
    int start=size>=3 && !memcmp(text,"\xef\xbb\xbf",3)?3:0;
    int n=0,windows=0;
    for (int i=start;i<size;i++) {
        if (text[i]=='\r') {
            if (i+1<size && text[i+1]=='\n') { i++; windows=1; }
            text[n++]='\n';
        } else text[n++]=text[i];
    }
    text[n]=0;
    if (bom_size) *bom_size=start;
    if (has_crlf) *has_crlf=windows;
    return n;
}

int load(const char *name) {
    int n=0;
    unsigned serial=0;
    char path[LINE]={0};
    if (*name) {
        n=pek_path(path,name);
        if (!n) n=pek_read(path,&serial,buffer);
        if (n<0) { alert(n==-36?"Размер документа превышает 32 КиБ":problem(n)); return 0; }
        if (memchr(buffer,0,n)) { alert("Файл содержит двоичные данные"); return 0; }
    }
    strcpy(file,path);
    if (*file) desk_document(file);
    generation=serial;
    original_size=n;
    memcpy(original,buffer,n);
    n=decode_text(buffer,n,&bom,&crlf);
    set_text(buffer,n);
    anchor=0;
    count=cursor=error_line=0;
    revision++;
    status="UTF-8";
    return 1;
}

static int encoded_length(void) {
    return bom+doc.len+(crlf?doc.lines-1:0);
}

static int unchanged(void) {
    if (encoded_length()!=original_size) return 0;
    if (!crlf) return !memcmp(doc.text,original+bom,doc.len);
    int j=bom;
    for (int i=0;i<doc.len;i++) {
        if (doc.text[i]=='\n' && original[j++]!='\r') return 0;
        if (doc.text[i]!=original[j++]) return 0;
    }
    return 1;
}

int save(int ask) {
    if (encoded_length()>D2_CALL_MAX) { alert("Размер документа превышает 32 КиБ"); return 0; }
    char target[LINE];
    unsigned serial=generation;
    int ok=desk_save_target(target,file,suggestion(),ask,&serial,original,original_size,buffer);
    if (ok<=0) { if (ok<0) alert(problem(ok)); return 0; }
    for (int i=0;i<page_count;i++) if (i!=active && !strcasecmp(target,pages[i].name)) {
        alert("Этот файл открыт в другой вкладке");
        return 0;
    }
    int n=bom;
    memcpy(buffer,original,bom);
    for (int i=0;i<doc.len;i++) {
        if (crlf && doc.text[i]=='\n') buffer[n++]='\r';
        buffer[n++]=doc.text[i];
    }
    int err=d2_request(D2_SAVE,0,0,0,buffer,n,0);
    if (err<0) { alert(problem(err)); return 0; }
    generation=serial;
    revision++;
    strcpy(file,target);
    desk_document(file);
    original_size=n;
    memcpy(original,buffer,n);
    doc.dirty=0;
    status="Записано";
    return 1;
}

static int park(void) {
    int n=0;
    if (count) {
        Change *last=changes+count-1;
        n=last->offset+last->removed+last->inserted;
    }
    int backup=original_size!=doc.len || memcmp(original,doc.text,doc.len)?original_size:0;
    char *data=malloc(1+doc.len+backup+count*sizeof(Change)+n);
    if (!data) { alert("Мало памяти. Сохраните и закройте текущую вкладку."); return 0; }
    Page *p=pages+active;
    *p=(Page){.data=data,.dirty=doc.dirty,.len=doc.len,.caret=doc.caret,.mark=anchor,
              .top=doc.top,.left=doc.left,.bytes=original_size,.bom=bom,.crlf=crlf,.count=count,
              .cursor=cursor,.history=n,.generation=generation,.follow=in_view(),.backup=backup};
    strcpy(p->name,file);
    memcpy(data,doc.text,doc.len+1);
    data+=doc.len+1;
    memcpy(data,original,backup);
    data+=backup;
    memcpy(data,changes,count*sizeof(Change));
    memcpy(data+count*sizeof(Change),history,n);
    return 1;
}

static void resume_page(int index) {
    Page *p=pages+index;
    active=index;
    char *data=p->data;
    strcpy(file,p->name);
    set_text(data,p->len);
    doc.caret=p->caret;
    doc.dirty=p->dirty;
    doc.top=p->top;
    doc.left=p->left;
    anchor=p->mark;
    original_size=p->bytes;
    bom=p->bom;
    crlf=p->crlf;
    generation=p->generation;
    count=p->count;
    cursor=p->cursor;
    memcpy(original,data+(p->backup?doc.len+1:0),original_size);
    data+=doc.len+1+p->backup;
    memcpy(changes,data,count*sizeof(Change));
    memcpy(history,data+count*sizeof(Change),p->history);
    free(p->data);
    p->data=NULL;
    revision++;
    error_line=0;
    tracking=0;
    status="UTF-8";
    scroll();
    if (!p->follow) doc.top=min(p->top,max(0,doc.lines-rows()));
}

int switch_page(int index) {
    if (index==active) return 1;
    if (index<0 || index>=page_count || !park()) return 0;
    resume_page(index);
    return 1;
}

int open_page(const char *name) {
    if (*name) {
        char path[LINE];
        if (!pek_path(path,name)) {
            for (int i=0;i<page_count;i++) if (!strcasecmp(path,page_path(i))) return switch_page(i);
        }
        if (!*file && !doc.dirty && !doc.len) return load(name);
    }
    if (page_count==PAGES) { alert("Уже открыто 6 вкладок"); return 0; }
    if (!park()) return 0;
    if (!load(name)) { free(pages[active].data); pages[active].data=NULL; return 0; }
    active=page_count++;
    tracking=0;
    return 1;
}

int close_page(void) {
    if (!discard()) return 0;
    if (page_count==1) return 1;
    page_count--;
    memmove(pages+active,pages+active+1,(page_count-active)*sizeof(Page));
    pages[page_count]=(Page){0};
    resume_page(min(active,page_count-1));
    return 0;
}

int close_all(void) {
    for (int i=0;i<page_count;i++) if (page_dirty(i)) {
        if (!switch_page(i) || !discard()) return 0;
    }
    return 1;
}

static void apply(int at,int old,const char *src,int bytes,int caret,int mark) {
    int n=doc.len-old+bytes,top=doc.top,left=doc.left;
    memmove(doc.text+at+bytes,doc.text+at+old,doc.len-at-old);
    if (bytes) memcpy(doc.text+at,src,bytes);
    set_text(doc.text,n);
    doc.top=min(top,max(0,doc.lines-rows()));
    doc.left=left;
    doc.dirty=!unchanged();
    doc.caret=caret;
    anchor=mark;
    revision++;
    scroll();
}

int change(int a,int b,const char *src,int bytes) {
    int n=doc.len-(b-a)+bytes;
    if (n>D2_CALL_MAX) { status="Предел 32 КиБ"; return 0; }
    if (a==b && !bytes) return 1;
    count=cursor;
    int pos=0,space=b-a+bytes;
    if (count) {
        Change *last=changes+count-1;
        pos=last->offset+last->removed+last->inserted;
    }
    if (count==HISTORY || pos+space>(int)sizeof(history)) {
        int i=0;
        while (i<count && (count-i==HISTORY || pos+space-changes[i].offset>(int)sizeof(history))) i++;
        int drop=i<count?changes[i].offset:pos;
        pos-=drop;
        memmove(history,history+drop,pos);
        count-=i;
        memmove(changes,changes+i,count*sizeof(Change));
        for (i=0;i<count;i++) changes[i].offset-=drop;
    }
    changes[count++]=(Change){pos,a,b-a,bytes,doc.caret,anchor};
    cursor=count;
    memcpy(history+pos,doc.text+a,b-a);
    if (bytes) memcpy(history+pos+(b-a),src,bytes);
    apply(a,b-a,src,bytes,a+bytes,a+bytes);
    return 1;
}

void replace(const char *src,int bytes) { change(start(),end(),src,bytes); }

static void restore(int redo) {
    if (redo && cursor<count) {
        Change *h=changes+cursor++;
        int after=h->at+h->inserted;
        apply(h->at,h->removed,history+h->offset+h->removed,h->inserted,after,after);
    } else if (!redo && cursor>0) {
        Change *h=changes+--cursor;
        apply(h->at,h->inserted,history+h->offset,h->removed,h->caret,h->mark);
    }
}

static void selected_text(void) {
    int a=start(),n=end()-a;
    if (!n || n>=LINE || memchr(doc.text+a,'\n',n)) return;
    memcpy(needle,doc.text+a,n);
    needle[n]=0;
}

static void find(int again) {
    if (!again || !needle[0]) {
        char text[LINE];
        if (!again) selected_text();
        if (desk_ask(DESK_PROMPT,"Найти в документе",needle,text)!=1 || !text[0]) return;
        strcpy(needle,text);
    }
    char *match=strstr(doc.text+end(),needle);
    if (!match) match=strstr(doc.text,needle);
    if (!match) { status="Текст не найден"; return; }
    anchor=match-doc.text;
    doc.caret=anchor+strlen(needle);
    scroll();
}

static void substitute_text(void) {
    char text[LINE];
    selected_text();
    for (;;) {
        int mode=desk_form(DESK_REPLACE,"Найти и заменить",needle,text,substitute);
        if (mode<1 || !text[0]) return;
        strcpy(needle,text);
        int n=strlen(needle),m=strlen(substitute);
        if (mode==3) {
            const char *from=doc.text,*pos;
            int at=0,total=0;
            while ((pos=strstr(from,needle))) {
                int size=pos-from;
                if (at+size+m>D2_CALL_MAX) { status="Предел 32 КиБ"; return; }
                memcpy(buffer+at,from,size);
                memcpy(buffer+at+size,substitute,m);
                at+=size+m;
                from=pos+n;
                total++;
            }
            if (!total) { status="Текст не найден"; return; }
            int tail=doc.text+doc.len-from;
            if (at+tail>D2_CALL_MAX) { status="Предел 32 КиБ"; return; }
            memcpy(buffer+at,from,tail);
            change(0,doc.len,buffer,at+tail);
            static char label[48];
            snprintf(label,sizeof(label),"Заменено %d",total);
            status=label;
            return;
        }
        if (mode==2 && end()-start()==n && !memcmp(doc.text+start(),needle,n))
            if (!change(start(),end(),substitute,m)) return;
        status="UTF-8";
        find(1);
        if (strcmp(status,"UTF-8") || show()<0) return;
    }
}

static void go_line(void) {
    char value[LINE],*tail;
    snprintf(value,sizeof(value),"%d",doc.number+1);
    if (desk_ask(DESK_PROMPT,"Перейти к строке",value,value)!=1) return;
    int line=strtol(value,&tail,10);
    if (*tail || line<1 || line>doc.lines) { status="Нет такой строки"; return; }
    doc.caret=anchor=doc.first[line-1];
    scroll();
}

int word_at(int pos) {
    unsigned c=(unsigned char)doc.text[pos];
    return (c>='a' && c<='z') || (c>='A' && c<='Z') || (c>='0' && c<='9') || c=='_' || c>=128;
}

int move_cursor(int k,int ctrl,int shift) {
    if (k<D2_LEFT_ARROW || k>D2_PAGE_DOWN || k==D2_DELETE) return 0;
    int pos=doc.caret;
    if (ctrl && k==D2_HOME) doc.caret=0;
    else if (ctrl && k==D2_END) doc.caret=doc.len;
    else if (ctrl && k==D2_LEFT_ARROW) {
        while (pos && !word_at(pos-1)) pos--;
        while (pos && word_at(pos-1)) pos--;
        doc.caret=pos;
    } else if (ctrl && k==D2_RIGHT_ARROW) {
        while (pos<doc.len && word_at(pos)) pos++;
        while (pos<doc.len && !word_at(pos)) pos++;
        doc.caret=pos;
    } else if (!shift && anchor!=pos && (k==D2_LEFT_ARROW || k==D2_RIGHT_ARROW)) {
        doc.caret=k==D2_LEFT_ARROW?start():end();
    } else doc_key(&doc,k,rows());
    if (!shift) anchor=doc.caret;
    error_line=0;
    status="UTF-8";
    scroll();
    return 1;
}

int tab_key(const desk_event *e) {
    int k=e->value;
    if (!e->x || (k!=9 && k!=D2_PAGE_UP && k!=D2_PAGE_DOWN)) return 0;
    int back=k==D2_PAGE_UP || (k==9 && e->y);
    switch_page((active+(back?-1:1)+page_count)%page_count);
    return 1;
}

void edit_key(int k) {
    error_line=0;
    status="UTF-8";
    if (k==19 || k==D2_F2 || k==D2_F4) save(k==D2_F4);
    else if (k==14 || k==20) open_page("");
    else if (k==6 || k==D2_F3) find(k==D2_F3);
    else if (k==18) substitute_text();
    else if (k==7) go_line();
    else if (k==1) { anchor=0; doc.caret=doc.len; scroll(); }
    else if (k==3 || k==24) {
        if (start()!=end()) {
            int rc=d2_clip_set(doc.text+start(),end()-start());
            if (rc<0) { alert(problem(rc)); return; }
            if (k==24) replace("",0);
        }
    } else if (k==22) {
        int n=d2_clip_get(buffer,D2_CALL_MAX);
        if (n<0) alert(problem(n));
        else if (n && !memchr(buffer,0,n)) {
            int m=0;
            for (int i=0;i<n;i++) if (buffer[i]!='\r') buffer[m++]=buffer[i];
            replace(buffer,m);
        }
    } else if (k==26 || k==25) restore(k==25);
    else if (k==8 || k==D2_DELETE) {
        int a=start(),b=end();
        if (a==b) {
            if (k==8 && a>0) { do a--; while (a && (doc.text[a]&192)==128); }
            if (k==D2_DELETE && b<doc.len) { do b++; while (b<doc.len && (doc.text[b]&192)==128); }
        }
        change(a,b,"",0);
    } else if (k==9 || k==13 || (k>=32 && k<=0x10ffff)) {
        char bytes[TAB_WIDTH]={' ',' ',' ',' '};
        int n=k==9?TAB_WIDTH:utf8_put(bytes,k==13?'\n':k);
        replace(bytes,n);
    } else {
        doc_key(&doc,k,rows());
        anchor=doc.caret;
        scroll();
    }
}

void edit_area(int x,int y,int w,int h,int code) {
    int follow=in_view();
    canvas.x=x;
    canvas.y=y;
    canvas.w=w;
    canvas.h=h;
    canvas.view.content=code?DESK_CODE:DESK_TEXT;
    if (follow) scroll();
    doc.top=min(doc.top,max(0,doc.lines-rows()));
}

void edit_view(const unsigned char *colors) {
    canvas.cols=columns(); canvas.rows=rows();
    canvas.caret_x=doc.column-doc.left; canvas.caret_y=doc.number-doc.top;
    canvas.total=doc.lines; canvas.scroll=doc.top;
    unsigned char *visible=canvas.data+DESK_PIXELS/2;
    int length=0,from=start(),to=end();
    if (from==to && error_line>0 && error_line<=doc.lines) {
        from=doc.first[error_line-1];
        to=doc.first[error_line]-1;
    }
    canvas.first=canvas.last=0;
    for (int i=0;i<rows() && doc.top+i<doc.lines;i++) {
        int begin=doc_position(&doc,doc.top+i,doc.left);
        int finish=doc_position(&doc,doc.top+i,doc.left+columns());
        /* MAKE needs the literal tab in a recipe. */
        int limit=DESK_PIXELS/(colors?2:1);
        while (begin<finish) {
            const char *tab=memchr(doc.text+begin,'\t',finish-begin);
            int next=tab?tab-doc.text:finish,bytes=next-begin;
            int extra=tab?doc.tab_width+(colors?2:0):0;
            if (length+bytes+extra+2>limit) break;
            if (from<next+(tab!=NULL) && to>begin && from!=to) {
                if (!canvas.last) canvas.first=length+max(0,from-begin);
                canvas.last=length+min(to,next)-begin+(to>next?extra:0);
            }
            if (colors) memcpy(visible+length,colors+begin,bytes);
            memcpy(canvas.data+length,doc.text+begin,bytes);
            length+=bytes;
            if (!tab) break;
            memset(canvas.data+length,' ',extra);
            if (colors) {
                memcpy(canvas.data+length,"→",3);
                memset(visible+length,DESK_SLATE,extra);
            }
            length+=extra;
            begin=next+1;
        }
        if (length+2>limit) break;
        if (colors) visible[length]=DESK_INK;
        canvas.data[length++]='\n';
    }
    canvas.data[length++]=0;
    canvas.bytes=length;
    if (colors) {
        visible[length-1]=0;
        memmove(canvas.data+length,visible,length);
        canvas.bytes+=length;
    }
}

void edit_pointer(desk_event *e) {
    static int grip;
    desk_scroll bar=desk_track(canvas.x+canvas.w-9,canvas.y+3,canvas.h-6,doc.lines,rows(),doc.top);
    if (desk_scrolling(bar,e,&grip,&doc.top)) {
        tracking=0;
        return;
    }
    if (e->kind==DESK_WHEEL) doc.top=max(0,min(doc.lines-rows(),doc.top-3*e->value));
    if (e->kind==DESK_RELEASE) tracking=0;
    if (e->kind==DESK_CLICK || e->kind==DESK_DOUBLE) {
        tracking=e->x>=canvas.x && e->x<canvas.x+canvas.w && e->y>=canvas.y && e->y<canvas.y+canvas.h;
        if (tracking && error_line) { error_line=0; status="UTF-8"; }
    }
    if (tracking && (e->kind==DESK_CLICK || e->kind==DESK_DOUBLE || e->kind==DESK_DRAG)) {
        int row=doc.top+max(0,(e->y-canvas.y-12)/17);
        int col=doc.left+max(0,(e->x-canvas.x-3-edit_gutter())/8);
        doc.caret=doc_position(&doc,row,col);
        if (e->kind!=DESK_DRAG) anchor=doc.caret;
        if (e->kind==DESK_DOUBLE) {
            if (word_at(anchor)) {
                while (anchor>0 && word_at(anchor-1)) anchor--;
                while (doc.caret<doc.len && word_at(doc.caret)) doc.caret++;
            } else if (doc.caret<doc.len) doc.caret++;
        }
        scroll();
    }
}

int edit_run(void) {
    for (;;) {
        if (show()<0) return 1;
        desk_event e;
        int got=0;
        while (!got) {
            int rc=desk_poll(&e);
            if (rc<0) return 1;
            if (!rc) { d2_sleep_ms(12); continue; }
            do {
                if (handle(&e,e.kind==DESK_DROP?desk_drop_path():NULL)) return 0;
                got++;
            } while (got<64 && desk_poll(&e)>0);
        }
    }
}
