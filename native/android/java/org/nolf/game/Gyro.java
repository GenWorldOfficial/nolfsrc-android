package org.nolf.game;

import android.content.Context;
import android.hardware.Sensor;
import android.hardware.SensorEvent;
import android.hardware.SensorEventListener;
import android.hardware.SensorManager;
import android.os.Handler;
import android.os.HandlerThread;
import android.view.Display;
import android.view.Surface;
import java.util.function.Consumer;

/**
 * Aiming by turning the handheld. How far it was turned goes to the game, in
 * radians, right and down positive.
 *
 * Left and right is about what is up in the room, whatever way it is held:
 * lying flat it is turned about its screen's middle, standing upright about
 * its long side, and in between either will do. Up and down is about the
 * screen's own left to right.
 */
class Gyro implements SensorEventListener {
    interface Turned { void by(float right, float down); }

    private static final float STEADY = (float) Math.toRadians(1.5);    // a second; slower is less, so a hand's tremble is not seen

    private final SensorManager sensors;
    private final Sensor gyro, gravity;
    private final Display display;
    private final Turned turned;
    private final Consumer<String> log;
    private HandlerThread thread;
    private int rotation, events;
    private long last;
    private float ux, uy = 1, uz;               // up, as the screen has it

    Gyro(Context c, Display d, Turned turned, Consumer<String> log) {
        sensors = c.getSystemService(SensorManager.class);
        gyro = sensors.getDefaultSensor(Sensor.TYPE_GYROSCOPE);
        Sensor g = sensors.getDefaultSensor(Sensor.TYPE_GRAVITY);
        gravity = g != null ? g : sensors.getDefaultSensor(Sensor.TYPE_ACCELEROMETER);
        display = d;
        this.turned = turned;
        this.log = log;
    }

    void start() {
        if (thread != null)
            return;
        log.accept("gyro: " + (gyro == null ? "none here" : gyro.getName() + ", " + gyro.getMinDelay() + " us") + "; up from "
                   + (gravity == null ? "nothing" : gravity.getName()) + "; screen turned " + display.getRotation() * 90);
        if (gyro == null)
            return;
        thread = new HandlerThread("gyro");
        thread.start();
        Handler h = new Handler(thread.getLooper());
        last = 0;
        events = 0;
        sensors.registerListener(this, gyro, 5000, 0, h);
        if (gravity != null)
            sensors.registerListener(this, gravity, 20000, 0, h);
    }

    void stop() {
        if (thread == null)
            return;
        sensors.unregisterListener(this);
        thread.quitSafely();
        thread = null;
    }

    @Override public void onAccuracyChanged(Sensor s, int accuracy) { }

    @Override
    public void onSensorChanged(SensorEvent e) {
        if (events++ % 100 == 0)
            rotation = display.getRotation();
        float x = e.values[0], y = e.values[1], z = e.values[2], sx, sy;    // to the screen's right and up
        switch (rotation) {
        case Surface.ROTATION_90:  sx = -y; sy = x;  break;
        case Surface.ROTATION_180: sx = -x; sy = -y; break;
        case Surface.ROTATION_270: sx = y;  sy = -x; break;
        default:                   sx = x;  sy = y;  break;
        }
        if (e.sensor.getType() != Sensor.TYPE_GYROSCOPE) {
            float k = e.sensor.getType() == Sensor.TYPE_GRAVITY ? 1 : .05f, len = (float) Math.sqrt(sx * sx + sy * sy + z * z);
            if (len > 1) {
                ux += (sx / len - ux) * k;
                uy += (sy / len - uy) * k;
                uz += (z / len - uz) * k;
            }
            return;
        }
        float dt = last == 0 ? 0 : (e.timestamp - last) * 1e-9f;
        last = e.timestamp;
        if (dt <= 0 || dt > .1f)
            return;
        float about = sy * uy + z * uz, most = (float) Math.hypot(sy, z);
        float right = -Math.signum(about) * Math.min(Math.abs(about) * 1.41f, most), down = -sx;
        float speed = (float) Math.hypot(right, down);
        if (speed < STEADY)
            dt *= speed / STEADY;
        turned.by(right * dt, down * dt);
    }
}
