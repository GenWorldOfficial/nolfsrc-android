package org.nolf.game;

import android.content.Context;
import android.media.AudioAttributes;
import android.os.Build;
import android.os.CombinedVibration;
import android.os.Handler;
import android.os.HandlerThread;
import android.os.VibrationAttributes;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.os.VibratorManager;
import android.view.InputDevice;
import java.util.function.Consumer;

/**
 * The game's rumble, in the controller that is being used and in the handheld.
 *
 * A handheld's own controls are a controller to Android, mostly one that has
 * no motor: that is the handheld's. A controller of its own shakes alone;
 * the handheld is then on a table.
 */
class Rumble {
    private final Context context;
    private final Consumer<String> log;
    private volatile int pad = -1;          // the controller last used
    private int told = -2;                  // the one that nolf.log has
    private Handler handler;

    Rumble(Context c, Consumer<String> log) {
        context = c;
        this.log = log;
    }

    void used(InputDevice d) {
        if (d != null)
            pad = d.getId();
    }

    synchronized void go(int heavy, int light, int ms) {
        if (handler == null) {              // (asking Android takes a while; the game does not wait)
            HandlerThread t = new HandlerThread("rumble");
            t.start();
            handler = new Handler(t.getLooper());
        }
        handler.post(() -> {
            try {
                shake(heavy, light, ms);
            } catch (RuntimeException e) {
                if (told != -3)
                    log.accept("rumble: " + e);
                told = -3;
            }
        });
    }

    synchronized void stop() {
        if (handler != null)
            handler.post(() -> {
                try {
                    context.getSystemService(Vibrator.class).cancel();
                    InputDevice d = InputDevice.getDevice(pad);
                    if (d != null)
                        d.getVibrator().cancel();
                } catch (RuntimeException e) {
                    // it ends by itself
                }
            });
    }

    private void shake(int heavy, int light, int ms) {
        int id = pad;
        InputDevice d = InputDevice.getDevice(id);
        boolean has = d != null && d.getVibrator().hasVibrator();
        boolean apart = d != null && d.isExternal();
        Vibrator own = context.getSystemService(Vibrator.class);
        boolean mine = own != null && own.hasVibrator() && !(has && apart);
        if (told != id && told != -3) {
            told = id;
            log.accept("rumble: " + (d == null ? "no controller" : d.getName() + (apart ? ", apart" : ", built in") + (has ? ", has motors" : ", no motors"))
                       + "; the device " + (own == null || !own.hasVibrator() ? "has none" : (own.hasAmplitudeControl() ? "has one" : "has one, of one strength")
                       + (mine ? "" : ", not used")));
        }
        if (has && !(Build.VERSION.SDK_INT >= 31 && both(d, heavy, light, ms)))
            one(d.getVibrator(), heavy, light, ms);
        if (mine)
            one(own, heavy, light, ms);
    }

    private static int level(int n) { return Math.max(1, Math.min(255, n * 255 / 1000)); }

    /** A controller's two motors, the heavy one first as Android numbers them. */
    private static boolean both(InputDevice d, int heavy, int light, int ms) {
        VibratorManager m = d.getVibratorManager();
        int[] ids = m.getVibratorIds();
        if (ids.length < 2)
            return false;
        CombinedVibration.ParallelCombination c = CombinedVibration.startParallel();
        if (heavy > 0)
            c.addVibrator(ids[0], VibrationEffect.createOneShot(ms, level(heavy)));
        if (light > 0)
            c.addVibrator(ids[1], VibrationEffect.createOneShot(ms, level(light)));
        m.vibrate(c.combine());
        return true;
    }

    /** One motor for both; where it only knows on and off, a light one is a short one. */
    private static void one(Vibrator v, int heavy, int light, int ms) {
        double both = Math.min(1, (Math.max(heavy, light * .7) + Math.min(heavy, light) * .2) / 1000);
        int n = (int) (1000 * Math.sqrt(both));     // (small motors hardly turn for a quarter of their strength)
        VibrationEffect e = v.hasAmplitudeControl() ? VibrationEffect.createOneShot(ms, level(n))
            : VibrationEffect.createOneShot(Math.max(15, ms * n / 1000), VibrationEffect.DEFAULT_AMPLITUDE);
        // as a game's, or Android takes it for a key's click, which many have turned off
        if (Build.VERSION.SDK_INT >= 33)
            v.vibrate(e, VibrationAttributes.createForUsage(VibrationAttributes.USAGE_MEDIA));
        else
            v.vibrate(e, new AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_GAME).build());
    }
}
