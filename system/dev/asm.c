#include "object.h"
#include "assembly.h"
#include <errno.h>

enum { NAME=96, BUCKETS=512, LABEL=-1 };
typedef struct Symbol Symbol;
typedef struct {
    int regs,args,result;
    unsigned count;
    char types[64];
} Signature;

struct Symbol {
    Symbol *next,*scope;
    Signature *fn;
    unsigned value;
    int kind,local;
    char *name;
};

static Symbol *table[BUCKETS],*function;
static Buffer object,body,fix,lines;
static const char *path,*line,*p;
static unsigned row,refs,flags;
static int emit;

static void error(const char *at,const char *format,...) {
    char message[384],mark[256];
    va_list ap;
    va_start(ap,format);
    vsnprintf(message,sizeof(message),format,ap);
    va_end(ap);
    if (strlen(line)>=sizeof(mark)-1) fail("%s(%u): %s",path,row,message);
    int n=at-line;
    memset(mark,' ',n);
    mark[n++]='^';
    if (asm_id(*at))
        while (asm_id(*++at)) mark[n++]='~';
    mark[n]=0;
    fail("%s(%u): %s\n%s\n%s",path,row,message,line,mark);
}

static const char *skip(void) {
    while (*p==' ' || *p=='\t') p++;
    return p;
}

static int take(int ch) {
    if (*skip()!=ch) return 0;
    p++;
    return 1;
}

static void expect(int ch) {
    if (!take(ch)) error(p,"Ожидался символ '%c'",ch);
}

static int done(void) { return !*skip() || *p==';'; }

static const char *identifier(char *name) {
    const char *start=skip();
    if (!asm_letter(*p)) error(p,"Ожидалось имя");
    while (asm_id(*p)) p++;
    if (p-start>=NAME) error(start,"Имя длиннее %d символов",NAME-1);
    memcpy(name,start,p-start);
    name[p-start]=0;
    return start;
}

static Symbol *symbol(const char *name,Symbol *scope,int kind,const char *at) {
    unsigned h=0;
    for (const char *q=name;*q;q++) h=h*33+*q;
    h%=BUCKETS;
    for (Symbol *s=table[h];s;s=s->next) {
        if (s->scope!=scope || strcmp(s->name,name)) continue;
        if (kind && !emit && kind!=ASM_LOCAL) {
            if (s->kind!=ASM_LOCAL) error(at,"Повторное имя %s",name);
            s->kind=kind;
        }
        return s;
    }
    if (!kind || emit) return NULL;
    Symbol *s=zero(sizeof(*s)+strlen(name)+1);
    s->name=(char *)(s+1);
    strcpy(s->name,name);
    s->kind=kind;
    s->scope=scope;
    s->next=table[h];
    table[h]=s;
    return s;
}

static int digit(int ch) {
    if (asm_digit(ch)) return ch-'0';
    if (ch>='a' && ch<='f') return ch-'a'+10;
    if (ch>='A' && ch<='F') return ch-'A'+10;
    return 16;
}

static unsigned digits(unsigned base,unsigned limit) {
    const char *start=p;
    unsigned value=0,d;
    while ((d=digit(*p))<base) {
        if (value>limit/base || (value==limit/base && d>limit%base))
            error(start,"Число вне диапазона");
        value=value*base+d;
        p++;
    }
    if (start==p) error(p,"Ожидалось число");
    return value;
}

static int character(void) {
    const char *at=p;
    if (!*p) error(p,"Незакрытая кавычка");
    if (*p!='\\') return (unsigned char)*p++;
    p++;
    switch (*p) {
    case 'n': p++; return '\n';
    case 'r': p++; return '\r';
    case 't': p++; return '\t';
    case '0': p++; return 0;
    case '\\': case '"': case '\'': return *p++;
    case 'x':
        if (digit(p[1])>=16 || digit(p[2])>=16) error(at,"Нужны две цифры после \\x");
        p+=3;
        return digit(p[-2])*16+digit(p[-1]);
    default: error(at,"Неизвестная последовательность после \\");
    }
    return 0;
}

static unsigned integer(void) {
    if (*skip()=='\'') {
        const char *at=p++;
        if (*p=='\'') error(at,"Пустой символ");
        int c=character();
        if (*p!='\'') error(at,"В кавычках нужен один байт");
        p++;
        return c;
    }
    int neg=take('-');
    if (!neg) take('+');
    int base=10;
    if (*skip()=='0') {
        if (p[1]=='x' || p[1]=='X') base=16;
        if (p[1]=='b' || p[1]=='B') base=2;
        if (base!=10) p+=2;
    }
    unsigned n=digits(base,neg?0x80000000u:base==10?0x7fffffffu:0xffffffffu);
    return neg?0u-n:n;
}

static void reference(unsigned offset,const char *name) {
    number(&fix,offset);
    addstr(&fix,name);
    number(&lines,row);
    refs++;
}

static unsigned value(int relocatable) {
    const char *at=skip();
    if (!asm_letter(*p) && *p!='@') return integer();
    char name[NAME+1];
    int special=take('@');
    identifier(name+special);
    if (special) {
        *name='@';
        if (strcmp(name,"@heap") && strcmp(name,"@space") && strcmp(name,"@limit"))
            error(at,"Неизвестный адрес %s",name);
    }
    Symbol *s=symbol(name,NULL,0,at);
    unsigned base=0;
    if (s && s->kind==ASM_CONST) base=s->value;
    else if (relocatable) reference(body.n,name);
    else error(at,"Ожидалась целая константа");
    if (*skip()=='+' || *p=='-') base+=integer();
    return base;
}

static void floating(void) {
    const char *at=skip();
    unsigned bits[2];
    if (*p=='0' && (p[1]=='x' || p[1]=='X')) {
        p+=2;
        for (int i=1;i>=0;i--) {
            bits[i]=0;
            for (int j=0;j<8;j++) {
                if (digit(*p)==16) error(at,"В записи f64 нужны 16 цифр после 0x");
                bits[i]=bits[i]*16+digit(*p++);
            }
        }
    } else {
        char *end;
        errno=0;
        double d=strtod(p,&end);
        if (end==p || errno==ERANGE) error(at,"Нужно конечное число типа d");
        memcpy(bits,&d,8);
        p=end;
    }
    if ((bits[1]&0x7ff00000u)==0x7ff00000u) error(at,"Нужно конечное число типа d");
    put(&body,bits,8);
}

static int type(void) {
    int ch=*skip();
    if ((ch!='i' && ch!='d') || asm_id(p[1])) error(p,"Ожидался тип i или d");
    p++;
    return ch;
}

static void registers(Signature *fn) {
    if (fn->count) error(p,"Объявите регистры до первой команды");
    do {
        if (fn->regs==64) error(p,"В функции больше 64 регистров");
        fn->types[fn->regs++]=type();
    } while (take(','));
}

static void start_function(Symbol *s,const char *at) {
    function=s;
    if (!emit) {
        Signature *fn=s->fn=zero(sizeof(Signature));
        expect('(');
        if (!take(')')) {
            registers(fn);
            expect(')');
        }
        fn->args=fn->regs;
        expect('-');
        expect('>');
        fn->result=type();
        if (!strcmp(s->name,"main") && (fn->args || fn->result!='i'))
            error(at,"Нужна .func main() -> i");
    } else {
        Signature *fn=s->fn;
        flags=OBJ_CODE;
        byte(&body,fn->regs);
        byte(&body,fn->args);
        byte(&body,fn->result);
        word(&body,fn->count);
        put(&body,fn->types,fn->regs);
        p+=strlen(p);
    }
}

static void section(Symbol *s,unsigned size) {
    if (s->local) flags|=OBJ_LOCAL;
    write_section(&object,s->name,flags,size,&body,&fix,refs);
    refs=flags=0;
}

static void directive(void) {
    char name[NAME];
    const char *at=identifier(name);
    int kind=asm_word(at,p-at,1);
    if (!kind) error(at,"Нет директивы .%s",name);
    if (kind==ASM_END || kind==ASM_REGS) {
        if (!function) error(at,"Директива .%s вне функции",name);
        if (kind==ASM_END) {
            if (!function->fn->count) error(at,"В функции нет команд");
            if (emit) section(function,body.n);
            function=NULL;
        } else if (!emit) registers(function->fn);
        else p+=strlen(p);
        return;
    }
    if (function) error(at,"Завершите функцию %s через .end",function->name);
    at=identifier(name);
    if (kind==ASM_LOCAL) {
        Symbol *s=symbol(name,NULL,kind,at);
        if (!strcmp(name,"main")) error(at,"Функция main должна быть общей");
        if (emit && s->kind==ASM_LOCAL) error(at,"Нет определения %s",name);
        if (!emit && s->local) error(at,"Повторная директива .local для %s",name);
        if (s->kind==ASM_CONST) error(at,"Константы уже локальны");
        s->local=1;
        return;
    }
    if (kind==ASM_CONST && !emit) {
        expect(',');
        unsigned n=value(0);
        symbol(name,NULL,kind,at)->value=n;
        return;
    }
    Symbol *s=symbol(name,NULL,kind,at);
    if (kind==ASM_FUNC) {
        start_function(s,at);
        return;
    }
    if (!strcmp(name,"main")) error(at,"main должна быть функцией");
    expect(',');
    if (!emit || kind==ASM_CONST) {
        p+=strlen(p);
        return;
    }
    if (kind==ASM_ZERO) {
        at=skip();
        unsigned len=value(0);
        if (!len || len>67108864) error(at,"Размер должен быть от 1 до 67108864");
        section(s,len);
        return;
    }
    if (kind==ASM_STRING) {
        expect('"');
        while (*p!='"') byte(&body,character());
        p++;
        byte(&body,0);
    } else do {
        if (kind==ASM_I32) number(&body,value(1));
        else if (kind==ASM_F64) floating();
        else {
            at=skip();
            unsigned v=value(0);
            if (v>255) error(at,"Байт должен быть от 0 до 255");
            byte(&body,v);
        }
    } while (take(','));
    section(s,body.n);
}

static void branch(Signature *fn) {
    unsigned target;
    const char *at=skip();
    if (take('@')) target=digits(10,4096);
    else {
        char label[NAME];
        identifier(label);
        Symbol *s=symbol(label,function,0,at);
        if (!s) error(at,"Нет метки %s в %s",label,function->name);
        target=s->value;
    }
    if (!target || target>fn->count) error(at,"Переход за пределы функции");
    word(&body,target);
}

static unsigned reg(Signature *fn,int kind) {
    const char *at=skip();
    if (*p!='r' && *p!='R') error(at,"Ожидался регистр");
    p++;
    unsigned n=digits(10,64);
    if (!n || n>(unsigned)fn->regs) error(at,"Регистр r%u не объявлен",n);
    if (kind!='r' && fn->types[n-1]!=kind) error(at,"Нужен регистр типа %c",kind);
    byte(&body,n);
    return n;
}

static void instruction(int op,const char *at) {
    Signature *fn=function->fn;
    if (!fn->regs) error(at,"Объявите регистры через .regs");
    if (!emit) {
        if (++fn->count>4096) error(at,"Больше 4096 команд в функции");
        return;
    }
    const char *form=forms[op];
    unsigned regs[4]={0};
    const char *args[4];
    Symbol *callee=NULL;
    if (op>LAST_V3) flags|=OBJ_V4;
    else if (op>LAST_V2) flags|=OBJ_V3;
    byte(&body,op);
    for (int i=0;form[i];i++) {
        if (i) expect(',');
        args[i]=skip();
        int k=form[i];
        if (k=='n') floating();
        else if (k=='p') branch(fn);
        else if (k=='f') {
            char name[NAME];
            identifier(name);
            callee=symbol(name,NULL,0,args[i]);
            if (callee && !callee->fn) error(args[i],"%s не является функцией",name);
            reference(body.n|SHORT_FIX,name);
            word(&body,0);
        } else if (k=='k') {
            unsigned n=value(op!=OP_SYS);
            if (op==OP_SYS) {
                if (n>65535) error(args[i],"Номер устройства должен быть от 0 до 65535");
                if (n==2) flags|=OBJ_SCREEN;
            }
            number(&body,n);
        } else regs[i]=reg(fn,k);
    }
    if (!done()) error(p,"Лишний операнд или символ");
    if (form[0]=='r' && form[1]=='r' && fn->types[regs[0]-1]!=fn->types[regs[1]-1])
        error(args[1],"Разные типы регистров");
    if (op==OP_RET && fn->types[regs[0]-1]!=fn->result)
        error(args[0],"Функция возвращает тип %c",fn->result);
    if (callee) {
        Signature *to=callee->fn;
        if (fn->types[regs[0]-1]!=to->result)
            error(args[0],"%s возвращает тип %c",callee->name,to->result);
        unsigned first=regs[2]-1;
        if (first+to->args>(unsigned)fn->regs || memcmp(fn->types+first,to->types,to->args))
            error(args[2],"Неверные регистры аргументов %s",callee->name);
    }
}

static void parse(const char *data,const char *end) {
    unsigned pc=0;
    row=0;
    function=NULL;
    for (line=data;line<end;line+=strlen(line)+1) {
        row++;
        p=line;
        if (done()) continue;
        if (take('.')) {
            directive();
            if (!done()) error(p,"Лишний текст после директивы");
            continue;
        }
        char name[NAME];
        const char *at=identifier(name);
        if (!function) error(at,"Команда или метка вне функции");
        if (take(':')) {
            Symbol *label=symbol(name,function,LABEL,at);
            if (!emit) label->value=function->fn->count+1;
            else if (label->value>function->fn->count) error(at,"После метки нужна команда");
            if (done()) continue;
            at=identifier(name);
        }
        int op=asm_word(name,strlen(name),0);
        if (!op) error(at,"Неизвестная команда %s",name);
        instruction(op,at);
        if (emit && ++pc==function->fn->count) {
            if (op!=OP_RET && op!=OP_JMP && op!=OP_HALT && op!=OP_TRAP && op!=OP_UNWIND)
                error(at,"Выход за конец функции %s",function->name);
            pc=0;
        }
    }
    if (function) fail("%s(%u): Нет .end для %s",path,row,function->name);
}

void assemble(Input *in,const char *file) {
    path=file;
    read_input(in,path);
    if (memchr(in->p,0,in->len)) fail("%s(1): В исходнике есть нулевой байт",path);
    char *data=(char *)in->p,*end=data;
    for (unsigned i=0;i<in->len;i++) {
        int ch=in->p[i];
        if (ch=='\r' && i+1<in->len && in->p[i+1]=='\n') i++;
        *end++=ch=='\n' || ch=='\r'?0:ch;
    }
    *end=0;
    const char *start=data;
    if (end-data>=3 && !memcmp(data,"\xef\xbb\xbf",3)) start+=3;
    /* Forward calls and jumps need signatures and label positions before encoding. */
    emit=0;
    parse(start,end);
    put(&object,"D2O1",4);
    emit=1;
    parse(start,end);
    byte(&object,0);
    in->p=object.p;
    in->len=object.n;
    in->lines=lines.p;
    memset(&object,0,sizeof(object));
    memset(&lines,0,sizeof(lines));
    free(data);
    for (int i=0;i<BUCKETS;i++) {
        while (table[i]) {
            Symbol *s=table[i];
            table[i]=s->next;
            free(s->fn);
            free(s);
        }
    }
}
