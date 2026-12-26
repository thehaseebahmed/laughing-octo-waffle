package dev.orlok.app;

import android.app.Notification;
import android.app.NotificationManager;
import android.content.ActivityNotFoundException;
import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.ApplicationInfo;
import android.content.pm.PackageManager;
import android.content.pm.ResolveInfo;
import android.os.Build;
import android.os.Bundle;
import android.provider.Settings;
import android.service.notification.NotificationListenerService;
import android.service.notification.StatusBarNotification;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Collections;
import java.util.HashMap;
import java.util.HashSet;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

/**
 * Which of this phone's notifications go to the paired computers, and sending them. Off until the person turns it on,
 * then for all apps or only the ones they chose. Android lets Orlok read notifications only once they allow it in
 * Android's own settings.
 */
final class Notes {
    static final String OFF = "off";
    static final String ALL = "all";
    static final String CHOSEN = "chosen";
    private static final String PREFS = "notes";
    private static final int SENT_MOST = 256;
    private static final ExecutorService WORK = Executors.newSingleThreadExecutor();
    /** What was sent last for each notification, so that an update that changes nothing is not sent again. */
    private static final Map<String, String> SENT = new HashMap<>();

    private Notes() {}

    private static SharedPreferences prefs(Context c) {
        return c.getSharedPreferences(PREFS, Context.MODE_PRIVATE);
    }

    static String mode(Context c) {
        String m = prefs(c).getString("mode", OFF);
        return ALL.equals(m) || CHOSEN.equals(m) ? m : OFF;
    }

    static Set<String> chosen(Context c) {
        return new HashSet<>(prefs(c).getStringSet("chosen", Collections.emptySet()));
    }

    static void setMode(Context c, String mode) {
        prefs(c).edit().putString("mode", ALL.equals(mode) || CHOSEN.equals(mode) ? mode : OFF).apply();
        changed(c);
    }

    static void setApp(Context c, String id, boolean on) {
        Set<String> s = chosen(c);
        if (on) s.add(id); else s.remove(id);
        prefs(c).edit().putStringSet("chosen", s).apply();
        changed(c);
    }

    static boolean access(Context c) {
        NotificationManager nm = c.getSystemService(NotificationManager.class);
        return nm != null && nm.isNotificationListenerAccessGranted(new ComponentName(c, NoteListener.class));
    }

    /** Android's page where the person lets Orlok read notifications: Orlok's own entry where Android has one. */
    static void openAccess(Context c) {
        Intent i;
        if (Build.VERSION.SDK_INT >= 30) {
            i = new Intent(Settings.ACTION_NOTIFICATION_LISTENER_DETAIL_SETTINGS)
                .putExtra(Settings.EXTRA_NOTIFICATION_LISTENER_COMPONENT_NAME, new ComponentName(c, NoteListener.class).flattenToString());
        } else {
            i = new Intent(Settings.ACTION_NOTIFICATION_LISTENER_SETTINGS);
        }
        i.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
        try {
            c.startActivity(i);
        } catch (ActivityNotFoundException e) {
            c.startActivity(new Intent(Settings.ACTION_NOTIFICATION_LISTENER_SETTINGS).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
        }
    }

    /** Tells the screen the settings again, with the list of apps, which takes a moment to read. */
    static void changed(Context c) {
        Context app = c.getApplicationContext();
        WORK.execute(() -> Hub.notes(state(app)));
    }

    private static byte[] state(Context c) {
        JSONObject o = new JSONObject();
        try {
            o.put("mode", mode(c));
            o.put("access", access(c));
            Set<String> chosen = chosen(c);
            JSONArray apps = new JSONArray();
            for (String[] a : apps(c)) {
                apps.put(new JSONObject().put("id", a[0]).put("name", a[1]).put("on", chosen.contains(a[0])));
            }
            o.put("apps", apps);
        } catch (JSONException e) {
            return "{}".getBytes(StandardCharsets.UTF_8);
        }
        return o.toString().getBytes(StandardCharsets.UTF_8);
    }

    /** The apps on the phone's home screen, by name: their package and their name. Orlok itself is left out. */
    private static List<String[]> apps(Context c) {
        PackageManager pm = c.getPackageManager();
        Intent home = new Intent(Intent.ACTION_MAIN).addCategory(Intent.CATEGORY_LAUNCHER);
        Map<String, String> byId = new HashMap<>();
        for (ResolveInfo r : pm.queryIntentActivities(home, 0)) {
            String id = r.activityInfo.packageName;
            if (id.equals(c.getPackageName()) || byId.containsKey(id)) continue;
            byId.put(id, String.valueOf(r.loadLabel(pm)));
        }
        List<String[]> out = new ArrayList<>();
        for (Map.Entry<String, String> e : byId.entrySet()) out.add(new String[] {e.getKey(), e.getValue()});
        out.sort((a, b) -> a[1].compareToIgnoreCase(b[1]));
        return out;
    }

    /** A notification was posted. It goes to the computers if the person said so for its app. */
    static void posted(Context c, StatusBarNotification sbn, NotificationListenerService.RankingMap ranking) {
        String mode = mode(c);
        if (OFF.equals(mode)) return;
        String id = sbn.getPackageName();
        if (id.equals(c.getPackageName())) return;
        if (CHOSEN.equals(mode) && !chosen(c).contains(id)) return;
        Notification n = sbn.getNotification();
        // Music, navigation, downloads and summaries of a group are not news.
        if (sbn.isOngoing() || (n.flags & (Notification.FLAG_GROUP_SUMMARY | Notification.FLAG_FOREGROUND_SERVICE)) != 0) return;
        if (ranking != null) {
            NotificationListenerService.Ranking r = new NotificationListenerService.Ranking();
            if (ranking.getRanking(sbn.getKey(), r) && r.getImportance() <= NotificationManager.IMPORTANCE_MIN) return;
        }
        Bundle x = n.extras;
        String title = text(x.getCharSequence(Notification.EXTRA_TITLE));
        CharSequence big = x.getCharSequence(Notification.EXTRA_BIG_TEXT);
        String body = text(big != null ? big : x.getCharSequence(Notification.EXTRA_TEXT));
        // What an app keeps off the lock screen stays off the computers too.
        if (n.visibility == Notification.VISIBILITY_SECRET) {
            title = "";
            body = "New notification";
        }
        if (title.isEmpty() && body.isEmpty()) return;
        String said = title + "\n" + body;
        synchronized (SENT) {
            if (said.equals(SENT.get(sbn.getKey()))) return;
            if (SENT.size() >= SENT_MOST) SENT.clear();
            SENT.put(sbn.getKey(), said);
        }
        Hub.note(label(c, id), title, body, sbn.getKey(), sbn.getPostTime());
    }

    private static String text(CharSequence s) {
        return s == null ? "" : s.toString().trim();
    }

    private static String label(Context c, String id) {
        PackageManager pm = c.getPackageManager();
        try {
            ApplicationInfo info = pm.getApplicationInfo(id, 0);
            return String.valueOf(pm.getApplicationLabel(info));
        } catch (PackageManager.NameNotFoundException e) {
            return id;
        }
    }
}
