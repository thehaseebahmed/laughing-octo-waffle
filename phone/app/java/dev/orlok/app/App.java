package dev.orlok.app;

import android.app.Application;

/** Starts before any screen or service, so that a crash anywhere is kept. */
public final class App extends Application {
    @Override public void onCreate() {
        super.onCreate();
        Hub.app = getApplicationContext();
        Crash.watch(this);
    }
}
