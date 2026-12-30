#ifndef PEK_IMAGE_H
#define PEK_IMAGE_H
#include <stdio.h>

enum { IMAGE_HEADER=17, IMAGE_CODE=4096, IMAGE_PAGE=16384 };

typedef struct {
    unsigned offset,end,types[2];
    unsigned short count;
    unsigned char regs,args,result;
    char *name;
} Function;

typedef struct {
    FILE *stream;
    unsigned size,ram,data,version,count,entry,instructions;
    Function *functions;
    unsigned current,offsets[IMAGE_CODE+1];
    unsigned first,bytes;
    unsigned char page[IMAGE_PAGE];
} Image;

typedef struct {
    const char *name,*form;
    int args[4],target,callee,signature;
    unsigned offset,length;
    double number;
} Instruction;

Image *image_open(const char *path,const char **error);
void image_close(Image *image);
const unsigned char *image_bytes(Image *image,unsigned offset,unsigned size);
int image_select(Image *image,unsigned id);
int image_decode(Image *image,unsigned pc,Instruction *out);
int image_type(const Function *f,unsigned reg);
void image_label(const Image *image,unsigned id,char *dst,int size);
void image_operands(const Image *image,const Instruction *ins,char *dst,int size,int assembly);
#endif
