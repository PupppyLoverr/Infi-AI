package android.app;

import android.graphics.Bitmap;
import android.os.Bundle;

/** Compile-only stub of the framework interface; the real one is used at runtime. */
public interface IAssistDataReceiver extends android.os.IInterface {
    void onHandleAssistData(Bundle resultData) throws android.os.RemoteException;

    void onHandleAssistScreenshot(Bitmap screenshot) throws android.os.RemoteException;

    abstract class Stub extends android.os.Binder implements IAssistDataReceiver {
        public Stub() {
            throw new RuntimeException("stub");
        }

        @Override
        public android.os.IBinder asBinder() {
            throw new RuntimeException("stub");
        }
    }
}
