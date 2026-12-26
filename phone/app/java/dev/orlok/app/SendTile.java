package dev.orlok.app;

import android.annotation.SuppressLint;
import android.app.PendingIntent;
import android.content.Intent;
import android.os.Build;
import android.service.quicksettings.TileService;

/** A Quick Settings tile that sends the clipboard, through the screen that shows nothing. */
public final class SendTile extends TileService {
    @SuppressLint("StartActivityAndCollapseDeprecated")
    @Override public void onClick() {
        Intent i = new Intent(this, SendActivity.class).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
        if (Build.VERSION.SDK_INT >= 34) {
            startActivityAndCollapse(PendingIntent.getActivity(this, 0, i, PendingIntent.FLAG_IMMUTABLE));
        } else {
            startActivityAndCollapse(i);
        }
    }
}
