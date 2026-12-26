package dev.orlok.app;

import android.app.Activity;
import android.os.Bundle;

/** Shows nothing. It is in front for a moment, which is when Android lets an app read the clipboard, sends it and ends. */
public final class SendActivity extends Activity {
    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        Hub.app = getApplicationContext();
        SyncService.start(this);
    }

    @Override public void onWindowFocusChanged(boolean focused) {
        super.onWindowFocusChanged(focused);
        if (!focused) return;
        Hub.send(this, true);
        finish();
    }
}
