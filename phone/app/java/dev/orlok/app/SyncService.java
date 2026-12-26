package dev.orlok.app;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.content.pm.ServiceInfo;
import android.os.Build;
import android.os.IBinder;
import android.provider.Settings;
import java.nio.charset.StandardCharsets;

/**
 * Keeps the sync running while Orlok is not on the screen, with a quiet notification that says so and sends the
 * clipboard. Android 10 and later let it write the clipboard from here, never read it.
 */
public final class SyncService extends Service {
    private static final String QUIET = "sync";
    private static final String PAIRING = "pairing";
    private static final int RUNNING = 1;
    private static final int CODE = 2;
    private static Thread loop;

    static void start(Context c) {
        c.startForegroundService(new Intent(c, SyncService.class));
    }

    @Override public void onCreate() {
        super.onCreate();
        Hub.app = getApplicationContext();
        NotificationManager nm = getSystemService(NotificationManager.class);
        nm.createNotificationChannel(new NotificationChannel(QUIET, "Clipboard sync", NotificationManager.IMPORTANCE_MIN));
        nm.createNotificationChannel(new NotificationChannel(PAIRING, "Pairing codes", NotificationManager.IMPORTANCE_HIGH));
    }

    @Override public int onStartCommand(Intent intent, int flags, int id) {
        Notification n = new Notification.Builder(this, QUIET)
            .setSmallIcon(R.drawable.ic_mark)
            .setContentTitle("Orlok keeps the clipboard in sync")
            .setContentIntent(PendingIntent.getActivity(this, 0, MainActivity.intent(this), PendingIntent.FLAG_IMMUTABLE))
            .addAction(new Notification.Action.Builder(null, "Send Clipboard",
                PendingIntent.getActivity(this, 1, new Intent(this, SendActivity.class).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK), PendingIntent.FLAG_IMMUTABLE)).build())
            .setOngoing(true)
            .build();
        if (Build.VERSION.SDK_INT >= 29) startForeground(RUNNING, n, ServiceInfo.FOREGROUND_SERVICE_TYPE_CONNECTED_DEVICE);
        else startForeground(RUNNING, n);
        synchronized (SyncService.class) {
            if (loop == null) {
                byte[] folder = getFilesDir().getAbsolutePath().getBytes(StandardCharsets.UTF_8);
                byte[] name = deviceName().getBytes(StandardCharsets.UTF_8);
                loop = new Thread(() -> {
                    Native.run(folder, name);
                    synchronized (SyncService.class) { loop = null; }
                }, "orlok-sync");
                loop.start();
            }
        }
        return START_STICKY;
    }

    @Override public void onDestroy() {
        Hub.order("stop", "", "");
        super.onDestroy();
    }

    @Override public IBinder onBind(Intent intent) { return null; }

    private String deviceName() {
        String name = Settings.Global.getString(getContentResolver(), Settings.Global.DEVICE_NAME);
        return name == null || name.isEmpty() ? Build.MODEL : name;
    }

    /** A computer asks to pair, and its person types this code there. */
    static void showCode(Context c, String code, String device) {
        String shown = code.length() == 6 ? code.substring(0, 3) + " " + code.substring(3) : code;
        Notification n = new Notification.Builder(c, PAIRING)
            .setSmallIcon(R.drawable.ic_mark)
            .setContentTitle("Pairing code " + shown)
            .setContentText("Type it on " + device)
            .setContentIntent(PendingIntent.getActivity(c, 2, MainActivity.intent(c), PendingIntent.FLAG_IMMUTABLE))
            .setAutoCancel(true)
            .build();
        c.getSystemService(NotificationManager.class).notify(CODE, n);
    }

    static void hideCode(Context c) {
        if (c != null) c.getSystemService(NotificationManager.class).cancel(CODE);
    }
}
