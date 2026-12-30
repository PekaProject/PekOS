#include "code.h"

unsigned char colors[D2_CALL_MAX+1];
static unsigned painted;
static int pair[2]={-1,-1};
static unsigned char was[2];

static void paint(void) {
    if (revision!=painted) {
        int kind=*file?file_kind(file):KIND_C;
        if (kind==KIND_TEXT) memset(colors,DESK_INK,doc.len);
        else highlight(doc.text,colors,kind);
        colors[doc.len]=DESK_INK;
        painted=revision;
        pair[0]=pair[1]=-1;
    }
}

void bracket_colors(void) {
    paint();
    for (int i=0;i<2;i++) {
        if (pair[i]>=0) colors[pair[i]]=was[i];
        pair[i]=-1;
    }
    const char *brackets="()[]{}";
    int p=doc.caret;
    if (p==doc.len || !strchr(brackets,doc.text[p])) p--;
    if (p<0 || literal(colors[p])) return;
    const char *s=strchr(brackets,doc.text[p]);
    if (!s) return;
    int which=s-brackets,step=(which&1)?-1:1,depth=1;
    pair[0]=p;
    was[0]=colors[p];
    for (int i=p+step;i>=0 && i<doc.len;i+=step) {
        if (literal(colors[i])) continue;
        if (doc.text[i]==*s) depth++;
        if (doc.text[i]==brackets[which^1] && !--depth) {
            pair[1]=i;
            was[1]=colors[i];
            break;
        }
    }
    if (pair[1]>=0) colors[pair[0]]=colors[pair[1]]=DESK_TEAL;
    else colors[p]=DESK_RED;
}

static void duplicate(void) {
    int a=start(),b=end();
    if (a!=b) {
        memcpy(buffer,doc.text+a,b-a);
        if (change(b,b,buffer,b-a)) anchor=b;
    } else {
        int begin=doc.first[doc.number],last=doc.first[doc.number+1]-1;
        buffer[0]='\n';
        memcpy(buffer+1,doc.text+begin,last-begin);
        if (change(last,last,buffer,last-begin+1)) {
            anchor=doc.caret=a+last-begin+1;
            scroll();
        }
    }
}

static int indent(int i) {
    while (doc.text[i]==' ' || doc.text[i]=='\t') i++;
    return i;
}

static void comment(void) {
    int a=start(),b=end(),selected=a!=b;
    while (a && doc.text[a-1]!='\n') a--;
    if (selected && doc.text[b-1]=='\n') b--;
    while (b<doc.len && doc.text[b]!='\n') b++;
    int kind=file_kind(file);
    const char *prefix=kind==KIND_MAKE?"# ":kind==KIND_ASM?"; ":kind==KIND_LUA?"-- ":"// ";
    int length=strlen(prefix);
    if (!selected && indent(a)==b) {
        change(b,b,prefix,length);
        return;
    }
    int remove=1;
    for (int i=a;i<b;) {
        i=indent(i);
        if (i<b && doc.text[i]!='\n' && strncmp(doc.text+i,prefix,length-1)) { remove=0; break; }
        while (i<b && doc.text[i]!='\n') i++;
        i++;
    }
    int out=0;
    for (int i=a;i<b;) {
        int first=indent(i),last=first;
        while (last<b && doc.text[last]!='\n') last++;
        int skip=0,add=0;
        if (first<last) {
            if (remove) skip=length-1+(doc.text[first+length-1]==' ');
            else add=length;
        }
        if (last<b) last++;
        if (out+last-i+add-skip>D2_CALL_MAX) { status="Предел 32 КиБ"; return; }
        memcpy(buffer+out,doc.text+i,first-i);
        out+=first-i;
        memcpy(buffer+out,prefix,add);
        out+=add;
        memcpy(buffer+out,doc.text+first+skip,last-first-skip);
        out+=last-first-skip;
        i=last;
    }
    if (change(a,b,buffer,out) && selected) anchor=a;
}

static void shift_lines(int back) {
    int a=start(),b=end();
    while (a && doc.text[a-1]!='\n') a--;
    if (a<b && doc.text[b-1]=='\n') b--;
    while (b<doc.len && doc.text[b]!='\n') b++;
    int out=0,make=file_kind(file)==KIND_MAKE;
    for (int i=a;i<=b;) {
        int p=i;
        if (back) {
            if (doc.text[i]=='\t') p++;
            else while (p<i+TAB_WIDTH && doc.text[p]==' ') p++;
        }
        int last=p;
        while (last<b && doc.text[last]!='\n') last++;
        int add=back?0:make?1:TAB_WIDTH;
        if (out+last-p+add+(last<b)>D2_CALL_MAX) { status="Предел 32 КиБ"; return; }
        if (add) memset(buffer+out,make?'\t':' ',add);
        out+=add;
        memcpy(buffer+out,doc.text+p,last-p);
        out+=last-p;
        if (last<b) buffer[out++]='\n';
        i=last+1;
    }
    if (change(a,b,buffer,out)) anchor=a;
}

static int ends(int at,int first,const char *word) {
    int p=at-strlen(word);
    return p>=first && (p==first || !word_at(p-1)) && !memcmp(doc.text+p,word,at-p);
}

static void newline(void) {
    int a=start(),b=end(),first=a;
    while (first && doc.text[first-1]!='\n') first--;
    int n=min(a,indent(first))-first;
    int before=a;
    while (before>first && (doc.text[before-1]==' ' || doc.text[before-1]=='\t')) before--;
    int kind=file_kind(file),extra=0,split=0;
    if (before>first && !literal(colors[before-1])) {
        char c=doc.text[before-1];
        extra=c=='{';
        split=extra && doc.text[b]=='}';
        if (kind==KIND_LUA) {
            if (ends(before,first,"then") || ends(before,first,"do") ||
                ends(before,first,"repeat") || ends(before,first,"else")) extra=1;
            if (c==')') {
                const char *f=strstr(doc.text+first,"function");
                if (f && f<doc.text+before) extra=1;
            }
        }
        if (kind==KIND_MAKE && c==':') extra=1;
        if (kind==KIND_ASM) extra=!n && (c==':' || !strncasecmp(doc.text+first,".func ",6));
    }
    int spaces=extra?(kind==KIND_MAKE?1:TAB_WIDTH):0;
    int pos=1+n+spaces,total=pos+(split?1+n:0);
    if (total>D2_CALL_MAX) { status="Предел 32 КиБ"; return; }
    buffer[0]='\n';
    memcpy(buffer+1,doc.text+first,n);
    memset(buffer+1+n,kind==KIND_MAKE?'\t':' ',spaces);
    if (split) memcpy(buffer+pos,buffer,1+n);
    if (change(a,b,buffer,total) && split) {
        anchor=doc.caret=a+pos;
        scroll();
    }
}

static int paired(int key) {
    const char *open="([{\"'",*close=")]}\"'";
    int a=start(),b=end();
    char next=doc.text[b],prev=a?doc.text[a-1]:0;
    if (key==8) {
        const char *s=prev?strchr(open,prev):NULL;
        return s && a==b && next==close[s-open] && change(a-1,b+1,"",0);
    }
    if (key<32 || key>126 || prev=='\\') return 0;
    if (a==b && next==key && strchr(close,key)) {
        anchor=++doc.caret;
        scroll();
        return 1;
    }
    const char *s=strchr(open,key);
    if (!s || (a==b && next && !strchr(" \t\n,;)]}",next))) return 0;
    paint();
    if (a && literal(colors[a-1]) && (colors[a-1]==COMMENT_COLOR || (prev!='"' && prev!='\''))) return 0;
    if (b-a+2>D2_CALL_MAX) return 0;
    buffer[0]=key;
    memcpy(buffer+1,doc.text+a,b-a);
    buffer[b-a+1]=close[s-open];
    if (change(a,b,buffer,b-a+2)) {
        anchor=a+1;
        doc.caret=b+1;
        scroll();
    }
    return 1;
}

void edit_command(int k,int shift) {
    error_line=0;
    status="UTF-8";
    int kind=file_kind(file);
    if (k==4) duplicate();
    else if (k==11) comment();
    else if (k==9 && (shift || start()!=end())) shift_lines(shift);
    else if (k==9 && kind==KIND_MAKE) replace("\t",1);
    else if (kind!=KIND_TEXT || !*file) {
        if (k==13) { paint(); newline(); }
        else if (kind==KIND_MAKE || !paired(k)) edit_key(k);
    } else edit_key(k);
}
