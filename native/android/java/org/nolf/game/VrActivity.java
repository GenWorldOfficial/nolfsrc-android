package org.nolf.game;

import android.content.pm.ApplicationInfo;
import android.os.Bundle;
import android.system.Os;
import android.view.WindowManager;
import java.io.BufferedReader;
import java.io.File;
import java.io.FileReader;
import org.libsdl.app.SDLActivity;

/**
 * The game on a headset (the Quest app, build.sh quest): SDL's activity with
 * nothing of a phone's. What is seen goes through OpenXR (nolfplat_vr.cpp);
 * the window is only there for OpenGL ES to belong to.
 */
public class VrActivity extends SDLActivity {
    @Override
    protected void onCreate(Bundle state) {
        try {
            String dir = getIntent().getStringExtra("dir");
            Os.setenv("NOLF_DIR", dir, true);
            Os.setenv("TMPDIR", getCacheDir().getPath(), true);
            Os.setenv("NOLF_KEEPFOCUS", "1", true);
            Os.setenv("NOLF_ABOUT", NolfActivity.about(this), true);
            Os.setenv("NOLF_LASTRUN", NolfActivity.lastRun(this), true);
            settings(new File(dir, "quest.txt"));
            if ((getApplicationInfo().flags & ApplicationInfo.FLAG_DEBUGGABLE) != 0) {     // tests only
                String args = getIntent().getStringExtra("args"), runtime = getIntent().getStringExtra("runtime");
                if (args != null)
                    Os.setenv("NOLF_ARGS", args, true);
                if (runtime != null)
                    Os.setenv("XR_RUNTIME_JSON", runtime, true);
            }
        } catch (Exception e) {
            android.util.Log.e("nolf", "setenv", e);
        }
        super.onCreate(state);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
    }

    /** quest.txt beside the game's files, where the player made one: "scale 1.2", "hz 90". */
    private static void settings(File f) {
        try (BufferedReader r = new BufferedReader(new FileReader(f))) {
            for (String s; (s = r.readLine()) != null; ) {
                String[] w = s.trim().toLowerCase().split("[\\s=]+");
                if (w.length < 2 || !w[1].matches("[0-9.]+"))
                    continue;
                if (w[0].equals("scale"))
                    Os.setenv("NOLF_VR_SCALE", w[1], true);
                else if (w[0].equals("hz"))
                    Os.setenv("NOLF_VR_HZ", w[1], true);
            }
        } catch (Exception e) {
            // (there is none)
        }
    }

    /** Who has the focus is the headset's to say, through OpenXR: SDL would not start without. */
    @Override
    public void onWindowFocusChanged(boolean hasFocus) { super.onWindowFocusChanged(true); }
}
