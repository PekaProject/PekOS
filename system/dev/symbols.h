#ifndef PEK_SYMBOLS_H
#define PEK_SYMBOLS_H
#include <stdlib.h>
#include <string.h>

/* D2FS has no timestamps. Match an automatic map to its image by size and checksum. */
#define MAP_TAG "# D2IR "

static inline int map_path(char path[256],const char *image) {
    int n=strlen(image);
    if (n<4 || n>=255 || (strcmp(image+n-3,".d2") && strcmp(image+n-3,".D2"))) return 0;
    memcpy(path,image,n-3);
    strcpy(path+n-3,".map");
    return 1;
}

static inline int map_header(const char *s,unsigned *size,unsigned *sum) {
    if (strncmp(s,MAP_TAG,sizeof(MAP_TAG)-1)) return 0;
    s+=sizeof(MAP_TAG)-1;
    if (*s<'1' || *s>'9') return 0;
    char *end;
    *size=strtoul(s,&end,10);
    if (*size>4194304 || *end!=' ' || end[1]<'0' || end[1]>'9') return 0;
    *sum=strtoul(end+1,&end,10);
    return !strcmp(end,"\n") || !strcmp(end,"\r\n");
}

static inline unsigned map_sum(unsigned sum,const unsigned char *p,unsigned n) {
    for (unsigned i=0;i<n;i++) sum=sum*33+p[i];
    return sum;
}
#endif
