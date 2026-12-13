#include "gop.h"
#include <stdio.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"Failed at %d: %s\n",__LINE__,#x); return 1; } } while(0)
int main(int argc,char **argv) {
    const char *choices[]={"go forward two meters","go forward ten meters"};
    const char *outside[]={"ship","sheep","shop"};
    const char *duplicate[]={"go forward ten meters","GO FORWARD TEN METERS."};
    short samples[213]={0};
    gop_engine *e=gop_create();
    gop_result r;
    int i,n;
    FILE *f;
    CHECK(argc==3 && e);
    CHECK(gop_load(e,argv[1])==GOP_OK);
    for (i=0;i<100;i++) CHECK(!gop_feed(e,samples,213));
    CHECK(gop_choose(e,outside,3,&r)==GOP_SILENCE && r.choice==-1);
    CHECK(!gop_reset(e));
    f=fopen(argv[2],"rb");
    CHECK(f);
    while ((n=(int)fread(samples,2,213,f))>0) CHECK(!gop_feed(e,samples,n));
    fclose(f);
    CHECK(gop_vad(e)!=GOP_WAITING);
    CHECK(!gop_free_speech(e,&r));
    CHECK(!strcmp(r.text,choices[1]) && r.word_count==4 && r.phone_count>10);
    CHECK(r.recognition>0 && r.recognition<=1 && r.assessment>0);
    CHECK(!gop_read(e,choices[1],&r));
    CHECK(r.score>0 && r.score<=100 && !strcmp(r.words[2].text,"ten"));
    for (i=0;i<r.phone_count;++i) {
        CHECK(r.phones[i].end_ms>r.phones[i].start_ms);
        CHECK(r.phones[i].word>=0 && r.phones[i].word<4);
    }
    CHECK(gop_read(e,"qzxvzz",&r)==GOP_UNKNOWN);
    CHECK(!gop_choose(e,choices,2,&r) && r.choice==1);
    CHECK(gop_choose(e,outside,3,&r)==GOP_REJECTED && r.choice==-1);
    CHECK(gop_choose(e,duplicate,2,&r)==GOP_REJECTED && r.choice==-1);
    CHECK(gop_load(e,"missing-directory")==GOP_MODEL);
    CHECK(!gop_read(e,choices[1],&r));
    CHECK(!gop_load_compact(e,argv[1]));
    CHECK(gop_free_speech(e,&r)==GOP_MODEL);
    CHECK(!gop_choose(e,choices,2,&r) && r.choice==1);
    CHECK(gop_wav(e,argv[2])==GOP_AUDIO && gop_vad(e)==GOP_WAITING);
    gop_unload(e);
    CHECK(gop_free_speech(e,&r)==GOP_MODEL);
    gop_destroy(e);
    return 0;
}
