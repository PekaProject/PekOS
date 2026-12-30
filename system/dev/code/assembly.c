#include "code.h"
#include "../assembly.h"

typedef struct {
    const char *label,*word,*args;
    int directive,op;
} Statement;

static const char *skip(const char *p) {
    while (*p==' ' || *p=='\t') p++;
    return p;
}

static int length(const char *p) {
    int n=0;
    while (asm_id(p[n])) n++;
    return n;
}

static Statement statement(const char *p) {
    Statement s={0};
    p=skip(p);
    if (*p=='.') {
        s.word=p++;
        int n=length(p);
        if (n) s.directive=asm_word(p,n,1);
        s.args=skip(p+n);
        return s;
    }
    const char *after=skip(p+length(p));
    if (*after==':') {
        s.label=p;
        p=skip(after+1);
    }
    s.word=p;
    int n=length(p);
    if (n) s.op=asm_word(p,n,0);
    s.args=skip(p+n);
    return s;
}

void assembly_highlight(const char *text,unsigned char *out) {
    const char *p=text;
    while (*p) {
        Statement s=statement(p);
        while (*p && *p!='\n') {
            const char *start=p;
            int color=DESK_INK,c=*p++;
            if (c==';') {
                while (*p && *p!='\n') p++;
                color=COMMENT_COLOR;
            } else if (c=='"' || c=='\'') {
                while (*p && *p!='\n') {
                    if (*p==c) { p++; break; }
                    if (*p=='\\' && p[1] && p[1]!='\n') p++;
                    p++;
                }
                color=STRING_COLOR;
            } else if (asm_id(c) || c=='@' || c=='.') {
                while (asm_id(*p) || (asm_digit(c) && *p=='.')) p++;
                if (start==s.word && (s.directive || s.op)) color=KEYWORD_COLOR;
                else if (start==s.label || (start==s.args && s.directive && s.directive!=ASM_REGS))
                    color=DESK_NAVY;
                else if ((c=='r' || c=='R') && asm_digit(start[1])) color=DESK_TEAL;
                else if (asm_digit(c) || c=='@' || c=='.' ||
                         (s.directive && (c=='i' || c=='d') && p==start+1)) color=DESK_NAVY;
            }
            memset(out+(start-text),color,p-start);
        }
        if (*p) { out[p-text]=DESK_INK; p++; }
    }
}

static int matches(const char *p,const char *name) {
    return p && (int)strlen(name)==length(p) && !memcmp(name,p,strlen(name));
}

static int scope(void) {
    for (int i=doc.number;i>=0;i--) {
        Statement s=statement(doc.text+doc.first[i]);
        if (s.directive==ASM_FUNC) return i;
        if (s.directive==ASM_END) break;
    }
    return -1;
}

int assembly_label(const char *name,int *line,int *column) {
    Statement here=statement(doc.text+doc.first[doc.number]);
    if (!matches(here.label,name) && (!here.op || !strchr(forms[here.op],'p'))) return 0;
    int start=scope();
    if (start<0) return 0;
    for (int i=start+1;i<doc.lines;i++) {
        const char *p=doc.text+doc.first[i];
        Statement s=statement(p);
        if (s.directive==ASM_END || s.directive==ASM_FUNC) break;
        if (!matches(s.label,name)) continue;
        *line=i+1;
        *column=s.label-p;
        return 1;
    }
    return 0;
}

int assembly_definition(const char *text,const char *name,int *line,int *column) {
    for (int i=1;*text;i++) {
        Statement s=statement(text);
        if ((s.directive==ASM_FUNC || s.directive>=ASM_CONST) && matches(s.args,name)) {
            *line=i;
            *column=s.args-text;
            return 1;
        }
        text=strchr(text,'\n');
        if (!text) break;
        text++;
    }
    return 0;
}

int assembly_position(char *name) {
    int start=scope();
    *name=0;
    if (start<0) return 0;
    Statement s=statement(doc.text+doc.first[start]);
    int n=length(s.args);
    if (!n || n>=LINE) return 0;
    memcpy(name,s.args,n);
    name[n]=0;
    int pc=0;
    for (int i=start+1;i<=doc.number;i++) {
        s=statement(doc.text+doc.first[i]);
        if (s.op) pc++;
    }
    return s.label && !s.op?pc+1:pc;
}

void assembly_source(int pc,int count) {
    int row=0,column=0,n=0,total=0;
    for (int i=doc.number+1;i<doc.lines;i++) {
        const char *p=doc.text+doc.first[i];
        Statement s=statement(p);
        if (s.directive==ASM_END || s.directive==ASM_FUNC) break;
        if (s.op && ++total==pc) {
            row=i+1;
            column=s.word-p;
            n=length(s.word);
        }
    }
    if (total!=count || doc.dirty) status="Исходник изменился. Соберите заново";
    else if (row) show_line(row,column,n);
}

static const char *operands(int op) {
    if (op==OP_CALL) return "dst, function, first";
    if (op==OP_CALLI) return "dst, id:i, first, signature";
    if (op==OP_SYS) return "dst:i, port, arg:i";
    if (op==OP_MOVE) return "dst:i, src:i, bytes:i";
    if (op==OP_FILL) return "dst:i, byte:i, bytes:i";
    if (op==OP_CAPTURE) return "dst:i, buffer:i";
    if (op==OP_UNWIND) return "buffer:i, value:i";
    if (op==OP_ICONST) return "dst:i, value";
    if (op==OP_DCONST) return "dst:d, number";
    if (op==OP_JMP) return "label";
    if (op==OP_RET) return "result";
    if (op==OP_HALT) return "code:i";
    if (op==OP_TRAP) return "code";
    if (op==OP_OUT) return "value:i";
    if (op==OP_MOV) return "dst, src";
    if ((op>=OP_LOAD8 && op<=OP_LOAD16S) || op==OP_LOADF64)
        return op==OP_LOADF64?"dst:d, base:i, offset":"dst:i, base:i, offset";
    if ((op>=OP_STORE8 && op<=OP_STORE32) || op==OP_STOREF64)
        return op==OP_STOREF64?"src:d, base:i, offset":"src:i, base:i, offset";
    const char *form=forms[op];
    if (!strcmp(form,"rrp")) return "a, b, label";
    if (!strcmp(form,"iip")) return "a:i, b:i, label";
    if (!strcmp(form,"iik")) return "dst:i, src:i, value";
    if (!strcmp(form,"ddd")) return "dst:d, a:d, b:d";
    if (!strcmp(form,"dd")) return "dst:d, src:d";
    if (!strcmp(form,"di")) return "dst:d, src:i";
    if (!strcmp(form,"id")) return "dst:i, src:d";
    return "dst:i, a:i, b:i";
}

static void symbols(int kind,void (*add)(const char *,int)) {
    int local=kind=='p';
    int start=local?scope():0;
    if (start<0) return;
    for (int i=start;i<doc.lines;i++) {
        Statement s=statement(doc.text+doc.first[i]);
        if (local) {
            if (s.directive==ASM_END) break;
            if (s.label) add(s.label,length(s.label));
        } else if ((kind=='f' && s.directive==ASM_FUNC) || (kind=='k' && s.directive>=ASM_CONST))
            add(s.args,length(s.args));
    }
    if (kind=='k') symbols('f',add);
}

static void registers(int kind,void (*add)(const char *,int)) {
    int start=scope(),reg=0;
    if (start<0) return;
    for (int i=start;i<=doc.number;i++) {
        Statement s=statement(doc.text+doc.first[i]);
        const char *p=s.args;
        if (s.directive==ASM_FUNC) {
            p=skip(p+length(p));
            if (*p!='(') return;
            p=skip(p+1);
        } else if (s.directive!=ASM_REGS) {
            if (s.op) break;
            continue;
        }
        while ((*p=='i' || *p=='d') && reg<64) {
            reg++;
            if (kind=='r' || kind==*p) {
                char name[8];
                int n=snprintf(name,sizeof(name),"r%d",reg);
                add(name,n);
            }
            p=skip(p+1);
            if (*p!=',') break;
            p=skip(p+1);
        }
    }
}

int assembly_assist(int mode,int *begin,void (*add)(const char *,int),char *tip) {
    int first=doc.first[doc.number],pos=doc.caret;
    if (anchor!=pos || (pos>first && literal(colors[pos-1]))) return 0;
    Statement s=statement(doc.text+first);
    const char *cursor=doc.text+pos;
    int dot=*s.word=='.';
    const char *word=s.word+dot;
    if (cursor<word) return 0;
    if (cursor<=word+length(word)) {
        if (mode<1 || asm_id(*cursor) || (mode!=2 && !dot && cursor-word<2)) return 0;
        *begin=word-doc.text;
        const char **names=dot?directives:mnemonics;
        int n=asm_count(dot);
        for (int i=1;i<n;i++) add(names[i],strlen(names[i]));
        return 0;
    }
    if (!s.op) return 0;
    int arg=0;
    for (const char *p=s.args;p<cursor;p++)
        if (*p==',' && !literal(colors[p-doc.text])) arg++;
    if (arg>=(int)strlen(forms[s.op])) return 0;
    snprintf(tip,120,"%s %s",mnemonics[s.op],operands(s.op));
    if (mode>0 && !asm_id(*cursor)) {
        *begin=pos;
        while (*begin>first && asm_id(doc.text[*begin-1])) (*begin)--;
        int k=forms[s.op][arg];
        if ((mode==2 || pos>*begin) && (k=='p' || k=='k' || k=='f')) symbols(k,add);
        if ((mode==2 || (pos==*begin+1 && doc.text[*begin]=='r')) && strchr("idr",k))
            registers(k,add);
    }
    return arg+1;
}
