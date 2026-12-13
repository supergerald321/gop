#include "gop.h"
#include <cstdio>
#include <cstring>
#include <climits>
using namespace std;

static unsigned le(const unsigned char *p) {
    return p[0]+256u*p[1]+65536u*p[2]+16777216u*p[3];
}
static int read_wave(gop_engine *e,FILE *f) {
    unsigned char b[4096];
    if (fread(b,1,12,f)!=12 || memcmp(b,"RIFF",4) || memcmp(b+8,"WAVE",4)
        || le(b+4)<4) return GOP_AUDIO;
    unsigned left=le(b+4)-4;
    bool valid=false;
    while (left>=8 && fread(b,1,8,f)==8) {
        unsigned n=le(b+4);
        left-=8;
        if (n>left || n>=INT_MAX || n+(n&1)>left) return GOP_AUDIO;
        left-=n+(n&1);
        if (!memcmp(b,"fmt ",4)) {
            if (n<16 || fread(b,1,16,f)!=16 || le(b)!=65537 ||
                le(b+4)!=16000 || le(b+8)!=32000 || le(b+12)!=1048578) return GOP_AUDIO;
            valid=true;
            n-=16;
        } else if (!memcmp(b,"data",4)) {
            if (!valid || !n || n%2 || n>3840000) return GOP_AUDIO;
            while (n) {
                unsigned size=n>sizeof(b)?sizeof(b):n;
                if (fread(b,1,size,f)!=size) return GOP_AUDIO;
                short samples[2048];
                for (unsigned i=0;i<size;i+=2) samples[i/2]=short(b[i]+256*b[i+1]);
                int rc=gop_feed(e,samples,size/2);
                if (rc) return rc;
                n-=size;
            }
            return GOP_OK;
        }
        if (fseek(f,n+(n&1),SEEK_CUR)) return GOP_AUDIO;
    }
    return GOP_AUDIO;
}
int gop_wav(gop_engine *e,const char *path) {
    if (!e || !path) return GOP_INVALID;
    int rc=gop_reset(e);
    if (rc) return rc;
    FILE *f=fopen(path,"rb");
    if (!f) return GOP_AUDIO;
    rc=read_wave(e,f);
    fclose(f);
    if (rc) gop_reset(e);
    return rc;
}

#ifdef _WIN32
#include <windows.h>
#include <mmsystem.h>
static int capture(gop_engine *e,int frames) {
    WAVEFORMATEX fmt={WAVE_FORMAT_PCM,1,16000,32000,2,16,0};
    HWAVEIN mic;
    if (waveInOpen(&mic,WAVE_MAPPER,&fmt,0,0,CALLBACK_NULL)) return GOP_AUDIO;
    short samples[4][320];
    WAVEHDR buffers[4]={0};
    int rc=GOP_OK;
    for (int i=0;i<4;i++) {
        buffers[i].lpData=(LPSTR)samples[i];
        buffers[i].dwBufferLength=640;
        if (waveInPrepareHeader(mic,&buffers[i],sizeof(WAVEHDR)) ||
            waveInAddBuffer(mic,&buffers[i],sizeof(WAVEHDR))) rc=GOP_AUDIO;
    }
    if (waveInStart(mic)) rc=GOP_AUDIO;
    for (int i=0;!rc && i<frames;i++) {
        WAVEHDR *b=&buffers[i%4];
        DWORD start=GetTickCount();
        while (!(b->dwFlags&WHDR_DONE) && GetTickCount()-start<2000) Sleep(2);
        if (!(b->dwFlags&WHDR_DONE) || b->dwBytesRecorded!=640) rc=GOP_AUDIO;
        else rc=gop_feed(e,samples[i%4],320);
        if (gop_vad(e)==GOP_ENDED) break;
        if (!rc && waveInAddBuffer(mic,b,sizeof(*b))) rc=GOP_AUDIO;
    }
    waveInReset(mic);
    for (int i=0;i<4;i++) waveInUnprepareHeader(mic,&buffers[i],sizeof(WAVEHDR));
    waveInClose(mic);
    return rc;
}
#elif defined(__linux__) && !defined(__ANDROID__)
#include <dlfcn.h>
static int capture(gop_engine *e,int frames) {
    void *lib=dlopen("libasound.so.2",RTLD_NOW);
    if (!lib) return GOP_AUDIO;
    typedef int (*Open)(void **,const char *,int,int);
    typedef int (*Params)(void *,int,int,unsigned,unsigned,int,unsigned);
    typedef long (*Read)(void *,void *,unsigned long);
    typedef int (*Close)(void *);
    Open open_pcm=(Open)dlsym(lib,"snd_pcm_open");
    Params params=(Params)dlsym(lib,"snd_pcm_set_params");
    Read read_pcm=(Read)dlsym(lib,"snd_pcm_readi");
    Close close_pcm=(Close)dlsym(lib,"snd_pcm_close");
    void *pcm=NULL;
    int rc=GOP_AUDIO;
    if (open_pcm && params && read_pcm && close_pcm && !open_pcm(&pcm,"default",1,0)) {
        // ALSA S16_LE, interleaved, mono
        if (!params(pcm,2,3,1,16000,1,100000)) {
            for (int i=0;i<frames;i++) {
                short buf[320];
                long n=read_pcm(pcm,buf,320);
                rc=n>0 ? gop_feed(e,buf,int(n)) : GOP_AUDIO;
                if (rc || gop_vad(e)==GOP_ENDED) break;
            }
        }
        close_pcm(pcm);
    }
    dlclose(lib);
    return rc;
}
#else
static int capture(gop_engine *,int) { return GOP_AUDIO; }
#endif
int gop_record(gop_engine *e,int seconds) {
    if (!e || seconds<1 || seconds>120) return GOP_INVALID;
    int rc=gop_reset(e);
    if (!rc) rc=capture(e,seconds*50);
    if (rc) gop_reset(e);
    return rc;
}
