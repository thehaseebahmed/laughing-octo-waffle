package dev.orlok.app;

import android.service.notification.NotificationListenerService;
import android.service.notification.StatusBarNotification;

/** Android hands this the phone's notifications once the person lets Orlok read them. */
public final class NoteListener extends NotificationListenerService {
    @Override public void onNotificationPosted(StatusBarNotification sbn, RankingMap ranking) {
        Notes.posted(this, sbn, ranking);
    }

    @Override public void onListenerConnected() {
        Notes.changed(this);
    }

    @Override public void onListenerDisconnected() {
        Notes.changed(this);
    }
}
