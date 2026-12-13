#include "display.h"
#include <jni.h>
#include <vector>
extern "C" JNIEXPORT jlong JNICALL
Java_org_gop_Speech_open(JNIEnv *env,jclass,jstring directory) {
    if (!directory) return 0;
    const char *path=env->GetStringUTFChars(directory,NULL);
    if (!path) return 0;
    gop_engine *e=gop_create();
    int rc=gop_load(e,path);
    env->ReleaseStringUTFChars(directory,path);
    if (rc) {
        gop_destroy(e);
        return 0;
    }
    return reinterpret_cast<jlong>(e);
}
extern "C" JNIEXPORT void JNICALL
Java_org_gop_Speech_destroy(JNIEnv *,jclass,jlong h) {
    gop_destroy(reinterpret_cast<gop_engine *>(h));
}
extern "C" JNIEXPORT jint JNICALL
Java_org_gop_Speech_configureAge(JNIEnv *,jclass,jlong h,jint years) {
    return gop_set_age(reinterpret_cast<gop_engine *>(h),years);
}
extern "C" JNIEXPORT jint JNICALL
Java_org_gop_Speech_configureStrict(JNIEnv *,jclass,jlong h,jboolean enabled) {
    return gop_set_strict(reinterpret_cast<gop_engine *>(h),enabled == JNI_TRUE);
}
extern "C" JNIEXPORT jint JNICALL
Java_org_gop_Speech_reset(JNIEnv *,jclass,jlong h) {
    return gop_reset(reinterpret_cast<gop_engine *>(h));
}
extern "C" JNIEXPORT jint JNICALL
Java_org_gop_Speech_feed(JNIEnv *env,jclass,jlong h,jshortArray data,jint n) {
    short buf[320];
    if (n<1 || n>320 || n>env->GetArrayLength(data)) return -1;
    env->GetShortArrayRegion(data,0,n,buf);
    gop_engine *e=reinterpret_cast<gop_engine *>(h);
    return gop_feed(e,buf,n) ? -1 : gop_vad(e);
}
extern "C" JNIEXPORT jstring JNICALL
Java_org_gop_Speech_evaluate(JNIEnv *env,jclass,jlong h,jobjectArray prompts) try {
    gop_engine *e=reinterpret_cast<gop_engine *>(h);
    int n=prompts?env->GetArrayLength(prompts):0;
    if (n>128) return NULL;
    std::vector<std::string> strings(n);
    std::vector<const char *> items(n);
    for (int i=0;i<n;++i) {
        jstring s=(jstring)env->GetObjectArrayElement(prompts,i);
        if (!s) return NULL;
        const char *p=env->GetStringUTFChars(s,NULL);
        if (!p) return NULL;
        strings[i]=p;
        env->ReleaseStringUTFChars(s,p);
        env->DeleteLocalRef(s);
        items[i]=strings[i].c_str();
    }
    gop_result r;
    int rc;
    if (!n) rc=gop_free_speech(e,&r);
    else if (n==1) rc=gop_read(e,items[0],&r);
    else rc=gop_choose(e,&items[0],n,&r);
    return env->NewStringUTF(display(rc,r).c_str());
} catch (...) { return NULL; }
