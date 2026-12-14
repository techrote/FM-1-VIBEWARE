/* Prospective POSIX host-only implementation; not an admitted policy.
 * Requires a single-threaded CLI and a trusted output directory. No crash durability
 * or concurrent hostile-directory guarantee; Windows adapter remains separate. */
#ifndef WAV_STAGE_POSIX_H
#define WAV_STAGE_POSIX_H
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef __linux__
#include <sys/xattr.h>
#endif

typedef struct {
    int dir, work, work_created, work_valid, existing, staged, identity_valid;
    char *path, *name;
    char temp[80], work_name[80];
    struct stat work_identity;
    struct stat original, stage_identity;
    mode_t mode;
#ifdef __linux__
    int inherited_metadata;
    gid_t inherited_gid;
    void *inherited_acl;
    size_t inherited_acl_size;
#endif
} WavStage;
static int wav_same(const struct stat *a,const struct stat *b) {
    return a->st_dev==b->st_dev && a->st_ino==b->st_ino &&
        a->st_mode==b->st_mode && a->st_nlink==b->st_nlink &&
        a->st_uid==b->st_uid && a->st_gid==b->st_gid && a->st_size==b->st_size &&
        a->st_mtim.tv_sec==b->st_mtim.tv_sec && a->st_mtim.tv_nsec==b->st_mtim.tv_nsec &&
        a->st_ctim.tv_sec==b->st_ctim.tv_sec && a->st_ctim.tv_nsec==b->st_ctim.tv_nsec;
}
static int wav_dispose(WavStage *s) {
    int ok=1;
    if(s->staged) {
        struct stat named;
        /* The stage name may have been displaced. Never knowingly unlink
         * a foreign entry. This is not an atomic check-and-unlink. */
        if(!s->identity_valid) {
            errno=EAGAIN; perror("WAV stage identity unavailable"); ok=0;
        } else if(fstatat(s->work,s->temp,&named,AT_SYMLINK_NOFOLLOW)) {
            perror("WAV stage cleanup lookup"); ok=0;
        } else if(!S_ISREG(named.st_mode)||named.st_dev!=s->stage_identity.st_dev||
                  named.st_ino!=s->stage_identity.st_ino||named.st_nlink!=1) {
            errno=EAGAIN; perror("WAV stage cleanup ownership"); ok=0;
        } else if(unlinkat(s->work,s->temp,0)) {
            perror("WAV stage cleanup"); ok=0;
        }
    }
    if(s->work>=0) close(s->work);
    if(s->work_created) {
        struct stat named;
        if(!s->work_valid||fstatat(s->dir,s->work_name,&named,AT_SYMLINK_NOFOLLOW)||
           !S_ISDIR(named.st_mode)||named.st_dev!=s->work_identity.st_dev||
           named.st_ino!=s->work_identity.st_ino||unlinkat(s->dir,s->work_name,AT_REMOVEDIR)) {
            perror("WAV private directory cleanup"); ok=0;
        }
    }
    if(s->dir>=0) close(s->dir);
#ifdef __linux__
    free(s->inherited_acl);
#endif
    free(s->path); return ok;
}
/* Do not truncate or follow existing destinations when checking access. */
static int wav_check_existing(WavStage *s,struct stat *st) {
    struct stat before, after;
    if(fstatat(s->dir,s->name,&before,AT_SYMLINK_NOFOLLOW)) return 0;
    if(!S_ISREG(before.st_mode)||before.st_nlink!=1||before.st_uid!=geteuid()||
       (before.st_mode & 07000)) { errno=EPERM; return 0; }
    int fd=openat(s->dir,s->name,O_WRONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
    if(fd<0) return 0;
    int ok=!fstat(fd,&after) && wav_same(&before,&after);
    if(close(fd)) ok=0;
    if(!ok) { errno=EAGAIN; return 0; }
    *st=after; return 1;
}
#ifdef __linux__
/* Obtain actual kernel-generated creation metadata without exposing a named
 * probe. Stable default ACL and trusted directory are required. */
static int wav_capture_new_metadata(WavStage *s) {
    ssize_t size;
    int parentfd=openat(s->dir,".",O_RDONLY|O_DIRECTORY|O_CLOEXEC);
    if(parentfd>=0) {
        size=fgetxattr(parentfd,"system.posix_acl_default",NULL,0);
        int saved=errno;
        if(close(parentfd)) return 0;
        errno=saved;
    } else {
        /* O_PATH does not support fgetxattr; preserve search-only directories. */
        char path[64];
        snprintf(path,sizeof path,"/proc/self/fd/%d",s->dir);
        size=getxattr(path,"system.posix_acl_default",NULL,0);
    }
    if(size<0) return errno==ENODATA||errno==ENOTSUP;
    if(!size) { errno=EINVAL; return 0; }
#if defined(O_TMPFILE)
    int probe=openat(s->dir,".",O_TMPFILE|O_WRONLY|O_CLOEXEC,0666);
    if(probe<0) return 0;
    int ok=0; struct stat st;
    if(fstat(probe,&st)||st.st_nlink!=0||!S_ISREG(st.st_mode)) goto done;
    size=fgetxattr(probe,"system.posix_acl_access",NULL,0);
    if(size<0 && errno!=ENODATA) goto done;
    if(size>0) {
        s->inherited_acl=malloc((size_t)size);
        if(!s->inherited_acl||fgetxattr(probe,"system.posix_acl_access",s->inherited_acl,(size_t)size)!=size) goto done;
        s->inherited_acl_size=(size_t)size;
    }
    s->mode=st.st_mode&0777;
    s->inherited_gid=st.st_gid;
    s->inherited_metadata=1;
    ok=1;
done:
    if(close(probe)) ok=0;
    return ok;
#else
    errno=ENOTSUP; return 0;
#endif
}
static int wav_restore_new_metadata(WavStage *s,int stagefd) {
    if(!s->inherited_metadata) return 1;
    struct stat st;
    if(fstat(stagefd,&st)||st.st_gid!=s->inherited_gid) return 0;
    if(s->inherited_acl_size)
        return !fsetxattr(stagefd,"system.posix_acl_access",s->inherited_acl,s->inherited_acl_size,0);
    if(!fremovexattr(stagefd,"system.posix_acl_access")) return 1;
    return errno==ENODATA;
}
#endif
/* Keep the fully permission-restored stage inaccessible to other UIDs until
 * atomic publication. The destination parent must still be trusted. */
static int wav_private_directory(WavStage *s) {
    for(unsigned n=0;n<128;n++) {
        snprintf(s->work_name,sizeof s->work_name,".fm1-wav-%ld-%u.d",(long)getpid(),n);
        if(!strcmp(s->work_name,s->name)) continue;
        /* Private creation mode must not depend on the caller's umask. */
        mode_t mask=umask(0);
        int made=mkdirat(s->dir,s->work_name,0700);
        int saved=errno; umask(mask); errno=saved;
        if(!made) { s->work_created=1; break; }
        if(errno!=EEXIST) return 0;
    }
    if(!s->work_created) return 0;
    if(fstatat(s->dir,s->work_name,&s->work_identity,AT_SYMLINK_NOFOLLOW)||
       !S_ISDIR(s->work_identity.st_mode)||s->work_identity.st_uid!=geteuid()) return 0;
    s->work_valid=1;
    /* chmod can silently clear inherited setgid for a foreign group. */
    if((s->work_identity.st_mode&0777)!=0700 &&
       fchmodat(s->dir,s->work_name,0700|(s->work_identity.st_mode&S_ISGID),0)) return 0;
    s->work=openat(s->dir,s->work_name,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    struct stat actual;
    if(s->work<0||fstat(s->work,&actual)||actual.st_dev!=s->work_identity.st_dev||
       actual.st_ino!=s->work_identity.st_ino||actual.st_uid!=geteuid()||
       (actual.st_mode&0777)!=0700||actual.st_gid!=s->work_identity.st_gid||
       (actual.st_mode&S_ISGID)!=(s->work_identity.st_mode&S_ISGID)) return 0;
    return 1;
}
static FILE *wav_stage_open(WavStage *s,const char *path) {
    memset(s,0,sizeof *s); s->dir=-1; s->work=-1;
    s->path=strdup(path); if(!s->path) return NULL;
    char *slash=strrchr(s->path,'/'); const char *parent=".";
    s->name=s->path;
    if(slash) { *slash=0; parent=slash==s->path?"/":s->path; s->name=slash+1; }
    if(!*s->name||!strcmp(s->name,".")||!strcmp(s->name,"..")) goto fail;
#if defined(__linux__) && defined(O_PATH)
    s->dir=open(parent,O_PATH|O_DIRECTORY|O_CLOEXEC);
#else
    s->dir=open(parent,O_RDONLY|O_DIRECTORY|O_CLOEXEC);
#endif
    if(s->dir<0) goto fail;
    struct stat initial;
    if(!fstatat(s->dir,s->name,&initial,AT_SYMLINK_NOFOLLOW)) {
        if(!wav_check_existing(s,&s->original)||!wav_same(&initial,&s->original)) goto fail;
        s->existing=1; s->mode=s->original.st_mode&0777;
    } else {
        if(errno!=ENOENT) goto fail;
        mode_t mask=umask(077); umask(mask); s->mode=0666&~mask;
#ifdef __linux__
        if(!wav_capture_new_metadata(s)) goto fail;
#endif
    }
    if(!wav_private_directory(s)) goto fail;
    int fd=-1;
    for(unsigned n=0;n<128;n++) {
        snprintf(s->temp,sizeof s->temp,".fm1-wav-%ld-%u.tmp",(long)getpid(),n);
        if(!strcmp(s->temp,s->name)) continue;
        mode_t mask=umask(0);
        fd=openat(s->work,s->temp,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);
        int saved=errno; umask(mask); errno=saved;
        if(fd>=0) break;
        if(errno!=EEXIST) goto fail;
    }
    if(fd<0) goto fail;
    s->staged=1;
    if(fstat(fd,&s->stage_identity)) { close(fd); goto fail; }
    s->identity_valid=1;
    if(s->existing && s->stage_identity.st_gid!=s->original.st_gid) {
        close(fd); goto fail;
    }
    FILE *f=fdopen(fd,"wb"); if(!f) { close(fd); goto fail; }
    return f;
fail:
    wav_dispose(s); return NULL;
}
/* Refuse publication into a relocated directory if the requested pathname
 * no longer names the pinned parent. This is not atomic with rename. */
static int wav_parent_current(WavStage *s) {
    const char *parent=s->name==s->path?".":(*s->path?s->path:"/");
    struct stat pinned,named;
    if(fstat(s->dir,&pinned)||stat(parent,&named)) return 0;
    if(!S_ISDIR(named.st_mode)||pinned.st_dev!=named.st_dev||pinned.st_ino!=named.st_ino) {
        errno=EAGAIN; return 0;
    }
    return 1;
}
/* Preserve existing user attributes and access ACL, refusing unsupported metadata. */
#ifdef __linux__
static int wav_existing_metadata(WavStage *s,int stagefd,int verify) {
    int fd=openat(s->dir,s->name,O_RDWR|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
    if(fd<0) return 0;
    struct stat st;
    int ok=0;
    char *names=NULL;
    void *value=NULL, *check=NULL;
    if(fstat(fd,&st)||!wav_same(&st,&s->original)) goto done;
    if(!verify) {
        if(fremovexattr(stagefd,"system.posix_acl_access")&&errno!=ENODATA) goto done;
        if(flistxattr(stagefd,NULL,0)!=0) goto done;
    } else {
        struct stat actual;
        if(fstat(stagefd,&actual)||actual.st_uid!=st.st_uid||actual.st_gid!=st.st_gid||
           (actual.st_mode&07777)!=(st.st_mode&07777)) goto done;
    }
    ssize_t count=flistxattr(fd,NULL,0);
    if(count<0||(verify&&flistxattr(stagefd,NULL,0)!=count)) goto done;
    if(count) {
        names=malloc((size_t)count);
        if(!names||flistxattr(fd,names,(size_t)count)!=count) goto done;
        for(ssize_t pos=0;pos<count;) {
            const char *name=names+pos;
            const char *end=memchr(name,0,(size_t)(count-pos));
            if(!end||end==name||(strncmp(name,"user.",5)&&strcmp(name,"system.posix_acl_access"))) goto done;
            ssize_t size=fgetxattr(fd,name,NULL,0);
            if(size<0) goto done;
            value=malloc(size?(size_t)size:1);
            if(!value||fgetxattr(fd,name,value,(size_t)size)!=size) goto done;
            if(verify) {
                check=malloc(size?(size_t)size:1);
                if(!check||fgetxattr(stagefd,name,NULL,0)!=size||
                   fgetxattr(stagefd,name,check,(size_t)size)!=size||memcmp(value,check,(size_t)size)) goto done;
                free(check); check=NULL;
            } else if(fsetxattr(stagefd,name,value,(size_t)size,XATTR_CREATE)) goto done;
            free(value); value=NULL;
            pos+=(ssize_t)(end-name)+1;
        }
    }
    if(fstat(fd,&st)||!wav_same(&st,&s->original)) goto done;
    ok=1;
done:
    free(check); free(value); free(names);
    if(close(fd)) ok=0;
    return ok;
}
#endif
static int wav_stage_finish(WavStage *s,FILE *f,int complete) {
    int ok=complete&&!ferror(f); struct stat current, temp;
    if(ok && fflush(f)) ok=0;
    if(ferror(f)) ok=0;
#ifdef __linux__
    if(ok && !s->existing && !wav_restore_new_metadata(s,fileno(f))) {
        fprintf(stderr,"WAV inherited ACL preservation refused\n"); ok=0;
    }
    if(ok && s->existing && !wav_existing_metadata(s,fileno(f),0)) {
        fprintf(stderr,"WAV metadata preservation refused\n"); ok=0;
    }
#endif
    if(ok && fchmod(fileno(f),s->mode)) ok=0;
#ifdef __linux__
    if(ok && s->existing && !wav_existing_metadata(s,fileno(f),1)) {
        fprintf(stderr,"WAV metadata readback refused\n"); ok=0;
    }
#endif
    if(fclose(f)) ok=0;
    if(ok && (fstatat(s->work,s->temp,&temp,AT_SYMLINK_NOFOLLOW)||
        temp.st_dev!=s->stage_identity.st_dev||temp.st_ino!=s->stage_identity.st_ino||
        temp.st_nlink!=1||!S_ISREG(temp.st_mode))) ok=0;
    if(ok && s->existing) {
        /* Final revalidation narrows but cannot eliminate check/rename races. */
        if(!wav_check_existing(s,&current)||!wav_same(&current,&s->original)) ok=0;
        if(ok && !wav_parent_current(s)) { perror("WAV parent changed"); ok=0; }
        if(ok && renameat(s->work,s->temp,s->dir,s->name)) ok=0;
        else if(ok) s->staged=0;
    } else if(ok) {
        /* A single no-replace rename avoids a second hard link and the
         * post-publication cleanup failure that used to block retries. */
#if defined(__linux__) && defined(RENAME_NOREPLACE)
        if(!wav_parent_current(s)) { perror("WAV parent changed"); ok=0; }
        else if(renameat2(s->work,s->temp,s->dir,s->name,RENAME_NOREPLACE)) {
            perror("WAV no-replace publication"); ok=0;
        } else s->staged=0;
#else
        errno=ENOTSUP; perror("WAV no-replace publication"); ok=0;
#endif
    }
    int clean=wav_dispose(s);
    /* Publication is irreversible here. Report residual cleanup separately;
     * a failed rename or incomplete render still returns failure. */
    if(ok && !clean) fprintf(stderr,"WAV published; private staging cleanup incomplete\n");
    return ok;
}
#endif
