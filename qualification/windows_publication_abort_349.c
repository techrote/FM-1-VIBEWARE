#include <stdio.h>
#include <string.h>
#include "../instruments/voxform/audition_wav.h"
int main(int argc,char **argv) {
    if(argc!=2) return 2;
    SpeechWav s; FILE *f=speech_wav_open(&s,argv[1]);
    if(!f) return 3;
    if(fwrite("partial recording",1,17,f)!=17) {speech_wav_finish(&s,f,0); return 4;}
    HANDLE other=CreateFileW(s.pending,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
                             NULL,OPEN_EXISTING,0,NULL);
    if(other!=INVALID_HANDLE_VALUE) {CloseHandle(other);speech_wav_finish(&s,f,0);return 5;}
    if(GetLastError()!=ERROR_SHARING_VIOLATION) {speech_wav_finish(&s,f,0);return 6;}
    /* Expand the completed stage ACL, as a failure-path fixture; the still
       exclusive payload handle must prevent even the current user reading. */
    WCHAR name[MAX_PATH]; HANDLE ref=fm1_win_temp(&s,name,L"probe-ref",0);
    Fm1WinMeta m={0};
    int good=ref!=INVALID_HANDLE_VALUE&&fm1_win_meta(ref,&m)&&
        SetFileSecurityW(s.pending,DACL_SECURITY_INFORMATION|UNPROTECTED_DACL_SECURITY_INFORMATION,m.sd);
    if(good) {
        other=CreateFileW(s.pending,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,0,NULL);
        good=other==INVALID_HANDLE_VALUE&&GetLastError()==ERROR_SHARING_VIOLATION;
        if(other!=INVALID_HANDLE_VALUE) CloseHandle(other);
    }
    fm1_win_meta_free(&m);
    if(ref!=INVALID_HANDLE_VALUE&&!fm1_win_discard(&s,ref))good=0;
    int aborted=speech_wav_finish(&s,f,0);
    return good&&!aborted?0:7;
}
