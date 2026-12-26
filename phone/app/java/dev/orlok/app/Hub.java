package dev.orlok.app;

import android.content.ClipData;
import android.content.ClipDescription;
import android.content.ClipboardManager;
import android.content.Context;
import android.os.Build;
import android.os.Handler;
import android.os.Looper;
import android.os.PersistableBundle;
import android.widget.Toast;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import org.bloodlang.ui.BloodView;
import org.json.JSONException;
import org.json.JSONObject;

/**
 * Where the parts meet: the sync's news comes in here, the screen's asks too, and the orders go out. Whatever the
 * screen should know is kept, so a new screen is told it all again.
 */
final class Hub {
    static final int POSTED_NEWS = 1;
    static final int POSTED_THEME = 2;
    static final int POSTED_SENT = 3;
    static final int POSTED_NOTES = 4;
    static final int ASK_SEND = 1;
    static final int ASK_COPY = 2;
    static final int ASK_FORGET = 3;
    static final int ASK_STOP_PAIRING = 4;
    static final int ASK_NOTES_MODE = 5;
    static final int ASK_NOTES_ACCESS = 6;
    static final int ASK_NOTES_APP = 7;
    private static final int RECENT_MOST = 20;

    static Context app;
    private static final Handler MAIN = new Handler(Looper.getMainLooper());
    private static final ExecutorService ORDERS = Executors.newSingleThreadExecutor();
    private static final Object LOCK = new Object();
    private static BloodView view;
    private static MainActivity front;
    private static byte[] listening, peers, code;
    private static final ArrayList<byte[]> recent = new ArrayList<>();

    private Hub() {}

    /** A line of news from the sync, on its own thread. */
    static void news(byte[] line) {
        JSONObject j;
        try {
            j = new JSONObject(new String(line, StandardCharsets.UTF_8));
        } catch (JSONException e) {
            return;
        }
        String kind = j.optString("news");
        synchronized (LOCK) {
            switch (kind) {
                case "use":
                case "keep":
                    recent.add(line);
                    while (recent.size() > RECENT_MOST) recent.remove(0);
                    break;
                case "listening": listening = line; break;
                case "peers": peers = line; break;
                case "code": code = line; break;
                case "paired":
                case "unpaired": code = null; break;
                default: break;
            }
        }
        if (kind.equals("use")) {
            String text = j.optString("text");
            MAIN.post(() -> {
                if (!put(text)) order("not-used", "", "");
            });
        }
        if (kind.equals("code")) MAIN.post(() -> SyncService.showCode(app, j.optString("code"), j.optString("device")));
        if (kind.equals("paired") || kind.equals("unpaired")) MAIN.post(() -> SyncService.hideCode(app));
        post(POSTED_NEWS, line);
    }

    /** What the screen asks for, on its own thread. */
    static void ask(int what, byte[] data) {
        String text = new String(data, StandardCharsets.UTF_8);
        MAIN.post(() -> {
            switch (what) {
                case ASK_SEND:
                    if (front != null) send(front, true);
                    break;
                case ASK_COPY:
                    if (put(text)) toast("Copied");
                    break;
                case ASK_FORGET: order("forget", "", text); break;
                case ASK_STOP_PAIRING:
                    order("stop-pairing", "", "");
                    SyncService.hideCode(app);
                    break;
                case ASK_NOTES_MODE: Notes.setMode(app, text); break;
                case ASK_NOTES_ACCESS: Notes.openAccess(front != null ? front : app); break;
                case ASK_NOTES_APP:
                    if (text.length() > 2) Notes.setApp(app, text.substring(2), text.startsWith("1"));
                    break;
                default: break;
            }
        });
    }

    /** Reads the clipboard, which only a screen in front may, and sends what is on it. */
    static void send(Context screen, boolean say) {
        ClipboardManager cm = screen.getSystemService(ClipboardManager.class);
        ClipData clip = cm == null ? null : cm.getPrimaryClip();
        if (clip == null || clip.getItemCount() == 0) {
            if (say) toast("The clipboard is empty");
            return;
        }
        if (sensitive(clip.getDescription())) {
            if (say) toast("A password is not sent");
            return;
        }
        CharSequence text = clip.getItemAt(0).coerceToText(screen);
        if (text == null || text.toString().trim().isEmpty()) {
            if (say) toast("There is no text on the clipboard");
            return;
        }
        sent(text.toString());
        if (say) toast("Sent");
    }

    private static boolean sensitive(ClipDescription d) {
        if (d == null) return false;
        PersistableBundle extras = d.getExtras();
        return extras != null && (extras.getBoolean("android.content.extra.IS_SENSITIVE"));
    }

    /** A text from this phone, from the clipboard or a share. */
    static void sent(String text) {
        order("copied", text, "");
        byte[] bytes = text.getBytes(StandardCharsets.UTF_8);
        post(POSTED_SENT, bytes);
    }

    /** Puts a text on the clipboard. Android lets an app write it at any time. */
    static boolean put(String text) {
        if (app == null) return false;
        ClipboardManager cm = app.getSystemService(ClipboardManager.class);
        if (cm == null) return false;
        try {
            cm.setPrimaryClip(ClipData.newPlainText("Orlok", text));
            return true;
        } catch (RuntimeException e) {
            return false;
        }
    }

    static void order(String act, String text, String id) {
        JSONObject o = new JSONObject();
        try {
            o.put("do", act);
            if (!text.isEmpty()) o.put("text", text);
            if (!id.isEmpty()) o.put("id", id);
        } catch (JSONException e) {
            return;
        }
        byte[] bytes = o.toString().getBytes(StandardCharsets.UTF_8);
        ORDERS.execute(() -> Native.order(bytes));
    }

    /** A notification from this phone, for the paired computers. */
    static void note(String appName, String title, String text, String key, long when) {
        JSONObject o = new JSONObject();
        try {
            o.put("do", "note");
            o.put("app", appName);
            o.put("title", title);
            o.put("text", text);
            o.put("id", key);
            o.put("when", when);
        } catch (JSONException e) {
            return;
        }
        byte[] bytes = o.toString().getBytes(StandardCharsets.UTF_8);
        ORDERS.execute(() -> Native.order(bytes));
    }

    /** Which notifications go, for the screen, from any thread. */
    static void notes(byte[] state) {
        post(POSTED_NOTES, state);
    }

    /** A screen came: it is told everything that is kept. Main thread only. */
    static void attach(MainActivity activity, BloodView v, boolean dark) {
        front = activity;
        view = v;
        v.postEvent(POSTED_THEME, new byte[] {(byte) (dark ? 1 : 0)});
        ArrayList<byte[]> all = new ArrayList<>();
        synchronized (LOCK) {
            if (listening != null) all.add(listening);
            if (peers != null) all.add(peers);
            all.addAll(recent);
            if (code != null) all.add(code);
        }
        for (byte[] line : all) v.postEvent(POSTED_NEWS, line);
        Notes.changed(activity);
    }

    static void detach(MainActivity activity) {
        if (front == activity) {
            front = null;
            view = null;
        }
    }

    private static void post(int code, byte[] data) {
        MAIN.post(() -> {
            if (view != null) view.postEvent(code, data);
        });
    }

    private static void toast(String words) {
        if (app != null) Toast.makeText(app, words, Toast.LENGTH_SHORT).show();
    }
}
