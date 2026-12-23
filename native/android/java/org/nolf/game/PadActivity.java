package org.nolf.game;

import android.app.Activity;
import android.content.Context;
import android.content.Intent;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.hardware.display.DisplayManager;
import android.os.Bundle;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.widget.Toast;

/**
 * "NOLF Controller": what the game reads from the controller, to see that it
 * is right, and to choose the right stick by hand where it is not. The game's
 * log is sent from here as well, and what shows over the game and on a second
 * screen is chosen here.
 */
public class PadActivity extends Activity {
    private static final String[] CHOICES = { "automatic", "first pair", "second pair" };
    private Sticks sticks;
    private String axes = "", device = "Move a stick or press a button", key = "";
    private Screen screen;

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        sticks = new Sticks(this, s -> {});
        screen = new Screen(this);
        screen.setOnTouchListener((v, e) -> {
            if (e.getActionMasked() != MotionEvent.ACTION_DOWN)
                return true;
            if (e.getY() < v.getHeight() * 0.14f && e.getX() > v.getWidth() * 0.7f)
                sendLog();
            else if (e.getY() < v.getHeight() * 0.8f)
                return true;
            else if (screens() > 1 && e.getY() < v.getHeight() * 0.9f)
                getSharedPreferences("nolf", MODE_PRIVATE).edit().putInt("panel", 1 - panel()).commit();
            else if (e.getX() < v.getWidth() / 2f)
                sticks.choose(this, (sticks.chosen() + 1) % CHOICES.length);
            else
                getSharedPreferences("nolf", MODE_PRIVATE).edit().putInt("numbers", (numbers() + 1) % NUMBERS.length).commit();
            screen.invalidate();
            return true;
        });
        setContentView(screen);
    }

    private void sendLog() {
        Intent i = LogProvider.send(this);
        if (i != null)
            startActivity(i);
        else
            Toast.makeText(this, "No log yet: start the game once first", Toast.LENGTH_LONG).show();
    }

    /** What is written over the game: nothing, its speed, that and the controller. */
    private static final String[] NUMBERS = { "off", "speed", "speed and controller" };
    private int numbers() {
        return getSharedPreferences("nolf", MODE_PRIVATE).getInt("numbers", 1);
    }

    /** Weapons, objectives and messages on the second screen (Panel), or not. */
    private int panel() {
        return getSharedPreferences("nolf", MODE_PRIVATE).getInt("panel", 1);
    }

    private int screens() {
        return getSystemService(DisplayManager.class).getDisplays().length;
    }

    @Override
    public boolean dispatchGenericMotionEvent(MotionEvent e) {
        if (!sticks.read(e))
            return super.dispatchGenericMotionEvent(e);
        InputDevice d = e.getDevice();
        Sticks.Pad p = sticks.pads.get(d.getId());
        device = d.getName() + ":  right stick is "
            + (p.pair < 0 ? "none" : Sticks.axisName(p.pairs.get(p.pair)[0]) + " + " + Sticks.axisName(p.pairs.get(p.pair)[1]));
        StringBuilder s = new StringBuilder();
        for (InputDevice.MotionRange m : d.getMotionRanges())
            s.append(Sticks.axisName(m.getAxis())).append(String.format(" %.2f\n", e.getAxisValue(m.getAxis())));
        axes = s.toString();
        screen.invalidate();
        return true;
    }

    @Override
    public boolean dispatchKeyEvent(KeyEvent e) {
        if (e.isSystem() && !KeyEvent.isGamepadButton(e.getKeyCode()))
            return super.dispatchKeyEvent(e);
        if (e.getAction() == KeyEvent.ACTION_DOWN)
            key = KeyEvent.keyCodeToString(e.getKeyCode()).replace("KEYCODE_", "");
        screen.invalidate();
        return true;
    }

    private class Screen extends View {
        private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        Screen(Context c) { super(c); }

        private void stick(Canvas c, String name, float x, float y, float r, float dx, float dy) {
            p.setStyle(Paint.Style.STROKE);
            p.setStrokeWidth(r / 30);
            p.setColor(Color.WHITE);
            c.drawCircle(x, y, r, p);
            p.setStyle(Paint.Style.FILL);
            p.setColor(Color.rgb(255, 210, 0));
            c.drawCircle(x + dx * r, y + dy * r, r / 6, p);
            p.setColor(Color.WHITE);
            c.drawText(name + String.format("  %.2f  %.2f", dx, dy), x - r, y + r * 1.4f, p);
        }

        @Override
        protected void onDraw(Canvas c) {
            float h = getHeight(), w = getWidth(), t = h / 24;
            float[] o = sticks.out;
            c.drawColor(Color.rgb(20, 40, 110));
            p.setTextSize(t);
            p.setColor(Color.WHITE);
            c.drawText("What NOLF reads from the controller: each dot follows its stick.", t, t * 2, p);
            c.drawText(device, t, t * 4, p);
            stick(c, "Left", w * 0.2f, h * 0.45f, h * 0.18f, o[Sticks.LX], o[Sticks.LY]);
            stick(c, "Right", w * 0.5f, h * 0.45f, h * 0.18f, o[Sticks.RX], o[Sticks.RY]);
            c.drawText(String.format("Triggers  L %.2f   R %.2f      Button  %s", o[Sticks.LT], o[Sticks.RT], key), t, h * 0.78f, p);
            float y = t * 5.5f;
            for (String s : axes.split("\n"))
                c.drawText(s, w * 0.75f, y += t * 1.2f, p);
            p.setColor(Color.rgb(255, 210, 0));
            p.setTextAlign(Paint.Align.RIGHT);
            c.drawText("Send the log  (tap here)", w - t, t * 2, p);
            p.setTextAlign(Paint.Align.LEFT);
            if (screens() > 1)
                c.drawText("Second screen in the game: " + (panel() == 1 ? "on" : "off") + "  (tap to change)", t, h * 0.86f, p);
            c.drawText("Right stick: " + CHOICES[sticks.chosen()] + "  (tap to change)", t, h * 0.95f, p);
            p.setTextAlign(Paint.Align.RIGHT);
            c.drawText("Numbers in the game: " + NUMBERS[numbers()] + "  (tap to change)", w - t, h * 0.95f, p);
            p.setTextAlign(Paint.Align.LEFT);
        }
    }
}
