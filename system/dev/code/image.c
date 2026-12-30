/* A D2IR image can exceed the editor's RAM. Index one function at a time. */
#include "image.h"
#include "../symbols.h"
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#define D2_DECODER
#include "ops.h"

static unsigned word(const unsigned char *p) { return p[0]+256u*p[1]; }
static unsigned number(const unsigned char *p) { return word(p)+(word(p+2)<<16); }

const unsigned char *image_bytes(Image *im,unsigned pos,unsigned size) {
    if (pos>im->size || size>im->size-pos || size>IMAGE_PAGE) return NULL;
    if (pos<im->first || pos+size>im->first+im->bytes) {
        if (fseek(im->stream,pos,SEEK_SET)) return NULL;
        im->first=pos;
        im->bytes=fread(im->page,1,IMAGE_PAGE,im->stream);
        if (im->bytes<size) return NULL;
    }
    return im->page+(pos-im->first);
}

int image_type(const Function *f,unsigned reg) {
    if (!reg || reg>f->regs) return 0;
    reg--;
    return (f->types[reg/32]>>(reg%32))&1?'d':'i';
}

static unsigned size_at(Image *im,unsigned pos) {
    const unsigned char *p=image_bytes(im,pos,1);
    return p && *p<sizeof(sizes)?sizes[*p]:0;
}

static int index_image(Image *im) {
    unsigned pos=IMAGE_HEADER+im->data,version=2;
    for (unsigned id=1;id<=im->count;id++) {
        Function *f=im->functions+id;
        f->offset=pos;
        const unsigned char *p=image_bytes(im,pos,5);
        if (!p || !p[0] || p[0]>64 || p[1]>p[0] || (p[2]!='i' && p[2]!='d')) return 0;
        f->regs=p[0];
        f->args=p[1];
        f->result=p[2];
        f->count=word(p+3);
        im->instructions+=f->count;
        if (!f->count || f->count>IMAGE_CODE || im->instructions>262144) return 0;
        p=image_bytes(im,pos+5,f->regs);
        if (!p) return 0;
        for (int i=0;i<f->regs;i++) {
            if (p[i]=='d') f->types[i/32]|=1u<<(i%32);
            else if (p[i]!='i') return 0;
        }
        pos+=5+f->regs;
        for (int i=0;i<f->count;i++) {
            p=image_bytes(im,pos,1);
            if (!p || !*p || *p>=sizeof(sizes)) return 0;
            if (*p>LAST_V3) version=4;
            else if (*p>LAST_V2 && version<3) version=3;
            pos+=sizes[*p];
        }
        f->end=pos;
    }
    return pos==im->size && version==im->version;
}

int image_select(Image *im,unsigned id) {
    if (!id || id>im->count) return 0;
    if (id==im->current) return 1;
    Function *f=im->functions+id;
    unsigned pos=f->offset+5+f->regs;
    im->current=0;
    for (int i=0;i<f->count;i++) {
        unsigned n=size_at(im,pos);
        if (!n) return 0;
        im->offsets[i]=pos;
        pos+=n;
    }
    if (pos!=f->end) return 0;
    im->offsets[f->count]=pos;
    im->current=id;
    return 1;
}

int image_decode(Image *im,unsigned pc,Instruction *out) {
    Function *f=im->functions+im->current;
    if (!im->current || !pc || pc>f->count) return 0;
    *out=(Instruction){.offset=im->offsets[pc-1]};
    out->length=im->offsets[pc]-out->offset;
    const unsigned char *p=image_bytes(im,out->offset,out->length);
    if (!p || !*p || *p>=sizeof(sizes) || sizes[*p]!=out->length) return 0;
    int op=*p++;
    out->name=mnemonics[op];
    out->form=forms[op];
    for (int i=0;out->form[i];i++) {
        int kind=out->form[i],arg=0;
        if (kind=='n') {
            if ((word(p+6)&0x7ff0)==0x7ff0) return 0;
            memcpy(&out->number,p,8);
            p+=8;
        } else if (kind=='k') {
            arg=(int)number(p);
            p+=4;
        } else if (kind=='p' || kind=='f') {
            arg=word(p);
            p+=2;
            if (!arg || (unsigned)arg>(kind=='f'?im->count:f->count)) return 0;
            if (kind=='p') out->target=arg;
            else if (op==OP_CALLI) out->signature=arg;
            else out->callee=arg;
        } else {
            arg=*p++;
            int type=image_type(f,arg);
            if (!type || (kind!='r' && type!=kind)) return 0;
        }
        out->args[i]=arg;
    }
    if (pc==f->count && op!=OP_RET && op!=OP_JMP && op!=OP_HALT && op!=OP_TRAP && op!=OP_UNWIND) return 0;
    int a=image_type(f,out->args[0]);
    if (op==OP_RET && a!=f->result) return 0;
    if (op==OP_SYS && (unsigned)out->args[1]>65535) return 0;
    if (out->form[0]=='r' && out->form[1]=='r' && a!=image_type(f,out->args[1])) return 0;
    if (out->callee || out->signature) {
        const Function *to=im->functions+(out->callee?out->callee:out->signature);
        if (a!=to->result) return 0;
        for (int i=0;i<to->args;i++)
            if (image_type(f,out->args[2]+i)!=image_type(to,1+i)) return 0;
    }
    return 1;
}

static void clear_names(Image *im) {
    if (im->functions) for (unsigned id=1;id<=im->count;id++) {
        free(im->functions[id].name);
        im->functions[id].name=NULL;
    }
}

static int matches(Image *im,const char *tag) {
    unsigned size,want,sum=0;
    if (!map_header(tag,&size,&want) || size!=im->size) return 0;
    for (unsigned pos=0;pos<size;) {
        unsigned n=size-pos;
        if (n>IMAGE_PAGE) n=IMAGE_PAGE;
        const unsigned char *p=image_bytes(im,pos,n);
        if (!p) return 0;
        sum=map_sum(sum,p,n);
        pos+=n;
    }
    return sum==want;
}

static void read_map(Image *im,const char *path) {
    char name[256],line[1152],cache[BUFSIZ];
    if (!map_path(name,path)) return;
    FILE *map=fopen(name,"rb");
    if (!map) return;
    setbuf(map,cache);
    unsigned count=0;
    while (fgets(line,sizeof(line),map)) {
        if (!count && !strncmp(line,MAP_TAG,sizeof(MAP_TAG)-1)) {
            if (!matches(im,line)) break;
            continue;
        }
        if (*line=='D' && line[1]==' ') continue;
        if (*line!='F' || line[1]!=' ') break;
        char *end;
        unsigned id=strtoul(line+2,&end,10);
        if (*end!=' ' || !id || id>im->count) break;
        unsigned size=strtoul(end+1,&end,10);
        Function *f=im->functions+id;
        if (*end!=' ' || f->name || size!=f->end-f->offset) break;
        char *s=end+1;
        int n=strlen(s);
        while (n && (s[n-1]=='\r' || s[n-1]=='\n')) s[--n]=0;
        if (!n || n>1023) break;
        int take=n<95?n:95;
        while (take && (s[take]&192)==128) take--;
        f->name=malloc(take+1);
        if (!f->name) break;
        memcpy(f->name,s,take);
        f->name[take]=0;
        count++;
    }
    if (count!=im->count || ferror(map) || !feof(map)) clear_names(im);
    fclose(map);
}

void image_close(Image *im) {
    if (!im) return;
    if (im->stream) fclose(im->stream);
    clear_names(im);
    free(im->functions);
    free(im);
}

Image *image_open(const char *path,const char **error) {
    *error="Мало памяти";
    Image *im=calloc(1,sizeof(Image));
    if (!im) return NULL;
    *error="Не удалось прочитать файл";
    im->stream=fopen(path,"rb");
    if (!im->stream || fseek(im->stream,0,SEEK_END)) goto fail;
    im->size=ftell(im->stream);
    *error="Неверный заголовок D2IR";
    if (im->size<IMAGE_HEADER || im->size>4194304) goto fail;
    const unsigned char *p=image_bytes(im,0,IMAGE_HEADER);
    if (!p || memcmp(p,"D2IR",4) || p[4]<2 || p[4]>4) goto fail;
    im->version=p[4];
    im->count=word(p+5);
    im->entry=word(p+7);
    im->ram=number(p+9);
    im->data=number(p+13);
    if (!im->count || im->count>4096 || !im->entry || im->entry>im->count ||
        !im->ram || im->ram>67108864 || im->data>im->ram || im->data>im->size-IMAGE_HEADER) goto fail;
    *error="Мало памяти";
    im->functions=calloc(im->count+1,sizeof(Function));
    if (!im->functions) goto fail;
    *error="Повреждены функции или команды D2IR";
    if (!index_image(im) || !image_select(im,im->entry)) goto fail;
    read_map(im,path);
    *error=NULL;
    return im;
fail:
    image_close(im);
    return NULL;
}

void image_label(const Image *im,unsigned id,char *dst,int size) {
    if (im->functions[id].name) snprintf(dst,size,"%s",im->functions[id].name);
    else snprintf(dst,size,"f%u",id);
}

static int identifier(const char *s) {
    if (!*s || isdigit((unsigned char)*s)) return 0;
    for (;*s;s++) if (!isalnum((unsigned char)*s) && *s!='_') return 0;
    return 1;
}

void image_operands(const Image *im,const Instruction *ins,char *dst,int size,int assembly) {
    int used=0;
    for (int i=0;ins->form[i] && used<size;i++) {
        int kind=ins->form[i],value=ins->args[i];
        char s[100];
        if (kind=='n') {
            snprintf(s,sizeof(s),"%.17g",ins->number);
            if (assembly) {
                /* The guest decimal reader cannot round-trip every finite binary64. */
                double d=strtod(s,NULL);
                if (memcmp(&d,&ins->number,8)) {
                    unsigned bits[2];
                    memcpy(bits,&ins->number,8);
                    snprintf(s,sizeof(s),"0x%08x%08x",bits[1],bits[0]);
                }
            }
        }
        else if (kind=='k') snprintf(s,sizeof(s),"%d",value);
        else if (kind=='p') snprintf(s,sizeof(s),"@%d",value);
        else if (kind=='f' && ins->signature && !assembly) {
            const Function *f=im->functions+value;
            int n=snprintf(s,sizeof(s),"sig f%d (",value);
            for (int j=1;j<=f->args;j++) s[n++]=image_type(f,j);
            snprintf(s+n,sizeof(s)-n,")->%c",f->result);
        } else if (kind=='f') {
            image_label(im,value,s,sizeof(s));
            if (assembly && !identifier(s)) snprintf(s,sizeof(s),"f%d",value);
        }
        else snprintf(s,sizeof(s),"r%d",value);
        used+=snprintf(dst+used,size-used,"%s%s",i?", ":"",s);
    }
}
