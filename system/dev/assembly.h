#ifndef PEK_ASSEMBLY_H
#define PEK_ASSEMBLY_H
#include <string.h>
#include <strings.h>
#define D2_DECODER
#include "ops.h"

enum { ASM_FUNC=1, ASM_REGS, ASM_END, ASM_LOCAL, ASM_CONST,
       ASM_STRING, ASM_BYTE, ASM_I32, ASM_F64, ASM_ZERO };
static const char *directives[]={
    "","func","regs","end","local","const","string","byte","i32","f64","zero"
};

static int asm_count(int directive) {
    return directive?(int)(sizeof(directives)/sizeof(*directives)):(int)sizeof(sizes);
}

static int asm_word(const char *s,int n,int directive) {
    const char **names=directive?directives:mnemonics;
    int count=asm_count(directive);
    int first=*s>='A' && *s<='Z'?*s+32:*s;
    for (int i=1;i<count;i++)
        if (names[i][0]==first && !strncasecmp(s,names[i],n) && !names[i][n]) return i;
    return 0;
}

static int asm_letter(int ch) {
    return (ch>='a' && ch<='z') || (ch>='A' && ch<='Z') || ch=='_';
}

static int asm_digit(int ch) { return ch>='0' && ch<='9'; }

static int asm_id(int ch) { return asm_letter(ch) || asm_digit(ch); }
#endif
