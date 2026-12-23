package android.view;

import java.util.concurrent.Executor;

/** Compile-only stub of the framework class; the real one is used at runtime. */
public abstract class CompositionSamplingListener {
    public CompositionSamplingListener(Executor executor) {
        throw new RuntimeException("stub");
    }

    public abstract void onSampleCollected(float medianLuma);

    public static void register(CompositionSamplingListener listener, int displayId,
            SurfaceControl stopLayer, android.graphics.Rect samplingArea) {
        throw new RuntimeException("stub");
    }

    public static void unregister(CompositionSamplingListener listener) {
        throw new RuntimeException("stub");
    }
}
