#ifndef GOP_H
#define GOP_H
#ifdef __cplusplus
extern "C" {
#endif
#if defined(_WIN32) && defined(GOP_EXPORT)
#define GOP_API __declspec(dllexport)
#else
#define GOP_API
#endif
typedef struct gop_engine gop_engine;
enum { GOP_OK, GOP_INVALID, GOP_MODEL, GOP_AUDIO, GOP_SILENCE, GOP_UNKNOWN,
       GOP_REJECTED, GOP_INTERNAL };
enum { GOP_WAITING, GOP_SPEAKING, GOP_ENDED };
typedef struct {
    float min_match, margin, min_asr, strictness;
} gop_options;
typedef struct {
    const char *text;
    int start_ms, end_ms;
    float score;
} gop_word;
typedef struct {
    const char *expected, *detected;
    int word, start_ms, end_ms;
    float score;
} gop_phone;
typedef struct {
    const char *text;
    int choice;
    float score, recognition, assessment;
    int word_count, phone_count;
    const gop_word *words;
    const gop_phone *phones;
} gop_result;
GOP_API gop_engine *gop_create(void);
GOP_API void gop_destroy(gop_engine *);
GOP_API int gop_load(gop_engine *, const char *directory);
GOP_API int gop_load_compact(gop_engine *, const char *directory);
GOP_API void gop_unload(gop_engine *);
GOP_API int gop_configure(gop_engine *, gop_options);
/* Age in years, or 0 to use the pooled calibration. Persists across utterances. */
GOP_API int gop_set_age(gop_engine *, int years);
/* 1 squares normalized grades, 0 restores standard grading.
   This setting persists across resets and preserves recognition thresholds. */
GOP_API int gop_set_strict(gop_engine *, int enabled);
GOP_API int gop_reset(gop_engine *);
GOP_API int gop_feed(gop_engine *, const short *mono_16000, int samples);
GOP_API int gop_vad(const gop_engine *);
GOP_API int gop_wav(gop_engine *, const char *path);
GOP_API int gop_record(gop_engine *, int seconds);
/* Results belong to the engine until the next mutation. */
GOP_API int gop_read(gop_engine *, const char *reference, gop_result *);
GOP_API int gop_free_speech(gop_engine *, gop_result *);
GOP_API int gop_choose(gop_engine *, const char *const *choices, int count, gop_result *);
GOP_API const char *gop_error(int status);
#ifdef __cplusplus
}
#endif
#endif
