#include "system.h"
#include <fcntl.h>
#include <unistd.h>

int main(void) {
    char args[LINE];
    int n=d2_arguments(args,sizeof(args));
    int image=n>10 && !strncasecmp(args,"A: /IMAGE ",10);
    int drive=n==2 && !strcasecmp(args,"D:")?DATA_D:A;
    if (!image && drive==A && (n!=2 || strcasecmp(args,"A:"))) {
        puts("format A:   format D:   format A: /image файл.img");
        return 1;
    }
    d2_drive d;
    if (d2_disk_info(drive,&d)) { puts(problem(-19)); return 1; }
    if (!d.writable || d.boot) { puts(problem(FS_RO)); return 1; }
    int fd=-1;
    if (image) {
        char *name=args+10;
        if (*name=='"' && args[n-1]=='"') { args[n-1]=0; name++; }
        fd=open(name,O_RDONLY);
        if (fd<0) { puts("Не удалось открыть образ на диске C:"); return 1; }
        int size=lseek(fd,0,SEEK_END);
        if (size<FS_FIRST*512 || size%512 || size>(int)(d.sectors*512)) {
            close(fd);
            puts("Образ не подходит для этого диска");
            return 1;
        }
        printf("Удалить все данные с A: и записать %s?  Y / Esc\n",name);
    } else printf("Удалить все данные с %c: и создать D2FS?  Y / Esc\n",d2_drive_letter(drive));
    int c=d2_request(D2_TTY,D2_MORE,0,0,NULL,0,0);
    int err=0;
    if (d2_yes(c)) {
        err=d2_request(image?D2_WRITE_IMAGE:D2_FORMAT,image?fd:drive,d.generation,0,NULL,0,0);
        puts(err?problem(err):image?"Образ записан на A:":"Диск отформатирован");
    }
    if (fd>=0) close(fd);
    return err?1:0;
}
