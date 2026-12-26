package dev.orlok.app;

import android.Manifest;
import android.app.Activity;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.content.res.Configuration;
import android.os.Build;
import android.os.Bundle;
import org.bloodlang.ui.BloodView;

/** The one screen, drawn by Blood. Coming to the front sends what is on the clipboard, if it is new. */
public final class MainActivity extends Activity {
    private BloodView view;

    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        Hub.app = getApplicationContext();
        String report = Crash.take(this);
        if (report != null) { Crash.show(this, report); return; }
        Native.load();
        SyncService.start(this);
        view = new BloodView(this);
        view.setId(R.id.blood);
        setContentView(view);
        Hub.attach(this, view, dark());
        if (Build.VERSION.SDK_INT >= 33 && checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) != PackageManager.PERMISSION_GRANTED) {
            requestPermissions(new String[] {Manifest.permission.POST_NOTIFICATIONS}, 1);
        }
    }

    /** Back from Android's settings, where the person may have let Orlok read notifications. */
    @Override protected void onResume() {
        super.onResume();
        if (view != null) Notes.changed(this);
    }

    @Override public void onWindowFocusChanged(boolean focused) {
        super.onWindowFocusChanged(focused);
        // Android hands over the clipboard only now, and the sync leaves out what it sent or got already.
        if (focused && view != null) Hub.send(this, false);
    }

    @Override public void onConfigurationChanged(Configuration c) {
        super.onConfigurationChanged(c);
        if (view != null) Hub.attach(this, view, dark());
    }

    @Override protected void onDestroy() {
        if (view != null) Hub.detach(this);
        super.onDestroy();
    }

    private boolean dark() {
        return (getResources().getConfiguration().uiMode & Configuration.UI_MODE_NIGHT_MASK) == Configuration.UI_MODE_NIGHT_YES;
    }

    static Intent intent(android.content.Context c) {
        return new Intent(c, MainActivity.class).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
    }
}
