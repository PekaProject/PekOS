#ifndef PEKOS_API_H
#define PEKOS_API_H

#include <d2_process.h>

/* Map shortcuts only. Leave text input untouched. */
static inline int d2_command_key(int c) {
    if (c>='A' && c<='Z') return c+32;
    if (c>=0x410 && c<=0x44f) return "f,dult;pbqrkvyjghcnea[wxio]sm'.z"[(c-0x410)&31];
    return c==0x401 || c==0x451 ? 96 : c;
}

static inline int d2_yes(int c) {
    return d2_command_key(c)=='y' || c==0x434 || c==0x414;
}

enum {
    D2_OPEN=1, D2_CLOSE, D2_READ, D2_WRITE, D2_STAT, D2_ACCESS, D2_UNLINK,
    D2_MKDIR, D2_RENAME, D2_FLUSH, D2_ARGS, D2_FSTAT,
    D2_GETCWD, D2_CHDIR, D2_DIRENT, D2_COPY, D2_EXEC, D2_PS, D2_STOP,
    D2_MEMORY, D2_TTY, D2_DRIVE, D2_ENUM, D2_FORMAT, D2_IMPORT, D2_DOCUMENT, D2_SAVE,
    D2_BOOT_DRIVE, D2_POST, D2_RECEIVE, D2_ANSWER, D2_ENV, D2_CLIPBOARD, D2_WRITE_IMAGE, D2_NETWORK,
    D2_POWER, D2_AUDIO, D2_IMAGE, D2_USB_IO, D2_OS_VERSION
};

typedef struct { unsigned required,available; } d2_launch_memory;
enum { D2_LAST_LAUNCH=1 };

/* The image stays bound until close without changing physical drive A. */
enum { D2_IMAGE_MOUNT=1, D2_IMAGE_NEXT, D2_IMAGE_READ, D2_IMAGE_APPLY, D2_IMAGE_APP, D2_IMAGE_SOURCES };

/* A windowed app can claim audio alone. PCM and FM remain available until release or a
 * full-screen switch. */
enum { D2_AUDIO_TAKE=1, D2_AUDIO_DROP, D2_AUDIO_QUERY, D2_AUDIO_MASTER };
static inline int d2_audio_acquire(void) { return d2_request(D2_AUDIO,0,0,D2_AUDIO_TAKE,0,0,0); }
static inline int d2_audio_release(void) { return d2_request(D2_AUDIO,0,0,D2_AUDIO_DROP,0,0,0); }
static inline int d2_audio_caps(void) { return d2_request(D2_AUDIO,0,0,D2_AUDIO_QUERY,0,0,0); }
static inline int d2_volume(int level) { return d2_request(D2_AUDIO,level,0,D2_AUDIO_MASTER,0,0,0); }

/* For an exact rename, nonzero fd and pos guard the source against
 * changes to the generation and revision returned by d2_tree_info. */
enum { D2_RENAME_REPLACE=1, D2_RENAME_EXACT=2 };
/* Compare paths within one operation only. Media replacement or deletion invalidates the ID. */
enum { D2_STAT_ID=1, D2_STAT_TREE=2, D2_UNLINK_TREE=4, D2_UNLINK_CHILDREN=5 };
/* Confirmation applies only to the disk revision the user saw. */
typedef struct {
    unsigned generation, revision, count, bytes;
} d2_tree;
static inline int d2_tree_info(const char *path,d2_tree *tree) {
    union { char name[256]; d2_tree result; } u;
    unsigned n=0;
    do {
        if (n==sizeof(u.name)) return -36;
        u.name[n++]=*path;
    } while (*path++);
    int rc=d2_request(D2_STAT,0,0,D2_STAT_TREE,&u,n,sizeof(*tree));
    if (!rc) *tree=u.result;
    return rc;
}
static inline int d2_tree_remove(const char *path,const d2_tree *seen,int keep_root) {
    unsigned n=0;
    while (n<256 && path[n]) n++;
    if (n==256) return -36;
    return d2_request(D2_UNLINK,seen->generation,seen->revision,
                      keep_root?D2_UNLINK_CHILDREN:D2_UNLINK_TREE,path,n+1,0);
}
enum { D2_PROMPT=1, D2_CLEAR, D2_TITLE, D2_OUTPUT, D2_MORE, D2_EDIT_LINE, D2_ASYNC=1, D2_LINK=2, D2_STREAM=3, D2_COMMAND=4, D2_PACKET=2048 };
typedef struct {
    unsigned type, size, flags;
    char name[48];
} d2_dirent;

typedef struct {
    unsigned pid, background, waiting;
    char name[48];
    unsigned ram,steps,steps_hi,instance,polls;
} d2_job;

typedef struct {
    unsigned generation, sectors, free_bytes, mounted, writable, boot, revision, free_entries, shared;
} d2_drive;

enum { D2_DRIVES=5 };
static inline int d2_drive_index(int letter) {
    switch (letter|32) {
    case 'a': return 0;
    case 'c': return 1;
    case 's': return 2;
    case 't': return 3;
    case 'd': return 4;
    }
    return -1;
}

static inline char d2_drive_letter(unsigned index) {
    return index<D2_DRIVES?"ACSTD"[index]:'?';
}

enum { D2_ENV_SET=1, D2_ENV_LIST=2, D2_ENV_MAX=24, D2_COMPLETE=256, D2_COMPLETE_LIST=512, D2_POWER_PRESSED=0x110100 };
static inline int d2_environment(char *buffer,unsigned op,unsigned index) {
    unsigned n=0;
    if (op!=D2_ENV_LIST) {
        while (n<256 && buffer[n]) n++;
        if (n==256) return -36;
        n++;
    }
    return d2_request(D2_ENV,index,0,op,buffer,n,op==D2_ENV_SET?0:256);
}

static inline int d2_arguments(char *text, unsigned capacity) {
    return d2_request(D2_ARGS,0,0,0,text,0,capacity);
}

/* Absolute launch path, independent of later working directory changes. */
enum { D2_ARGS_PATH=1 };
static inline int d2_program_path(char *text,unsigned capacity) {
    return d2_request(D2_ARGS,0,0,D2_ARGS_PATH,text,0,capacity);
}

/* D2_STREAM returns a stdout chunk length or an event. D2_ENDED carries an int exit code.
 * D2_ANSWER resumes the child. */
enum { D2_ASK_KEY=-301, D2_ASK_LINE=-302, D2_STDIN=-303, D2_ENDED=-304 };

// Inherit the parent's working directory. Foreground launches return an exit code, background
// launches a PID.
static inline int d2_run(const char *name,const char *args,int mode,char *output,unsigned capacity) {
    char request[512];
    if (!name || !args || capacity>(mode==D2_STREAM?D2_CALL_MAX:D2_PACKET) || (capacity && !output)) return -22;
    unsigned n=0;
    for (unsigned k=0;k<2;k++) {
        const char *p=k?args:name;
        do {
            if (n==sizeof(request)) return -36;
            request[n++]=*p;
        } while (*p++);
    }
    // D2_CALL reuses the request address for the reply. The output buffer can be shorter than the
    // name.
    char *mail=capacity>=n?output:request;
    if (mail!=request) for (unsigned i=0;i<n;i++) mail[i]=request[i];
    int rc=d2_request(D2_EXEC,0,0,mode,mail,n,capacity);
    if (capacity && mode!=D2_STREAM) {
        if (rc<0) output[0]=0;
        else if (mail==request)
            for (unsigned i=0;i<capacity;i++) if (!(output[i]=request[i])) break;
    }
    return rc;
}

static inline int d2_exec(const char *name,const char *args,int background) {
    return d2_run(name,args,background?D2_ASYNC:0,0,0);
}

/* Address zero means the parent. Detached background tasks have no channel. */
static inline int d2_start_linked(const char *name,const char *args) {
    return d2_run(name,args,D2_LINK,0,0);
}
static inline int d2_post(unsigned peer,const void *data,unsigned bytes) {
    return d2_request(D2_POST,peer,0,0,data,bytes,0);
}
static inline int d2_receive(unsigned peer,void *data,unsigned bytes) {
    return d2_request(D2_RECEIVE,peer,0,0,data,0,bytes>D2_CALL_MAX?D2_CALL_MAX:bytes);
}

/* Only the process and its windows share this buffer. Returns a byte count. */
static inline int d2_clip_set(const void *src,unsigned bytes) {
    return d2_request(D2_CLIPBOARD,0,0,1,src,bytes,0);
}
static inline int d2_clip_get(void *dst,unsigned capacity) {
    return d2_request(D2_CLIPBOARD,0,0,0,dst,0,capacity);
}

static inline int d2_getcwd(char *buf,unsigned size) {
    return d2_request(D2_GETCWD,0,0,0,buf,0,size);
}

static inline int d2_disk_info(unsigned drive,d2_drive *d) {
    return d2_request(D2_DRIVE,drive,0,0,d,0,sizeof(*d));
}

/* Check the connection ID without reading the directory. */
/* Even an empty drive has a generation. Zero means no device. */
static inline unsigned d2_media_generation(unsigned drive) {
    int id=d2_request(D2_DRIVE,drive,0,1,0,0,0);
    return id>0?(unsigned)id:0;
}

static inline int d2_job_info(unsigned id,d2_job *job) {
    return d2_request(D2_PS,id,0,0,job,0,sizeof(*job));
}

/* Pass the last positive result back as cursor. Stop on zero. */
static inline int d2_next(const char *path,unsigned cursor,d2_dirent *out) {
    union { char name[256]; d2_dirent item; } u;
    unsigned n=0;
    do {
        if (n==sizeof(u.name)) return -36;
        u.name[n++]=*path;
    } while (*path++);
    int rc=d2_request(D2_DIRENT,cursor,0,0,&u,n,sizeof(u.item));
    if (rc>0) *out=u.item;
    return rc;
}

#endif
