/* Assign function IDs in dependency order so compiler addresses can't affect the output. */
#include "object.h"
#include "symbols.h"
#include <d2_app.h>
#define D2_LINKER
#include "ops.h"

typedef struct Section Section;
struct Section {
    Section *next,*used;
    const char *name,*path;
    const Byte *lines;
    Byte *data,*fix;
    unsigned flags,unit,owner,size,length,refs,address;
    int live;
};

enum { BUCKETS=2048 };
static Section *table[BUCKETS],*head,*tail;
static unsigned functions,total,version,screen,heap,top,ram;
static const char *source;

static unsigned hash_key(const char *s,unsigned unit) {
    unsigned h=unit*31;
    while (*s) h=h*33+(unsigned char)*s++;
    return h%BUCKETS;
}

static Section *lookup(const char *name,unsigned unit,int create) {
    unsigned h=hash_key(name,unit);
    for (Section *s=table[h];s;s=s->next)
        if (s->unit==unit && !strcmp(name,s->name)) return s;
    if (!create) return NULL;
    Section *s=zero(sizeof(Section));
    s->name=name;
    s->unit=unit;
    s->next=table[h];
    table[h]=s;
    return s;
}

static const char *read_name(Byte **p,Byte *end) {
    Byte *start=*p,*q=memchr(start,0,end-start);
    if (!q || q-start>1023) fail("Повреждено имя в %s",source);
    *p=q+1;
    return (char *)start;
}

static void read_object(Input *input,unsigned *id) {
    Byte *p=input->p,*end=p+input->len;
    const Byte *lines=input->lines;
    source=input->path;
    while (p<end) {
        if (end-p<5 || memcmp(p,"D2O1",4)) fail("Нужен объект D2O1 в %s",source);
        p+=4;
        unsigned unit=++*id;
        for (;;) {
            const char *name=read_name(&p,end);
            if (!*name) break;
            if (end-p<13) fail("Повреждён заголовок %s",source);
            unsigned flags=*p++,size=get32(p),n=get32(p+4),refs=get32(p+8);
            p+=12;
            if (flags>63 || size>67108864 || n>size || n>(unsigned)(end-p) || refs>262144 ||
                (flags&OBJ_CODE && (size!=n || n<7 || !p[0] || p[0]>64 || p[1]>p[0] || 5u+p[0]>=n ||
                 !(p[3] || p[4]) || p[3]+256u*p[4]>4096 || (p[2]!='i' && p[2]!='d'))))
                fail("Повреждена секция %s",name);
            Section *s=lookup(name,flags&OBJ_LOCAL?unit:0,1);
            if (s->data && !(s->flags&OBJ_WEAK) && !(flags&OBJ_WEAK))
                fail("Повторное определение %s в %s",name,source);
            if (!s->data || (s->flags&OBJ_WEAK)) {
                s->flags=flags;
                s->size=size;
                s->length=n;
                s->refs=refs;
                s->data=p;
                s->fix=p+n;
                s->path=source;
                s->lines=lines;
                /* Resolve local references in the defining module, even for an exported function. */
                s->owner=unit;
            }
            if (lines) lines+=refs*4;
            p+=n;
            for (unsigned j=0;j<refs;j++) {
                if (end-p<5) fail("Оборван адрес в %s",name);
                unsigned off=get32(p),width=off&SHORT_FIX?2:4;
                if (n<width || (off&~SHORT_FIX)>n-width) fail("Адрес вне %s",name);
                p+=4;
                if (!*read_name(&p,end)) fail("Пустая ссылка в %s",name);
            }
        }
    }
}

static Section *use(const char *name,unsigned unit) {
    Section *s=unit?lookup(name,unit,0):NULL;
    if (!s) s=lookup(name,0,0);
    if (!s || s->live) return s;
    s->live=1;
    if (!tail) head=s;
    else tail->used=s;
    tail=s;
    if (s->flags&OBJ_CODE) {
        s->address=++functions;
        total+=s->data[3]+256*s->data[4];
        if (s->flags&OBJ_V4) version=4;
        else if (s->flags&OBJ_V3 && version<3) version=3;
        if (s->flags&OBJ_SCREEN) screen=1;
    }
    return s;
}

static void link_error(Section *s,unsigned i,const char *reason,const char *name) {
    if (s->lines) fail("%s(%u): %s %s",s->path,get32(s->lines+4*i),reason,name);
    fail("%s в %s: %s %s",s->path,s->name,reason,name);
}

/* Relocations are normally in code order. Resume at the previous call's end. */
static unsigned check_call(Section *s,unsigned i,unsigned pos,unsigned off,Section *to) {
    Byte *code=s->data,*callee=to->data;
    if (!(to->flags&OBJ_CODE)) link_error(s,i,"Нужна функция",to->name);
    if (!(s->flags&OBJ_CODE)) link_error(s,i,"Вызов вне функции",to->name);
    if (!pos || pos>off) pos=5+code[0];
    while (pos<s->length) {
        int op=code[pos];
        if (!op || op>=(int)sizeof(sizes) || sizes[op]>s->length-pos) break;
        if (pos+sizes[op]<=off) {
            pos+=sizes[op];
            continue;
        }
        if (!((op==OP_CALL && off==pos+2) || (op==OP_CALLI && off==pos+4))) break;
        unsigned dst=code[pos+1],first=code[pos+(op==OP_CALL?4:3)];
        if (!dst || dst>code[0] || code[4+dst]!=callee[2])
            link_error(s,i,"Неверный тип результата",to->name);
        if (!first || first>code[0] || first-1+callee[1]>code[0] ||
            memcmp(code+4+first,callee+5,callee[1]))
            link_error(s,i,"Неверные регистры аргументов",to->name);
        return pos+sizes[op];
    }
    link_error(s,i,"Повреждён вызов",to->name);
    return 0;
}

static void relocate(Section *s,int resolve) {
    Byte *p=s->fix;
    unsigned pos=0;
    for (unsigned i=0;i<s->refs;i++) {
        unsigned offset=get32(p); p+=4;
        Byte *target=s->data+(offset&~SHORT_FIX);
        const char *name=(const char *)p;
        p+=strlen(name)+1;
        unsigned value;
        if (*name=='@') {
            if (offset&SHORT_FIX) link_error(s,i,"Нужна функция",name);
            if (!strcmp(name,"@heap")) value=heap;
            else if (!strcmp(name,"@space")) value=top-heap;
            else if (!strcmp(name,"@limit")) value=ram;
            else link_error(s,i,"Неизвестный адрес",name);
        } else {
            Section *other=use(name,s->owner);
            if (!other) link_error(s,i,"Нет определения",name);
            if (!resolve && (offset&SHORT_FIX)) pos=check_call(s,i,pos,offset&~SHORT_FIX,other);
            value=other->address;
        }
        if (!resolve) continue;
        if (offset&SHORT_FIX) { target[0]=value; target[1]=value>>8; }
        else patch(target,get32(target)+value);
    }
}

void link_program(Input *files,int count,const char *out,Options *opt) {
    unsigned id=0;
    version=2;
    for (int i=0;i<count;i++) read_object(files+i,&id);
    Section *entry=use("main",0);
    if (!entry) fail("Нет определения main");
    if (!(entry->flags&OBJ_CODE) || entry->data[1] || entry->data[2]!='i') fail("Нужен int main(void)");
    for (Section *s=head;s;s=s->used) relocate(s,0);
    if (functions>4096 || total>262144) fail("Превышен размер программы D2IR");
    unsigned next=4096,init=80;
    for (int bss=0;bss<2;bss++) {
        for (Section *s=head;s;s=s->used) {
            if ((s->flags&OBJ_CODE) || (!s->length)!=bss) continue;
            if (screen && next<321536 && next+s->size>65536) next=321536;
            s->address=next;
            next=(next+s->size+7)&~7u;
            if (next>67108864) fail("Слишком много данных");
            if (s->length) init=s->address+s->length;
        }
    }
    if (screen && next<321536) next=321536;
    heap=(next+15)&~15u;
    unsigned stack=opt->stack?opt->stack:65536;
    ram=opt->ram?opt->ram:(heap+stack+131072+65535)&~65535u;
    if (ram>67108864 || stack>ram || ram-stack<heap || (ram&15) || (stack&15))
        fail("Данные %u и стек %u не помещаются в %u байт ОЗУ",heap,stack,ram);
    top=ram-stack;
    for (Section *s=head;s;s=s->used) relocate(s,1);
    Buffer image={0};
    put(&image,"D2IR",4);
    byte(&image,version);
    word(&image,functions);
    word(&image,entry->address);
    number(&image,ram);
    number(&image,init);
    reserve(&image,init);
    Byte *data=image.p+image.n;
    memset(data,0,init);
    image.n+=init;
    patch(data+4,top);
    if (opt->title) {
        d2_app meta={{'D','2','A','P'},1,opt->kind,opt->icon,0,{0}};
        if (!*opt->title || strlen(opt->title)>=sizeof(meta.title)) fail("Длинное или пустое название");
        strcpy(meta.title,opt->title);
        memcpy(data+16,&meta,sizeof(meta));
    }
    for (Section *s=head;s;s=s->used)
        if (!(s->flags&OBJ_CODE) && s->length) memcpy(data+s->address,s->data,s->length);
    for (Section *s=head;s;s=s->used)
        if (s->flags&OBJ_CODE) put(&image,s->data,s->length);
    Buffer map={0};
    if (opt->map && opt->symbols) {
        char tag[64];
        int n=snprintf(tag,sizeof(tag),MAP_TAG "%u %u\n",image.n,map_sum(0,image.p,image.n));
        put(&map,tag,n);
    }
    if (opt->map) {
        for (Section *s=head;s;s=s->used) {
            char line[1152];
            int n=snprintf(line,sizeof(line),"%c %u %u %s\n",s->flags&OBJ_CODE?'F':'D',s->address,s->size,s->name);
            put(&map,line,n);
        }
        publish(opt->map,map.p,map.n);
    }
    publish(out,image.p,image.n);
}
