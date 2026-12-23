package org.nolf.game;

import android.os.Bundle;
import android.system.Os;
import android.view.MotionEvent;
import org.libsdl.app.SDLActivity;

/** The game: SDL's activity, told where the game's folder is. */
public class NolfActivity extends SDLActivity {
    @Override
    protected void onCreate(Bundle state) {
        try {
            Os.setenv("NOLF_DIR", getIntent().getStringExtra("dir"), true);
            String args = getIntent().getStringExtra("args");
            if (args != null)
                Os.setenv("NOLF_ARGS", args, true);
            Os.setenv("TMPDIR", getCacheDir().getPath(), true);
            Os.setenv("NOLF_KEEPFOCUS", "1", true);     // SDL holds the game while it is away
        } catch (Exception e) {
            android.util.Log.e("nolf", "setenv", e);
        }
        super.onCreate(state);
    }

    private static native void nativeSticks(float lx, float ly, float rx, float ry, float lt, float rt);
    private static native void nativeLog(String s);

    private Sticks sticks;

    @Override
    public boolean dispatchGenericMotionEvent(MotionEvent e) {
        if (sticks == null)
            sticks = new Sticks(this, NolfActivity::nativeLog);
        if (sticks.read(e)) {
            float[] o = sticks.out;
            nativeSticks(o[0], o[1], o[2], o[3], o[4], o[5]);
        }
        return super.dispatchGenericMotionEvent(e);
    }

    @Override
    protected String[] getLibraries() {
        return new String[] { "SDL2", "main" };
    }
}
