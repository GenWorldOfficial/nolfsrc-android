package org.nolf.controller;

import android.app.Activity;
import android.content.Intent;
import android.os.Bundle;
import android.widget.Toast;

/** Opens the game's controller screen, and is gone. */
public class OpenActivity extends Activity {
    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        try {
            startActivity(new Intent().setClassName("org.nolf.game", "org.nolf.game.PadActivity"));
        } catch (RuntimeException e) {      // not there, or too old to have it
            Toast.makeText(this, "Install No One Lives Forever (NOLF-Android.apk) first", Toast.LENGTH_LONG).show();
        }
        finish();
    }
}
