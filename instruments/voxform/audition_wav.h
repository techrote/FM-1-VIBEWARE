/* Host audition WAV transaction adapter. Linux uses the existing prospective
 * Xenoresonator stage; Windows has a bounded prospective transaction path;
 * other non-Linux hosts retain checked direct output. No change to synthesis or target. */
#ifndef FM1_SPEECH_AUDITION_WAV_H
#define FM1_SPEECH_AUDITION_WAV_H
#ifdef __linux__
#include "../xenoresonator/wav_stage_posix.h"
typedef WavStage SpeechWav;
static FILE *speech_wav_open(SpeechWav *s,const char *path) {
    return wav_stage_open(s,path);
}
static int speech_wav_finish(SpeechWav *s,FILE *f,int complete) {
    return wav_stage_finish(s,f,complete);
}
#elif defined(_WIN32)
/* Candidate ordinary local NTFS transaction. Exclusive handle remains open
 * across ACL transfer and rename; no pathname reopen of staged payload.
 * Unsupported metadata is refused, not silently replaced. No race/crash
 * durability or SACL/integrity claim. */
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600
#endif
#include <windows.h>
#include <aclapi.h>
#include <sddl.h>
#include <io.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
typedef struct {
    HANDLE stage;
    PSECURITY_DESCRIPTOR private_sd;
    WCHAR dst[MAX_PATH], pending[MAX_PATH], recovery[MAX_PATH];
} SpeechWav;
typedef struct {
    PSECURITY_DESCRIPTOR sd;
    PSID owner, group;
    PACL acl;
    SECURITY_DESCRIPTOR_CONTROL control;
    BY_HANDLE_FILE_INFORMATION info;
} Fm1WinMeta;
static void fm1_win_error(const char *phase) {
    fprintf(stderr,"WAV Windows transaction %s (error %lu)\n",phase,(unsigned long)GetLastError());
}
static void fm1_win_meta_free(Fm1WinMeta *m) {
    if(m->sd) LocalFree(m->sd);
    memset(m,0,sizeof *m);
}
static int fm1_win_meta(HANDLE h,Fm1WinMeta *m) {
    DWORD revision=0;
    memset(m,0,sizeof *m);
    if(!GetFileInformationByHandle(h,&m->info) ||
       GetSecurityInfo(h,SE_FILE_OBJECT,OWNER_SECURITY_INFORMATION|GROUP_SECURITY_INFORMATION|DACL_SECURITY_INFORMATION,
                       &m->owner,&m->group,&m->acl,NULL,&m->sd)!=ERROR_SUCCESS ||
       !GetSecurityDescriptorControl(m->sd,&m->control,&revision) ||
       !m->owner || !m->group || !m->acl || !IsValidAcl(m->acl)) {
        fm1_win_meta_free(m); return 0;
    }
    return 1;
}
static int fm1_win_acl_equal(PACL a,PACL b) {
    if(a->AclRevision!=b->AclRevision || a->AceCount!=b->AceCount) return 0;
    for(DWORD i=0;i<a->AceCount;i++) {
        void *x=NULL,*y=NULL;
        if(!GetAce(a,i,&x)||!GetAce(b,i,&y)) return 0;
        ACE_HEADER *p=(ACE_HEADER*)x,*q=(ACE_HEADER*)y;
        if(p->AceSize!=q->AceSize || memcmp(p,q,p->AceSize)) return 0;
    }
    return 1;
}
/* GetSecurityInfo and GetFileSecurityW may expose different inherited
 * ACE flags for the same file. The external pathname descriptor is the
 * acceptance identity; authenticate that pathname against the held handle
 * before and after reading it. No adversarial rename-race guarantee. */
static int fm1_win_path_identity(HANDLE held,const WCHAR *path) {
    HANDLE q=CreateFileW(path,FILE_READ_ATTRIBUTES|READ_CONTROL,
                         FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,
                         FILE_FLAG_OPEN_REPARSE_POINT,NULL);
    if(q==INVALID_HANDLE_VALUE) return 0;
    BY_HANDLE_FILE_INFORMATION a,b;
    int ok=GetFileInformationByHandle(held,&a)&&GetFileInformationByHandle(q,&b)&&
        a.dwVolumeSerialNumber==b.dwVolumeSerialNumber&&a.nFileIndexHigh==b.nFileIndexHigh&&a.nFileIndexLow==b.nFileIndexLow;
    CloseHandle(q); return ok;
}
static int fm1_win_meta_path(HANDLE h,const WCHAR *path,Fm1WinMeta *m) {
    DWORD n=0,revision=0; BOOL def=FALSE,present=FALSE;
    const SECURITY_INFORMATION which=OWNER_SECURITY_INFORMATION|GROUP_SECURITY_INFORMATION|DACL_SECURITY_INFORMATION;
    memset(m,0,sizeof *m);
    if(!GetFileInformationByHandle(h,&m->info)||!fm1_win_path_identity(h,path)) return 0;
    GetFileSecurityW(path,which,NULL,0,&n);
    if(!n||n>1024u*1024u||(m->sd=LocalAlloc(LMEM_FIXED,n))==NULL||
       !GetFileSecurityW(path,which,m->sd,n,&n)||
       !GetSecurityDescriptorOwner(m->sd,&m->owner,&def)||
       !GetSecurityDescriptorGroup(m->sd,&m->group,&def)||
       !GetSecurityDescriptorDacl(m->sd,&present,&m->acl,&def)||!present||
       !GetSecurityDescriptorControl(m->sd,&m->control,&revision)||
       !m->owner||!m->group||!m->acl||!IsValidAcl(m->acl)||!fm1_win_path_identity(h,path)) {
        fm1_win_meta_free(m); return 0;
    }
    Fm1WinMeta view={0};
    if(fm1_win_meta(h,&view)&&(!fm1_win_acl_equal(m->acl,view.acl)||((m->control&0x150cu)!=(view.control&0x150cu))))
        fprintf(stderr,"WAV path/handle descriptor distinction: path-control=%x handle-control=%x path-ACE=%u handle-ACE=%u\n",
                (unsigned)m->control,(unsigned)view.control,(unsigned)m->acl->AceCount,(unsigned)view.acl->AceCount);
    fm1_win_meta_free(&view); return 1;
}
static int fm1_win_same(const Fm1WinMeta *a,const Fm1WinMeta *b,int creation) {
    const unsigned mask=0x150cu;
    return EqualSid(a->owner,b->owner)&&EqualSid(a->group,b->group)&&
        ((a->control&mask)==(b->control&mask))&&fm1_win_acl_equal(a->acl,b->acl)&&
        a->info.dwFileAttributes==b->info.dwFileAttributes&&
        (!creation||CompareFileTime(&a->info.ftCreationTime,&b->info.ftCreationTime)==0);
}
static int fm1_win_streams(HANDLE h) {
    /* FILE_STREAM_INFO layout; aligned storage and a bounded single unnamed stream. */
    typedef struct { DWORD next,len; LARGE_INTEGER size,alloc; WCHAR name[1]; } Stream;
    union { LARGE_INTEGER align; unsigned char bytes[4096]; } buf;
    if(!GetFileInformationByHandleEx(h,FileStreamInfo,buf.bytes,sizeof buf.bytes)) return 0;
    Stream *s=(Stream*)buf.bytes;
    return s->next==0 && s->len==7*sizeof(WCHAR) && !memcmp(s->name,L"::$DATA",7*sizeof(WCHAR));
}
static int fm1_win_supported(HANDLE h,const Fm1WinMeta *m) {
    DWORD a=m->info.dwFileAttributes;
    int streams=fm1_win_streams(h);
    if((a!=FILE_ATTRIBUTE_NORMAL&&a!=FILE_ATTRIBUTE_ARCHIVE)||m->info.nNumberOfLinks!=1||
       !(m->control&SE_DACL_PRESENT)||(m->control&(SE_DACL_PROTECTED|SE_DACL_AUTO_INHERITED|SE_DACL_AUTO_INHERIT_REQ))||
       !streams) {
        fprintf(stderr,"WAV unsupported metadata: attrs=%lu links=%lu control=%x unnamed-stream=%d\n",
                (unsigned long)a,(unsigned long)m->info.nNumberOfLinks,(unsigned)m->control,streams);
        return 0;
    }
    for(DWORD i=0;i<m->acl->AceCount;i++) {
        void *p=NULL;
        if(!GetAce(m->acl,i,&p)) return 0;
        ACE_HEADER *a=(ACE_HEADER*)p;
        if((a->AceType!=ACCESS_ALLOWED_ACE_TYPE&&a->AceType!=ACCESS_DENIED_ACE_TYPE)||(a->AceFlags&INHERITED_ACE)) return 0;
    }
    return 1;
}
static PSECURITY_DESCRIPTOR fm1_win_private(void) {
    HANDLE token=NULL; DWORD n=0; TOKEN_USER *u=NULL;
    LPWSTR sid=NULL; PSECURITY_DESCRIPTOR sd=NULL;
    WCHAR sddl[256];
    if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&token)) return NULL;
    GetTokenInformation(token,TokenUser,NULL,0,&n);
    if(n && (u=(TOKEN_USER*)malloc(n))!=NULL &&
       GetTokenInformation(token,TokenUser,u,n,&n) && ConvertSidToStringSidW(u->User.Sid,&sid)) {
        int count=_snwprintf(sddl,256,L"D:P(A;;FA;;;%ls)",sid);
        if(count>0&&count<256) ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl,SDDL_REVISION_1,&sd,NULL);
    }
    if(sid) LocalFree(sid);
    free(u); CloseHandle(token); return sd;
}
static int fm1_win_restore_private(SpeechWav *s,HANDLE h) {
    BOOL present=FALSE,def=FALSE; PACL acl=NULL;
    return GetSecurityDescriptorDacl(s->private_sd,&present,&acl,&def)&&present&&acl&&
        SetSecurityInfo(h,SE_FILE_OBJECT,DACL_SECURITY_INFORMATION|PROTECTED_DACL_SECURITY_INFORMATION,NULL,NULL,acl,NULL)==ERROR_SUCCESS;
}
static int fm1_win_discard(SpeechWav *s,HANDLE h) {
    FILE_DISPOSITION_INFO di={TRUE};
    if(SetFileInformationByHandle(h,FileDispositionInfo,&di,sizeof di)) return CloseHandle(h)!=0;
    /* Never intentionally unlock a permission-expanded abandoned recording. */
    int restored=fm1_win_restore_private(s,h);
    fm1_win_error(restored?"delete failed; retained private stage":"delete and re-protect failed");
    CloseHandle(h); return 0;
}
static int fm1_win_private_matches(SpeechWav *s,HANDLE h) {
    Fm1WinMeta m={0}; BOOL present=FALSE,def=FALSE; PACL expected=NULL;
    void *p=NULL;
    int ok=GetSecurityDescriptorDacl(s->private_sd,&present,&expected,&def)&&present&&expected&&
        expected->AceCount==1&&GetAce(expected,0,&p)&&fm1_win_meta(h,&m)&&
        (m.control&SE_DACL_PROTECTED)&&fm1_win_acl_equal(expected,m.acl)&&
        EqualSid(m.owner,&((ACCESS_ALLOWED_ACE*)p)->SidStart);
    fm1_win_meta_free(&m); return ok;
}
static int fm1_win_name(SpeechWav *s,WCHAR *name,const WCHAR *kind) {
    static volatile LONG serial=0;
    WCHAR *last=wcsrchr(s->dst,L'\\');
    if(!last) return 0;
    size_t prefix=(size_t)(last-s->dst)+1;
    memcpy(name,s->dst,prefix*sizeof(WCHAR));
    int n=_snwprintf(name+prefix,MAX_PATH-prefix,L".fm1-wav-%ls-%08lx-%08lx.tmp",kind,
                     (unsigned long)GetCurrentProcessId(),(unsigned long)InterlockedIncrement(&serial));
    return n>0&&(size_t)n<MAX_PATH-prefix;
}
static HANDLE fm1_win_temp(SpeechWav *s,WCHAR *name,const WCHAR *kind,int privacy) {
    SECURITY_ATTRIBUTES sa={sizeof sa,s->private_sd,FALSE};
    for(int i=0;i<64;i++) {
        if(!fm1_win_name(s,name,kind)) break;
        HANDLE h=CreateFileW(name,GENERIC_READ|GENERIC_WRITE|DELETE|READ_CONTROL|WRITE_DAC,0,
                            privacy?&sa:NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
        if(h!=INVALID_HANDLE_VALUE) {
            if(!privacy||fm1_win_private_matches(s,h)) return h;
            fm1_win_error("private-at-creation descriptor mismatch");
            fm1_win_discard(s,h); return INVALID_HANDLE_VALUE;
        }
        if(GetLastError()!=ERROR_FILE_EXISTS&&GetLastError()!=ERROR_ALREADY_EXISTS) break;
    }
    return INVALID_HANDLE_VALUE;
}
static int fm1_win_crt_reference(SpeechWav *s,Fm1WinMeta *desired) {
    /* Match the renderer's ordinary CRT-created file semantics, not an
     * access-broadened Win32 CREATE_NEW reference. Exclusive creation prevents
     * collisions; the reference contains NO recording bytes. */
    WCHAR name[MAX_PATH];
    for(int i=0;i<64;i++) {
        if(!fm1_win_name(s,name,L"reference")) return 0;
        int fd=_wopen(name,_O_BINARY|_O_RDWR|_O_CREAT|_O_EXCL|_O_NOINHERIT,_S_IREAD|_S_IWRITE);
        if(fd<0) {
            if(errno==EEXIST) continue;
            return 0;
        }
        HANDLE h=(HANDLE)_get_osfhandle(fd);
        int got=fm1_win_meta_path(h,name,desired);
        int ok=got&&fm1_win_supported(h,desired);
        BY_HANDLE_FILE_INFORMATION id;
        int have_id=GetFileInformationByHandle(h,&id)!=0;
        if(_close(fd)) ok=0;
        HANDLE del=CreateFileW(name,DELETE|READ_CONTROL|WRITE_DAC,0,NULL,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,NULL);
        if(del==INVALID_HANDLE_VALUE) return 0;
        BY_HANDLE_FILE_INFORMATION actual;
        if(!have_id||!GetFileInformationByHandle(del,&actual)||
           actual.dwVolumeSerialNumber!=id.dwVolumeSerialNumber||
           actual.nFileIndexHigh!=id.nFileIndexHigh||actual.nFileIndexLow!=id.nFileIndexLow) {
            CloseHandle(del); return 0;
        }
        if(!fm1_win_discard(s,del)) ok=0;
        return ok;
    }
    return 0;
}
static int fm1_win_path(SpeechWav *s,const char *path) {
    WCHAR in[MAX_PATH],volume[4],fs[32];
    if(!MultiByteToWideChar(CP_ACP,MB_ERR_INVALID_CHARS,path,-1,in,MAX_PATH)) return 0;
    DWORD n=GetFullPathNameW(in,MAX_PATH,s->dst,NULL);
    if(n<4||n>=MAX_PATH||s->dst[1]!=L':'||s->dst[2]!=L'\\'||wcschr(s->dst+2,L':')) return 0;
    memcpy(volume,s->dst,3*sizeof(WCHAR)); volume[3]=0;
    if(GetDriveTypeW(volume)!=DRIVE_FIXED||!GetVolumeInformationW(volume,NULL,0,NULL,NULL,NULL,fs,32)||wcscmp(fs,L"NTFS")) return 0;
    /* Refuse reparse parent components in this bounded path; no namespace-race claim. */
    for(WCHAR *p=s->dst+3;*p;p++) if(*p==L'\\') {
        *p=0; DWORD a=GetFileAttributesW(s->dst); *p=L'\\';
        if(a==INVALID_FILE_ATTRIBUTES||!(a&FILE_ATTRIBUTE_DIRECTORY)||(a&FILE_ATTRIBUTE_REPARSE_POINT)) return 0;
    }
    return 1;
}
static FILE *speech_wav_open(SpeechWav *s,const char *path) {
    memset(s,0,sizeof *s); s->stage=INVALID_HANDLE_VALUE;
    if(!fm1_win_path(s,path)||(s->private_sd=fm1_win_private())==NULL) return NULL;
    s->stage=fm1_win_temp(s,s->pending,L"stage",1);
    if(s->stage!=INVALID_HANDLE_VALUE) {
        HANDLE d=NULL;
        if(DuplicateHandle(GetCurrentProcess(),s->stage,GetCurrentProcess(),&d,0,FALSE,DUPLICATE_SAME_ACCESS)) {
            int fd=_open_osfhandle((intptr_t)d,_O_BINARY|_O_RDWR);
            if(fd>=0) {
                FILE *f=_fdopen(fd,"w+b"); if(f) return f;
                _close(fd);
            } else CloseHandle(d);
        }
        fm1_win_discard(s,s->stage);
    }
    LocalFree(s->private_sd); return NULL;
}
static int fm1_win_write(HANDLE h,const void *p,DWORD len) {
    DWORD n=0; return WriteFile(h,p,len,&n,NULL)&&n==len;
}
static int fm1_win_backup(HANDLE original,HANDLE recovery,const Fm1WinMeta *m) {
    /* Private recovery container: magic, descriptor length, original creation
     * FILETIME, attributes, self-relative descriptor, then exact original bytes. */
    DWORD len=GetSecurityDescriptorLength(m->sd);
    if(!len||!fm1_win_write(recovery,"FM1REC1\n",8)||!fm1_win_write(recovery,&len,sizeof len)||
       !fm1_win_write(recovery,&m->info.ftCreationTime,sizeof(FILETIME))||
       !fm1_win_write(recovery,&m->info.dwFileAttributes,sizeof(DWORD))||!fm1_win_write(recovery,m->sd,len)) return 0;
    unsigned char buf[16384]; DWORD n=0;
    do {
        if(!ReadFile(original,buf,sizeof buf,&n,NULL)||(n&&!fm1_win_write(recovery,buf,n))) return 0;
    } while(n);
    return FlushFileBuffers(recovery)!=0;
}
static int fm1_win_identity(HANDLE h,const Fm1WinMeta *m) {
    BY_HANDLE_FILE_INFORMATION x;
    return GetFileInformationByHandle(h,&x)&&x.dwVolumeSerialNumber==m->info.dwVolumeSerialNumber&&
        x.nFileIndexHigh==m->info.nFileIndexHigh&&x.nFileIndexLow==m->info.nFileIndexLow;
}
static int speech_wav_finish(SpeechWav *s,FILE *f,int complete) {
    HANDLE old=INVALID_HANDLE_VALUE,backup=INVALID_HANDLE_VALUE;
    Fm1WinMeta desired={0},prepared={0},after={0};
    int existing=0,renamed=0,ok=0,backup_ready=0;
    if(ferror(f)||fflush(f)||_commit(_fileno(f))) complete=0;
    if(fclose(f)) complete=0;
    if(!complete) goto done;
    old=CreateFileW(s->dst,GENERIC_READ|READ_CONTROL,FILE_SHARE_READ|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,
                    FILE_FLAG_OPEN_REPARSE_POINT,NULL);
    if(old==INVALID_HANDLE_VALUE) {
        if(GetLastError()!=ERROR_FILE_NOT_FOUND) goto done;
        if(!fm1_win_crt_reference(s,&desired)) {
            fm1_win_error("new CRT reference metadata"); goto done;
        }
    } else {
        existing=1;
        if(!fm1_win_meta_path(old,s->dst,&desired)||!fm1_win_supported(old,&desired)) { fm1_win_error("existing metadata"); goto done; }
        backup=fm1_win_temp(s,s->recovery,L"recovery",1);
        if(backup==INVALID_HANDLE_VALUE||!fm1_win_backup(old,backup,&desired)) { fm1_win_error("recovery copy"); goto done; }
        backup_ready=1;
    }
    if(existing&&!SetFileTime(s->stage,&desired.info.ftCreationTime,NULL,NULL)) { fm1_win_error("creation time"); goto done; }
    /* SetFileSecurityW is the documented file-specific descriptor setter.
     * Keep the data handle exclusive through this pathname-based metadata
     * operation; authenticate the resulting descriptor on that SAME handle.
     * No adversarial parent-namespace race claim. */
    if(!SetFileSecurityW(s->pending,DACL_SECURITY_INFORMATION|UNPROTECTED_DACL_SECURITY_INFORMATION,desired.sd)) {
        fm1_win_error("file-specific ACL transfer"); goto done;
    }
    if(!fm1_win_meta_path(s->stage,s->pending,&prepared)||!fm1_win_same(&desired,&prepared,existing)||!fm1_win_streams(s->stage)) {
        fprintf(stderr,"WAV ACL preflight mismatch controls=%x/%x attrs=%lu/%lu\n",
                (unsigned)desired.control,(unsigned)prepared.control,
                (unsigned long)desired.info.dwFileAttributes,(unsigned long)prepared.info.dwFileAttributes);
        goto done;
    }
    if(existing) {
        HANDLE check=CreateFileW(s->dst,GENERIC_READ|READ_CONTROL,FILE_SHARE_READ|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,
                                 FILE_FLAG_OPEN_REPARSE_POINT,NULL);
        int same=check!=INVALID_HANDLE_VALUE&&fm1_win_identity(check,&desired);
        if(check!=INVALID_HANDLE_VALUE) CloseHandle(check);
        if(!same) goto done;
        /* Legacy FileRenameInfo may reject open destination handles. The
         * final close-to-rename namespace interval is not race-qualified. */
        CloseHandle(old); old=INVALID_HANDLE_VALUE;
    }
    {
        size_t bytes=wcslen(s->dst)*sizeof(WCHAR), size=sizeof(FILE_RENAME_INFO)+bytes+sizeof(WCHAR);
        FILE_RENAME_INFO *ri=(FILE_RENAME_INFO*)calloc(1,size);
        if(!ri) goto done;
        ri->ReplaceIfExists=(BOOLEAN)existing; ri->FileNameLength=(DWORD)bytes;
        memcpy(ri->FileName,s->dst,bytes);
        renamed=SetFileInformationByHandle(s->stage,FileRenameInfo,ri,(DWORD)size)!=0;
        free(ri);
    }
    if(!renamed) { fm1_win_error("handle rename failed"); goto done; }
    if(!fm1_win_meta_path(s->stage,s->dst,&after)||!fm1_win_same(&desired,&after,existing)||!fm1_win_streams(s->stage)) {
        fm1_win_error("post-rename metadata mismatch"); goto done;
    }
    ok=1;
done:
    if(!ok&&complete) fm1_win_error("publication refused or postcheck failed");
    if(old!=INVALID_HANDLE_VALUE) CloseHandle(old);
    if(renamed) {
        if(!CloseHandle(s->stage)) ok=0;
    } else if(!fm1_win_discard(s,s->stage)) ok=0;
    if(backup!=INVALID_HANDLE_VALUE) {
        if(backup_ready&&!ok&&renamed) {
            fprintf(stderr,"WAV original recovery retained: %ls\n",s->recovery);
            CloseHandle(backup);
        } else if(!fm1_win_discard(s,backup)) ok=0;
    }
    fm1_win_meta_free(&after); fm1_win_meta_free(&prepared); fm1_win_meta_free(&desired);
    LocalFree(s->private_sd); return ok;
}
#else
typedef struct { int unused; } SpeechWav;
static FILE *speech_wav_open(SpeechWav *s,const char *path) {
    (void)s; return fopen(path,"wb");
}
static int speech_wav_finish(SpeechWav *s,FILE *f,int complete) {
    (void)s; if(fclose(f)) complete=0; return complete;
}
#endif
#endif
