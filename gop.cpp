#include "gop.h"
#include <pocketsphinx.h>
#include <cstdlib>
#include <cstdio>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <deque>
#include <sstream>
#include <vector>
using namespace std;

struct Report {
    deque<string> labels;
    vector<gop_phone> phones;
    vector<gop_word> words;
    float score, confidence;
    const char *keep(const string &s) {
        labels.push_back(s);
        return labels.back().c_str();
    }
};
struct gop_engine {
    ps_decoder_t *ps;
    ps_vad_t *vad;
    bool compact;
    vector<short> audio;
    int state, voiced, quiet;
    gop_options options;
    Report result;
    gop_engine():ps(NULL),vad(NULL),compact(false),state(0),voiced(0),quiet(0) {
        options.min_match=.50f;
        options.margin=.10f;
        options.min_asr=.35f;
        options.strictness=1;
    }
};
const char *gop_error(int status) {
    static const char *messages[]={"ok","invalid argument","model unavailable",
        "invalid audio or capture failure","insufficient speech","unknown word",
        "insufficient evidence","decoder or allocation failure"};
    return status>=0 && status<=GOP_INTERNAL ? messages[status] : "unknown error";
}
int gop_reset(gop_engine *e) {
    if (!e) return GOP_INVALID;
    if (e->vad) ps_vad_free(e->vad);
    e->vad=ps_vad_init(PS_VAD_MEDIUM_STRICT,16000,.02);
    e->audio.clear();
    e->voiced=e->quiet=e->state=0;
    return e->vad ? GOP_OK : GOP_INTERNAL;
}
gop_engine *gop_create() {
    try {
        gop_engine *e=new gop_engine;
        if (!gop_reset(e)) return e;
        delete e;
    } catch (...) {}
    return NULL;
}
void gop_unload(gop_engine *e) {
    if (e && e->ps) {
        ps_free(e->ps);
        e->ps=NULL;
    }
}
void gop_destroy(gop_engine *e) {
    gop_unload(e);
    if (e && e->vad) ps_vad_free(e->vad);
    delete e;
}
static int load_model(gop_engine *e,const char *path,bool compact) try {
    if (!e || !path || !*path) return GOP_INVALID;
    string root=string(path)+"/";
    string hmm=root+"en-us", dict=root+"cmudict-en-us.dict";
    string lm=root+"en-us.lm.bin", phone=root+"en-us-phone.lm.bin";
    const char *files[]={"en-us/means","en-us/variances","en-us/mdef",
        "en-us/transition_matrices","en-us/feat.params","en-us/noisedict",
        "en-us/sendump","en-us.lm.bin","en-us-phone.lm.bin","cmudict-en-us.dict"};
    for (size_t i=0;i<sizeof(files)/sizeof(files[0]);++i) {
        if (compact && !strcmp(files[i],"en-us.lm.bin")) continue;
        FILE *file=fopen((root+files[i]).c_str(),"rb");
        if (!file) return GOP_MODEL;
        int first=fgetc(file);
        fclose(file);
        if (first==EOF) return GOP_MODEL;
    }
    ps_config_t *c=ps_config_init(NULL);
    if (!c) return GOP_INTERNAL;
    ps_config_set_str(c,"hmm",hmm.c_str());
    ps_config_set_str(c,"dict",dict.c_str());
    if (compact) ps_config_set_str(c,"allphone",phone.c_str());
    else ps_config_set_str(c,"lm",lm.c_str());
    ps_config_set_str(c,"loglevel","ERROR");
    ps_config_set_bool(c,"bestpath",1);
    ps_decoder_t *ps=ps_init(c);
    ps_config_free(c);
    if (!ps) return GOP_MODEL;
    if (!compact && ps_add_allphone_file(ps,"phones",phone.c_str())<0) {
        ps_free(ps);
        return GOP_MODEL;
    }
    gop_unload(e);
    e->ps=ps;
    e->compact=compact;
    return GOP_OK;
} catch (...) { return GOP_INTERNAL; }
int gop_load(gop_engine *e,const char *path) {
    return load_model(e,path,false);
}
int gop_load_compact(gop_engine *e,const char *path) {
    return load_model(e,path,true);
}
int gop_configure(gop_engine *e,gop_options o) {
    if (!e || !(o.min_match>=0 && o.min_match<=1 && o.margin>=0 && o.margin<=1 &&
        o.min_asr>=0 && o.min_asr<=1 && o.strictness>=.25 && o.strictness<=4))
        return GOP_INVALID;
    e->options=o;
    return GOP_OK;
}
int gop_vad(const gop_engine *e) { return e ? e->state : -1; }
int gop_feed(gop_engine *e,const short *samples,int n) try {
    if (!e || !e->vad || !samples || n<=0) return GOP_INVALID;
    size_t old=e->audio.size();
    if (old+n>16000*120) return GOP_AUDIO;
    e->audio.insert(e->audio.end(),samples,samples+n);
    for (size_t i=old-old%320;i+320<=e->audio.size();i+=320) {
        if (ps_vad_classify(e->vad,&e->audio[i])==PS_VAD_SPEECH) {
            e->quiet=0;
            if (++e->voiced>=6) e->state=GOP_SPEAKING;
        } else if (++e->quiet>=30 && e->state==GOP_SPEAKING) {
            e->state=GOP_ENDED;
        }
    }
    return GOP_OK;
} catch (...) { return GOP_INTERNAL; }

static bool decode(gop_engine *e) {
    ps_start_stream(e->ps);
    if (ps_start_utt(e->ps)<0) return false;
    int frames=ps_process_raw(e->ps,&e->audio[0],e->audio.size(),0,1);
    return ps_end_utt(e->ps)>=0 && frames>0;
}
static string normalize(const char *s) {
    string out;
    for (;*s;++s) {
        char c=*s;
        if (c>='A' && c<='Z') c+='a'-'A';
        if ((c>='a' && c<='z') || c=='\'') out+=c;
        else if (!strchr(" \t\r\n.,!?-:;\"",c)) return "";
        else if (!out.empty() && out[out.size()-1]!=' ') out+=' ';
    }
    if (!out.empty() && out[out.size()-1]==' ') out.resize(out.size()-1);
    return out;
}
struct Segment {
    string label;
    int start,end;
};
static bool filler(const string &s) {
    return s.empty() || s[0]=='<' || s[0]=='[' || s=="SIL" || s=="SPN" || s=="NSN";
}
static float recognize(gop_engine *e,string &text) {
    if (ps_activate_search(e->ps,NULL)<0 || !decode(e)) return 0;
    double sum=0;
    int count=0;
    for (ps_seg_t *it=ps_seg_iter(e->ps);it;it=ps_seg_next(it)) {
        string word=ps_seg_word(it);
        if (filler(word)) continue;
        if (!text.empty()) text+=' ';
        text+=word.substr(0,word.find('('));
        sum+=logmath_exp(ps_get_logmath(e->ps),ps_seg_prob(it,NULL,NULL,NULL));
        ++count;
    }
    return count ? min(1.f,float(sum/count)) : 0;
}
static vector<Segment> listen(gop_engine *e) {
    vector<Segment> heard;
    if (ps_activate_search(e->ps,e->compact ? NULL : "phones")<0 || !decode(e)) return heard;
    for (ps_seg_t *it=ps_seg_iter(e->ps);it;it=ps_seg_next(it)) {
        Segment s;
        s.label=ps_seg_word(it);
        if (filler(s.label)) continue;
        ps_seg_frames(it,&s.start,&s.end);
        ++s.end;
        heard.push_back(s);
    }
    return heard;
}
static bool align_text(gop_engine *e,const string &text,const vector<Segment> &heard,Report &r) {
    ps_decoder_t *ps=e->ps;
    if (ps_activate_search(ps,NULL)<0 || ps_set_align_text(ps,text.c_str())<0 ||
        !decode(e) || ps_set_alignment(ps,NULL)<0 || !decode(e)) return false;
    ps_alignment_t *al=ps_get_alignment(ps);
    if (!al) return false;
    string aligned;
    float total=0;
    int covered=0, duration=0, aligned_frames=0, dominant=0;
    for (size_t i=0;i<heard.size();++i) duration+=heard[i].end-heard[i].start;
    for (ps_alignment_iter_t *w=ps_alignment_words(al);w;w=ps_alignment_iter_next(w)) {
        string label=ps_alignment_iter_name(w);
        if (filler(label)) continue;
        label=label.substr(0,label.find('('));
        if (!aligned.empty()) aligned+=' ';
        aligned+=label;
        int start,len;
        ps_alignment_iter_seg(w,&start,&len);
        gop_word word={r.keep(label),start*10,(start+len)*10,0};
        size_t first=r.phones.size();
        for (ps_alignment_iter_t *p=ps_alignment_iter_children(w);p;p=ps_alignment_iter_next(p)) {
            int acoustic=ps_alignment_iter_seg(p,&start,&len);
            string expected=ps_alignment_iter_name(p), detected;
            int best=0, match=0;
            for (size_t i=0;i<heard.size();++i) {
                const Segment &s=heard[i];
                int overlap=min(start+len,s.end)-max(start,s.start);
                if (overlap<=0) continue;
                covered+=overlap;
                if (s.label==expected) match+=overlap;
                if (overlap>best) {
                    detected=s.label;
                    best=overlap;
                }
            }
            dominant+=best;
            aligned_frames+=len;
            // Blend path likelihood per frame with independent phone evidence.
            double fit=len>0 ? exp(min(0.0,(double(acoustic)/len+6)/30)) : 0;
            double evidence=len>0 ? .6*fit+.4*match/len : 0;
            float score=float(100*pow(evidence,e->options.strictness));
            gop_phone phone={r.keep(expected),r.keep(detected),int(r.words.size()),
                             start*10,(start+len)*10,score};
            r.phones.push_back(phone);
            word.score+=score;
            total+=score;
        }
        if (r.phones.size()>first) word.score/=r.phones.size()-first;
        r.words.push_back(word);
    }
    if (aligned!=text || r.phones.empty() || !duration) return false;
    if (aligned_frames<=0) return false;
    r.confidence=float(dominant)/aligned_frames*min(1.f,float(covered)/duration);
    r.score=total/r.phones.size()*min(1.f,float(covered)/duration);
    return true;
}
static int assess(gop_engine *e,const char *const *items,int n,bool choice,gop_result *out) try {
    if (!out) return GOP_INVALID;
    memset(out,0,sizeof(*out));
    out->choice=-1;
    if (!e || n<0 || n>128 || (n && !items) || (choice && !n)) return GOP_INVALID;
    if (!e->ps || (!n && e->compact)) return GOP_MODEL;
    if (!e->state) return GOP_SILENCE;
    string transcript;
    if (!n) {
        out->recognition=recognize(e,transcript);
        if (transcript.empty() || out->recognition<e->options.min_asr) return GOP_REJECTED;
    }
    vector<string> texts;
    for (int i=0;i<max(n,1);++i) {
        if (n && (!items[i] || strlen(items[i])>16384)) return GOP_INVALID;
        string text=n ? normalize(items[i]) : transcript;
        if (text.empty() || text.size()>4096) return GOP_INVALID;
        istringstream input(text);
        string word;
        while (input>>word) {
            char *pron=ps_lookup_word(e->ps,word.c_str());
            if (!pron) return GOP_UNKNOWN;
            free(pron);
        }
        if (find(texts.begin(),texts.end(),text)!=texts.end()) return GOP_REJECTED;
        texts.push_back(text);
    }
    vector<Segment> heard=listen(e);
    if (heard.empty()) return GOP_REJECTED;
    float best=-1,second=-1;
    int index=-1;
    for (size_t i=0;i<texts.size();++i) {
        Report r;
        if (!align_text(e,texts[i],heard,r)) continue;
        float value=r.score/100;
        if (choice) {
            float weakest=1;
            for (size_t j=0;j<r.words.size();++j)
                weakest=min(weakest,r.words[j].score/100);
            value=.55f*value+.45f*weakest;
        }
        if (value>best) {
            second=best;
            best=value;
            index=int(i);
            e->result.score=r.score;
            e->result.confidence=r.confidence;
            e->result.labels.swap(r.labels);
            e->result.words.swap(r.words);
            e->result.phones.swap(r.phones);
        } else second=max(second,value);
    }
    if (index<0 || best<e->options.min_match ||
        (choice && (best==second || best-second<e->options.margin))) return GOP_REJECTED;
    Report &r=e->result;
    out->text=r.keep(texts[index]);
    out->choice=choice ? index : -1;
    out->score=r.score;
    if (n) out->recognition=best;
    out->assessment=r.confidence*min(1.f,float(e->voiced)/15);
    out->word_count=int(r.words.size());
    out->phone_count=int(r.phones.size());
    out->words=&r.words[0];
    out->phones=&r.phones[0];
    return GOP_OK;
} catch (...) { return GOP_INTERNAL; }
int gop_read(gop_engine *e,const char *text,gop_result *out) {
    return assess(e,&text,1,false,out);
}
int gop_free_speech(gop_engine *e,gop_result *out) {
    return assess(e,NULL,0,false,out);
}
int gop_choose(gop_engine *e,const char *const *items,int n,gop_result *out) {
    return assess(e,items,n,true,out);
}
