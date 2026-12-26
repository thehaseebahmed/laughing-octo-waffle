package dev.orlok.app;

import android.app.Activity;
import android.app.ActivityManager;
import android.app.ApplicationExitInfo;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Context;
import android.content.SharedPreferences;
import android.graphics.Color;
import android.graphics.Typeface;
import android.os.Build;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import java.io.File;
import java.io.FileOutputStream;
import java.io.PrintWriter;
import java.io.StringWriter;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.util.List;

/**
 * What went wrong the last time Orlok stopped with an error. A crash in Java is written down as it happens; one in
 * the native library is what Android remembers of it. The next start shows it, once, with a way to copy it.
 */
final class Crash {
    private static final String FILE = "crash.txt";
    private static final String SEEN = "crash-seen";

    private Crash() {}

    static void watch(Context c) {
        File f = new File(c.getFilesDir(), FILE);
        Thread.UncaughtExceptionHandler before = Thread.getDefaultUncaughtExceptionHandler();
        Thread.setDefaultUncaughtExceptionHandler((t, e) -> {
            keep(f, t, e);
            if (before != null) before.uncaughtException(t, e);
        });
    }

    private static void keep(File f, Thread t, Throwable e) {
        StringWriter w = new StringWriter();
        PrintWriter p = new PrintWriter(w);
        p.println(about());
        p.println("Thread: " + t.getName());
        e.printStackTrace(p);
        p.flush();
        try (FileOutputStream out = new FileOutputStream(f)) {
            out.write(w.toString().getBytes(StandardCharsets.UTF_8));
        } catch (Exception ignored) {
            // Nothing more can be done while the app is stopping.
        }
    }

    private static String about() {
        return "Orlok 0.1.0 on " + Build.MANUFACTURER + " " + Build.MODEL + ", Android " + Build.VERSION.RELEASE + " (API " + Build.VERSION.SDK_INT + ")";
    }

    /** The report of the last crash not shown yet, or null. */
    static String take(Context c) {
        File f = new File(c.getFilesDir(), FILE);
        if (f.exists()) {
            String text;
            try {
                text = new String(Files.readAllBytes(f.toPath()), StandardCharsets.UTF_8);
            } catch (Exception e) {
                text = about() + "\nThe report could not be read: " + e;
            }
            f.delete();
            markSeen(c, System.currentTimeMillis());
            return text;
        }
        if (Build.VERSION.SDK_INT < 30) return null;
        ActivityManager am = c.getSystemService(ActivityManager.class);
        List<ApplicationExitInfo> exits = am.getHistoricalProcessExitReasons(c.getPackageName(), 0, 1);
        if (exits.isEmpty()) return null;
        ApplicationExitInfo last = exits.get(0);
        SharedPreferences prefs = c.getSharedPreferences("crash", Context.MODE_PRIVATE);
        if (last.getTimestamp() <= prefs.getLong(SEEN, 0)) return null;
        int why = last.getReason();
        if (why != ApplicationExitInfo.REASON_CRASH_NATIVE && why != ApplicationExitInfo.REASON_CRASH) return null;
        markSeen(c, last.getTimestamp());
        return about() + "\n" + (why == ApplicationExitInfo.REASON_CRASH_NATIVE ? "A crash in the native library" : "A crash in Java")
            + "\nProcess: " + last.getProcessName() + "\nSignal or status: " + last.getStatus() + "\n" + last.getDescription();
    }

    private static void markSeen(Context c, long when) {
        c.getSharedPreferences("crash", Context.MODE_PRIVATE).edit().putLong(SEEN, when).apply();
    }

    /** A plain screen with the report and a button that copies it. Opening Orlok again starts it as usual. */
    static void show(Activity a, String report) {
        int pad = (int) (16 * a.getResources().getDisplayMetrics().density);
        LinearLayout col = new LinearLayout(a);
        col.setOrientation(LinearLayout.VERTICAL);
        col.setPadding(pad, pad * 3, pad, pad);
        col.setBackgroundColor(Color.BLACK);
        TextView title = new TextView(a);
        title.setText("Orlok stopped the last time it ran. Copy this and send it, then open Orlok again.");
        title.setTextColor(Color.WHITE);
        title.setTextSize(16);
        col.addView(title);
        Button copy = new Button(a);
        copy.setText("Copy report");
        copy.setOnClickListener(v -> {
            a.getSystemService(ClipboardManager.class).setPrimaryClip(ClipData.newPlainText("Orlok crash", report));
            copy.setText("Copied");
        });
        col.addView(copy);
        TextView body = new TextView(a);
        body.setText(report);
        body.setTextColor(Color.LTGRAY);
        body.setTextSize(12);
        body.setTypeface(Typeface.MONOSPACE);
        body.setTextIsSelectable(true);
        ScrollView scroll = new ScrollView(a);
        scroll.addView(body);
        col.addView(scroll, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f));
        a.setContentView(col);
    }
}
