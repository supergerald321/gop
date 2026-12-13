#include "gop.h"
#include <sstream>
static std::string display(int status,const gop_result &r) {
    std::ostringstream s;
    s<<status<<'\t'<<gop_error(status)<<'\t'<<r.choice<<'\t'<<r.recognition;
    if (status) return s.str();
    s<<'\t'<<r.assessment<<'\t'<<r.score<<'\t'<<r.text;
    for (int i=0;i<r.word_count;++i) {
        const gop_word &w=r.words[i];
        s<<"\nword\t"<<i<<'\t'<<w.start_ms<<'\t'<<w.end_ms<<'\t'<<w.score<<'\t'<<w.text;
    }
    for (int i=0;i<r.phone_count;++i) {
        const gop_phone &p=r.phones[i];
        s<<"\nphone\t"<<p.word<<'\t'<<p.start_ms<<'\t'<<p.end_ms<<'\t'<<p.score
         <<'\t'<<p.expected<<'\t'<<p.detected;
    }
    return s.str();
}
