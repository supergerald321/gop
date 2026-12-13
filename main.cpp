#include "display.h"
#include <iostream>
#include <cstring>
#include <cstdlib>
int main(int argc,char **argv) {
    int age=0;
    bool strict=false;
    bool diagnostic=false;
    while (argc>1) {
        if (!std::strcmp(argv[1],"--diagnostic")) {
            diagnostic=true;
            ++argv;
            --argc;
            continue;
        }
        if (!std::strcmp(argv[1],"--strict")) {
            strict=true;
            ++argv;
            --argc;
            continue;
        }
        if (argc<3 || std::strcmp(argv[1],"--age")) break;
        char *end=NULL;
        long years=std::strtol(argv[2],&end,10);
        if (!*argv[2] || *end || years<0 || years>120) {
            std::cerr<<"Age must be an integer from 0 to 120.\n";
            return GOP_INVALID;
        }
        age=int(years);
        argv+=2;
        argc-=2;
    }
    if (argc<3 || (diagnostic && argc!=4)) {
        std::cerr<<"Usage: speech [--diagnostic] [--strict] [--age YEARS] MODEL_DIR FILE.wav|mic [REFERENCE | CHOICE1 CHOICE2 ...]\n";
        return 2;
    }
    gop_engine *e=gop_create();
    int rc=GOP_INTERNAL;
    if (e) rc=argc==3 ? gop_load(e,argv[1]) : gop_load_compact(e,argv[1]);
    if (!rc) rc=gop_set_strict(e,strict);
    if (!rc) rc=gop_set_age(e,age);
    if (!rc) rc=std::strcmp(argv[2],"mic")?gop_wav(e,argv[2]):gop_record(e,30);
    gop_result result={};
    result.choice=-1;
    if (!rc) {
        if (argc==3) rc=gop_free_speech(e,&result);
        else if (argc==4) rc=gop_read(e,argv[3],&result);
        else rc=gop_choose(e,argv+3,argc-3,&result);
    }
    std::cout<<display(rc,result)<<std::endl;
    if (diagnostic && rc==GOP_REJECTED) {
        // Inspect the same buffered audio without changing the original verdict.
        gop_options options={0,.10f,.35f,1};
        gop_result detail;
        if (!gop_configure(e,options) && !gop_read(e,argv[3],&detail)) {
            std::cerr<<"Diagnostic only: rejected reading, match "<<detail.recognition
                     <<", minimum 0.50, provisional score "<<detail.score<<"/100.\n";
            for (int i=0;i<detail.word_count;++i) {
                const gop_word &word=detail.words[i];
                std::cerr<<"  "<<word.text<<" "<<word.score<<"\n";
            }
        } else {
            std::cerr<<"No complete alignment available for diagnostic scoring.\n";
        }
    }
    gop_destroy(e);
    return rc;
}
