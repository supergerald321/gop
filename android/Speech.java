package org.gop;

import android.media.AudioFormat;
import android.media.AudioRecord;
import android.media.MediaRecorder;

public final class Speech {
    static { System.loadLibrary("gop"); }
    private long handle;
    public Speech(String modelDirectory) {
        handle = open(modelDirectory);
        if (handle == 0) throw new IllegalArgumentException("Model load failed");
    }
    private static native long open(String directory);
    private static native void destroy(long engine);
    private static native int reset(long engine);
    private static native int feed(long engine, short[] samples, int length);
    private static native String evaluate(long engine, String[] prompts);

    public synchronized void close() {
        destroy(handle);
        handle = 0;
    }
    public synchronized String record(String... prompts) {
        if (reset(handle) != 0) throw new IllegalStateException();
        int mono = AudioFormat.CHANNEL_IN_MONO;
        int pcm = AudioFormat.ENCODING_PCM_16BIT;
        int min = AudioRecord.getMinBufferSize(16000, mono, pcm);
        if (min <= 0) throw new IllegalStateException("Unsupported microphone format");
        AudioRecord mic = new AudioRecord(MediaRecorder.AudioSource.MIC, 16000,
                                          mono, pcm, Math.max(min, 6400));
        short[] frame = new short[320];
        try {
            mic.startRecording();
            for (int i = 0; i < 1500; ++i) {
                int n = mic.read(frame, 0, frame.length);
                if (n <= 0) throw new IllegalStateException("Audio read failed");
                int state = feed(handle, frame, n);
                if (state < 0) throw new IllegalStateException("Audio processing failed");
                if (state == 2) break;
            }
        } finally {
            mic.release();
        }
        return evaluate(handle, prompts);
    }
}
