package dev.orlok.app;

import android.app.Activity;
import android.content.Intent;
import android.os.Bundle;
import android.widget.Toast;

/** Share → Orlok, and Orlok in the menu over selected text. The text comes with the intent, so no clipboard is read. */
public final class ShareActivity extends Activity {
    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        Hub.app = getApplicationContext();
        SyncService.start(this);
        Intent i = getIntent();
        CharSequence text = null;
        if (Intent.ACTION_SEND.equals(i.getAction())) text = i.getCharSequenceExtra(Intent.EXTRA_TEXT);
        if (Intent.ACTION_PROCESS_TEXT.equals(i.getAction())) text = i.getCharSequenceExtra(Intent.EXTRA_PROCESS_TEXT);
        if (text != null && !text.toString().trim().isEmpty()) {
            Hub.sent(text.toString());
            Toast.makeText(this, "Sent", Toast.LENGTH_SHORT).show();
        } else {
            Toast.makeText(this, "There is no text to send", Toast.LENGTH_SHORT).show();
        }
        finish();
    }
}
