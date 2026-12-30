#include "image.h"
#include <string.h>

static int listing(Image *image) {
    for (unsigned id=1;id<=image->count;id++) {
        if (!image_select(image,id)) return 0;
        for (unsigned pc=1;pc<=image->functions[id].count;pc++) {
            Instruction ins;
            if (!image_decode(image,pc,&ins)) return 0;
            printf("%u %u %s",id,pc,ins.name);
            for (int i=0;ins.form[i];i++) {
                if (ins.form[i]=='n') {
                    unsigned words[2];
                    memcpy(words,&ins.number,sizeof(words));
                    printf(" %u %u",words[0],words[1]);
                } else printf(" %d",ins.args[i]);
            }
            putchar('\n');
        }
    }
    return 1;
}

int main(int argc,char **argv) {
    for (int i=1;i<argc;i++) {
        const char *why;
        Image *image=image_open(argv[i],&why);
        int ok=image && listing(image);
        image_close(image);
        if (!ok) {
            fprintf(stderr,"%s: %s\n",argv[i],why?why:"Invalid instruction");
            return 1;
        }
    }
    return ferror(stdout)!=0;
}
