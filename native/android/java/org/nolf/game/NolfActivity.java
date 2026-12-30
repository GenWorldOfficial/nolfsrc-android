package org.nolf.game;

import android.app.ActivityManager;
import android.app.ApplicationExitInfo;
import android.content.Context;
import android.hardware.display.DisplayManager;
import android.net.wifi.WifiManager;
import android.os.Build;
import android.os.Bundle;
import android.system.Os;
import android.util.DisplayMetrics;
import android.view.Display;
import android.view.Gravity;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.animation.DecelerateInterpolator;
import android.widget.FrameLayout;
import java.util.Date;
import java.util.HashSet;
import java.util.Set;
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
            Os.setenv("NOLF_READOUT", "" + getSharedPreferences("nolf", Context.MODE_PRIVATE).getInt("readout", 0), true);
            Os.setenv("NOLF_ABOUT", about(this), true);
            Os.setenv("NOLF_LASTRUN", lastRun(this), true);
        } catch (Exception e) {
            android.util.Log.e("nolf", "setenv", e);
        }
        // M-P1-29: beside the camera too. Android keeps a strip free there
        // otherwise, and the picture, in the whole screen's proportions, is
        // made smaller to fit, with black all round it
        getWindow().getAttributes().layoutInDisplayCutoutMode =
            android.view.WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS;
        super.onCreate(state);
    }

    static String about(Context c) throws Exception {
        return "version " + c.getPackageManager().getPackageInfo(c.getPackageName(), 0).versionName + " on "
            + Build.MANUFACTURER + " " + Build.MODEL + " (" + Build.HARDWARE + "), Android " + Build.VERSION.RELEASE
            + ", " + new Date();
    }

    /** How the game's last run ended, as Android has it: a crash, no memory, closed by hand... */
    static String lastRun(Context c) {
        ActivityManager am = c.getSystemService(ActivityManager.class);
        for (ApplicationExitInfo i : am.getHistoricalProcessExitReasons(c.getPackageName(), 0, 0)) {
            if (!i.getProcessName().endsWith(":game"))
                continue;
            String[] why = { "unknown", "it left by itself", "signal", "low memory", "crash (Java)", "crash (native)",
                             "not responding", "did not start", "permission changed", "too much used", "closed by the user",
                             "stopped", "something it needs died", "other" };
            int r = i.getReason();
            return "ended " + new Date(i.getTimestamp()) + ": " + (r >= 0 && r < why.length ? why[r] : "reason " + r)
                + ", status " + i.getStatus() + ", " + i.getPss() / 1024 + " MB"
                + (i.getDescription() != null ? ", " + i.getDescription() : "");
        }
        return "none known";
    }

    private static native void nativeSticks(float lx, float ly, float rx, float ry, float lt, float rt);
    private static native void nativeLog(String s);
    private static native void nativeKey(String s);
    private static native void nativeBack(int which, boolean down);

    private Sticks sticks;
    private final Set<String> told = new HashSet<>();

    /** Each kind of input once, in nolf.log: what this device sends. */
    private void tell(String s) {
        if (told.size() < 80 && told.add(s))
            nativeLog(s);
    }

    @Override
    public boolean dispatchGenericMotionEvent(MotionEvent e) {
        InputDevice d = e.getDevice();
        tell("motion from " + (d == null ? "no device" : d.getName()) + ", source " + Integer.toHexString(e.getSource())
             + ", " + MotionEvent.actionToString(e.getActionMasked()));
        if (sticks == null)
            sticks = new Sticks(this, NolfActivity::nativeLog);
        boolean read = sticks.read(e);
        if (read) {
            padUsed = true;
            rumble.used(d);
            float[] o = sticks.out;
            nativeSticks(o[0], o[1], o[2], o[3], o[4], o[5]);
        }
        if (e.isFromSource(InputDevice.SOURCE_JOYSTICK) && hatForPanel(e))
            return true;
        // Taken, whether or not SDL knows the device: of a stick's motion that
        // nobody takes, Android makes presses of the arrow keys, and those
        // turn the view.
        return super.dispatchGenericMotionEvent(e) || read;
    }

    private static boolean isPad(InputDevice d) {
        return d != null && d.getKeyboardType() != InputDevice.KEYBOARD_TYPE_ALPHABETIC
            && (d.supportsSource(InputDevice.SOURCE_GAMEPAD) || d.supportsSource(InputDevice.SOURCE_JOYSTICK));
    }

    @Override
    public boolean dispatchKeyEvent(KeyEvent e) {
        InputDevice d = e.getDevice();
        int k = e.getKeyCode();
        if (forPanel(e))
            return true;
        String name = KeyEvent.keyCodeToString(k).replace("KEYCODE_", "") + " FROM " + (d == null ? "NO DEVICE" : d.getName());
        // Made up by Android from something nobody took, or a key no
        // controller has (some send keys for a stick, beside the stick)
        boolean drop = (e.getFlags() & KeyEvent.FLAG_FALLBACK) != 0
            || (isPad(d) && !e.isSystem() && !KeyEvent.isGamepadButton(k)
                && !(k >= KeyEvent.KEYCODE_DPAD_UP && k <= KeyEvent.KEYCODE_DPAD_CENTER));
        if (e.getAction() == KeyEvent.ACTION_DOWN && e.getRepeatCount() == 0) {
            tell("key " + name + ", source " + Integer.toHexString(e.getSource()) + ", flags "
                 + Integer.toHexString(e.getFlags()) + (drop ? ": not used" : ""));
            nativeKey(name + (drop ? " : NOT USED" : ""));
            if (isPad(d)) {
                padUsed = true;
                rumble.used(d);
            }
        }
        // the two buttons on a handheld's back (M-P7-18), from whatever they
        // are part of: SDL's controllers have no place for them
        if (!drop && (k == KeyEvent.KEYCODE_BUTTON_C || k == KeyEvent.KEYCODE_BUTTON_Z)) {
            nativeBack(k == KeyEvent.KEYCODE_BUTTON_C ? 0 : 1, e.getAction() == KeyEvent.ACTION_DOWN);
            return true;
        }
        return drop || super.dispatchKeyEvent(e);
    }

    // ---- the panel over the game by the controller: the d-pad goes about in
    // it, A presses, B closes it. Those are not the game's meanwhile, and one
    // that was pressed here is not until it is let go; everything else is.

    private boolean padUsed, hatTaken;
    private int hatX, hatY;
    private final Set<Integer> taken = new HashSet<>();

    private boolean steers() { return over != null && over.getVisibility() == View.VISIBLE; }

    private void steer() {
        if (!steers())
            return;
        int x = hatX + (taken.contains(KeyEvent.KEYCODE_DPAD_RIGHT) ? 1 : 0) - (taken.contains(KeyEvent.KEYCODE_DPAD_LEFT) ? 1 : 0),
            y = hatY + (taken.contains(KeyEvent.KEYCODE_DPAD_DOWN) ? 1 : 0) - (taken.contains(KeyEvent.KEYCODE_DPAD_UP) ? 1 : 0);
        over.steer(Integer.signum(x), y != 0 && x != 0 ? 0 : Integer.signum(y));
    }

    private boolean forPanel(KeyEvent e) {
        int k = e.getKeyCode();
        boolean push = k == KeyEvent.KEYCODE_BUTTON_A || k == KeyEvent.KEYCODE_DPAD_CENTER;
        if (e.getAction() == KeyEvent.ACTION_UP) {
            if (!taken.remove(k))
                return false;
            if (push && steers())
                over.push(false);
            steer();
            return true;
        }
        if (taken.contains(k))
            return true;
        if (!steers() || e.getAction() != KeyEvent.ACTION_DOWN || e.getRepeatCount() > 0
            || !(push || k == KeyEvent.KEYCODE_BUTTON_B || k >= KeyEvent.KEYCODE_DPAD_UP && k <= KeyEvent.KEYCODE_DPAD_RIGHT))        // (of whatever: some handhelds' d-pads are keyboards)
            return false;
        taken.add(k);
        padUsed = true;
        rumble.used(e.getDevice());
        if (k == KeyEvent.KEYCODE_BUTTON_B)
            overToggle();
        else if (push)
            over.push(true);
        else
            steer();
        return true;
    }

    /** Most controllers' d-pads are axes. Let go always goes on to the game, so that nothing sticks there. */
    private boolean hatForPanel(MotionEvent e) {
        int x = Math.round(e.getAxisValue(MotionEvent.AXIS_HAT_X)), y = Math.round(e.getAxisValue(MotionEvent.AXIS_HAT_Y));
        boolean on = x != 0 || y != 0;
        if (!steers() && !hatTaken)
            return false;
        for (int i = 0; i < e.getHistorySize(); i++) {      // (a quick tap may come in one with its end)
            hatX = Math.round(e.getHistoricalAxisValue(MotionEvent.AXIS_HAT_X, i));
            hatY = Math.round(e.getHistoricalAxisValue(MotionEvent.AXIS_HAT_Y, i));
            steer();
        }
        hatX = x;
        hatY = y;
        steer();
        hatTaken = on;
        return on;
    }

    // ---- what is felt in the hands (Rumble)

    private final Rumble rumble = new Rumble(this, NolfActivity::nativeLog);

    /** From the game, on its own thread (nolfplat_panel.cpp): two motors, 0..1000, and for how long. */
    public void rumble(int heavy, int light, int ms) { rumble.go(heavy, light, ms); }

    // ---- aiming by turning the handheld (Gyro)

    private static native void nativeGyro(float right, float down);
    private Gyro gyro;

    @Override
    protected void onResume() {
        super.onResume();
        if (mBrokenLibraries)
            return;
        if (gyro == null)
            gyro = new Gyro(this, getWindowManager().getDefaultDisplay(), NolfActivity::nativeGyro, this::tell);
        gyro.start();
        holdWifi(true);
    }

    // For a game on the Wi-Fi. Android drops what is sent to everyone there,
    // which is how a game is looked for, and rests the radio between packets,
    // which is felt as lag.
    private WifiManager.MulticastLock everyone;
    private WifiManager.WifiLock awake;

    private void holdWifi(boolean hold) {
        try {
            if (everyone == null) {
                WifiManager w = (WifiManager)getApplicationContext().getSystemService(WIFI_SERVICE);
                if (w == null)
                    return;
                everyone = w.createMulticastLock("nolf");
                everyone.setReferenceCounted(false);
                awake = w.createWifiLock(Build.VERSION.SDK_INT >= 29 ? WifiManager.WIFI_MODE_FULL_LOW_LATENCY
                                                                     : WifiManager.WIFI_MODE_FULL_HIGH_PERF, "nolf");
                awake.setReferenceCounted(false);
            }
            if (hold) {
                everyone.acquire();
                awake.acquire();
            } else {
                everyone.release();
                awake.release();
            }
        } catch (RuntimeException e) {
            tell("Wi-Fi: " + e);
        }
    }

    @Override
    protected void onPause() {
        if (gyro != null)
            gyro.stop();
        rumble.stop();
        nativeBack(0, false);
        nativeBack(1, false);
        taken.clear();
        if (over != null)
            over.leave();
        if (panel != null)
            panel.face.leave();
        holdWifi(false);
        super.onPause();
    }

    // ---- the second screen (Panel)

    private static native void nativePanel(boolean on);
    private static native void nativePanelOver(boolean over);
    private static native void nativePanelTouch(String s);
    private static native void nativeTyped(String s);

    /** The panel's keyboard: the same way as one that is plugged in. */
    private static void typed(int code, boolean down, String text) {
        if (text != null)
            nativeTyped(text);
        if (down)
            onNativeKeyDown(code);
        else
            onNativeKeyUp(code);
    }

    /** From the game, on its own thread (nolfplat_panel.cpp): there is something to type. */
    public void panelTyping(boolean on) {
        runOnUiThread(() -> { Panel.Face f = panel != null ? panel.face : over; if (f != null) f.typing(on); });
    }

    private Panel panel;
    private boolean panelClosed;        // by hand, until the next start

    private final DisplayManager.DisplayListener screens = new DisplayManager.DisplayListener() {
        @Override public void onDisplayAdded(int id) { openPanel(); }
        @Override public void onDisplayRemoved(int id) { }
        @Override public void onDisplayChanged(int id) { if (panel == null) openPanel(); }
    };

    /**
     * The handheld's own second screen, if it has one. Not a television: that
     * shows the game.
     */
    private Display secondScreen() {
        Display mine = getWindowManager().getDefaultDisplay();
        for (Display d : getSystemService(DisplayManager.class).getDisplays()) {
            if (d.getDisplayId() == mine.getDisplayId() || d.getDisplayId() == Display.DEFAULT_DISPLAY
                || d.getState() == Display.STATE_OFF || (d.getFlags() & Display.FLAG_PRIVATE) != 0)
                continue;
            int type = 0;               // Display.TYPE_...: 1 built in, 2 external, 4 simulated, 5 another app's
            try {
                type = (Integer) Display.class.getMethod("getType").invoke(d);
            } catch (Exception e) {
                // not to be had: its shape alone says what it is
            }
            DisplayMetrics m = new DisplayMetrics();
            d.getRealMetrics(m);
            float wide = Math.max(m.widthPixels, m.heightPixels) / (float) Math.max(1, Math.min(m.widthPixels, m.heightPixels));
            boolean use = type == 1 || type == 4 || type != 5 && wide < 1.5f;
            tell("screen " + d.getDisplayId() + ": " + d.getName() + ", " + m.widthPixels + "x" + m.heightPixels + ", type " + type
                 + ", flags " + Integer.toHexString(d.getFlags()) + (use ? "" : ": not used"));
            if (use)
                return d;
        }
        return null;
    }

    private void openPanel() {
        overGame();
        if (panel != null || panelClosed || !started || mBrokenLibraries
            || getSharedPreferences("nolf", Context.MODE_PRIVATE).getInt("panel", 1) == 0)
            return;
        Display d = secondScreen();
        if (d == null)
            return;
        if (over != null)
            overToggle();
        try {
            Panel p = new Panel(this, d, NolfActivity::nativePanelTouch, NolfActivity::typed, () -> { panelClosed = true; closePanel(); });
            p.setOnDismissListener(x -> { if (panel == p) { panel = null; nativePanel(false); overGame(); } });
            p.show();
            panel = p;
            nativePanel(true);
            tell("second screen: open");
            overGame();
        } catch (RuntimeException e) {
            tell("second screen: " + e);
        }
    }

    private void closePanel() {
        if (panel != null)
            panel.dismiss();
    }

    // ---- the same over the game, where there is no second screen: a button at
    // the right edge while a level is played opens it, and closes it

    private Panel.Tab tab;
    private Panel.Face over;
    private boolean playing;

    /** From the game, on its own thread (nolfplat_panel.cpp): a level, or a menu. */
    public void panelPlay(boolean on) {
        runOnUiThread(() -> { playing = on; overGame(); });
    }

    private void overGame() {
        if (mBrokenLibraries)
            return;
        boolean may = playing && panel == null && !panelClosed
            && getSharedPreferences("nolf", Context.MODE_PRIVATE).getInt("panel", 1) != 0 && secondScreen() == null;
        if (may && tab == null) {
            tab = new Panel.Tab(this, this::overToggle);
            int h = getResources().getDisplayMetrics().heightPixels, s = Math.max(h / 8, (int)(44 * getResources().getDisplayMetrics().density));
            FrameLayout.LayoutParams at = new FrameLayout.LayoutParams(s, s, Gravity.RIGHT | Gravity.TOP);
            at.topMargin = h * 13 / 100;
            addContentView(tab, at);
        }
        if (tab != null)
            tab.setVisibility(may ? View.VISIBLE : View.GONE);
        if (over != null && !may)
            over.leave();
        if (over != null)
            over.setVisibility(may ? View.VISIBLE : View.GONE);     // (it is there again after a menu)
    }

    private void overToggle() {
        if (over != null) {
            Panel.Face gone = over;
            over = null;
            nativePanel(false);
            gone.setEnabled(false);
            gone.leave();
            gone.animate().alpha(0).setDuration(130).setUpdateListener(a -> gone.grown(1 - .04f * a.getAnimatedFraction())).withEndAction(
                () -> { if (gone.getParent() != null) ((ViewGroup) gone.getParent()).removeView(gone); });
        } else {
            View all = getWindow().getDecorView();
            int w = all.getWidth(), h = all.getHeight() * 96 / 100;
            w = Math.min(w - 2 * tab.getWidth(), h * 1240 / 1080);
            over = new Panel.Face(this, NolfActivity::nativePanelTouch, NolfActivity::typed, this::overToggle, true);
            over.steered(padUsed);
            addContentView(over, new FrameLayout.LayoutParams(w, h, Gravity.CENTER));
            over.setAlpha(0);
            Panel.Face face = over;     // (it grows in its own drawing: the view's own scale would cut it off, see grown)
            face.grown(.94f);
            face.animate().alpha(1).setDuration(170).setInterpolator(new DecelerateInterpolator())
                .setUpdateListener(a -> face.grown(.94f + .06f * a.getAnimatedFraction()));
            nativePanel(true);
        }
        tab.open(over != null);
        nativePanelOver(over != null);          // the game goes a little slower behind it
    }

    private boolean started;

    @Override
    protected void onStart() {
        super.onStart();
        started = true;
        getSystemService(DisplayManager.class).registerDisplayListener(screens, null);
        openPanel();
    }

    @Override
    protected void onStop() {
        started = false;
        getSystemService(DisplayManager.class).unregisterDisplayListener(screens);
        closePanel();
        super.onStop();
    }

    /** From the game, on its own thread (nolfplat_panel.cpp). */
    public void panelState(byte[] text) {
        runOnUiThread(() -> { Panel.Face f = panel != null ? panel.face : over; if (f != null) f.state(text); });
    }

    public void panelPicture(byte[] name, int w, int h, int[] pixels) {
        runOnUiThread(() -> { Panel.Face f = panel != null ? panel.face : over; if (f != null) f.picture(name, w, h, pixels); });
    }

    @Override
    protected String[] getLibraries() {
        return new String[] { "SDL2", "main" };
    }
}
