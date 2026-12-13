#include "display.h"
#include <iostream>
#include <cstring>
int main(int argc,char **argv) {
    if (argc<3) {
        std::cerr<<"Usage: speech MODEL_DIR FILE.wav|mic [REFERENCE | CHOICE1 CHOICE2 ...]\n";
        return 2;
    }
    gop_engine *e=gop_create();
    int rc=GOP_INTERNAL;
    if (e) rc=argc==3 ? gop_load(e,argv[1]) : gop_load_compact(e,argv[1]);
    if (!rc) rc=std::strcmp(argv[2],"mic")?gop_wav(e,argv[2]):gop_record(e,30);
    gop_result result={};
    result.choice=-1;
    if (!rc) {
        if (argc==3) rc=gop_free_speech(e,&result);
        else if (argc==4) rc=gop_read(e,argv[3],&result);
        else rc=gop_choose(e,argv+3,argc-3,&result);
    }
    std::cout<<display(rc,result)<<std::endl;
    gop_destroy(e);
    return rc;
}
