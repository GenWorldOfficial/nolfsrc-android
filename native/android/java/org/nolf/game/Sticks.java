package org.nolf.game;

import android.content.Context;
import android.util.SparseArray;
import android.view.InputDevice;
import android.view.MotionEvent;
import java.util.ArrayList;
import java.util.List;

/**
 * The sticks and triggers of whatever controllers there are, as one.
 *
 * Which axes the right stick has differs: Z and RZ by Android's rule, RX and
 * RY on others, and the pair that is not the stick may be the triggers.
 * Android gives all four the range -1..1 and says 0 of each until it first
 * changes, so that only how a pair moves tells: a trigger rests at an end of
 * its range and comes from there; a stick comes out of the middle, both ways.
 */
class Sticks {
    static final int LX = 0, LY = 1, RX = 2, RY = 3, LT = 4, RT = 5;
    final float[] out = new float[6];       // -1..1, down positive; the triggers 0..1

    static class Pad {
        String name;
        List<int[]> pairs = new ArrayList<>();      // what could be the right stick, the likeliest first
        float[][] rest;                     // where each of a pair's axes rests: 0, or an end of a trigger's
        boolean[][] moved;
        int[][] middle;                     // events it has been in the middle for
        boolean[] negative;                 // it has gone the way no trigger that rests at 0 does
        int pair = -1;                      // the one taken
        int[] left = {}, right = {};        // axes that are triggers for certain
        float[] out = new float[6];
    }
    final SparseArray<Pad> pads = new SparseArray<>();
    private int wanted;                     // 0: found out as above; or a pair, from 1

    interface Log { void line(String s); }
    private final Log log;

    Sticks(Context c, Log log) {
        this.log = log;
        wanted = c.getSharedPreferences("nolf", Context.MODE_PRIVATE).getInt("rightstick", 0);
    }
    void choose(Context c, int n) {
        wanted = n;
        c.getSharedPreferences("nolf", Context.MODE_PRIVATE).edit().putInt("rightstick", n).commit();
    }
    int chosen() { return wanted; }

    static String axisName(int axis) { return MotionEvent.axisToString(axis).replace("AXIS_", ""); }

    static InputDevice.MotionRange range(InputDevice d, int axis) {
        return d.getMotionRange(axis, InputDevice.SOURCE_JOYSTICK);
    }
    private static boolean has(InputDevice d, int axis) { return range(d, axis) != null; }

    /** -1..1; an axis that only goes one way from its lowest. */
    static float value(MotionEvent e, InputDevice d, int axis) {
        InputDevice.MotionRange r = range(d, axis);
        if (r == null || r.getRange() <= 0)
            return 0;
        float v = e.getAxisValue(axis);
        v = r.getMin() < 0 ? v / Math.max(-r.getMin(), Math.abs(r.getMax())) : (v - r.getMin()) / r.getRange() * 2 - 1;
        return Math.max(-1, Math.min(1, v));
    }
    private static float trigger(MotionEvent e, InputDevice d, int[] axes) {
        float v = 0;
        for (int a : axes)
            if (has(d, a))
                v = Math.max(v, range(d, a).getMin() < 0 ? value(e, d, a) : (value(e, d, a) + 1) / 2);
        return v;
    }

    private Pad pad(InputDevice d) {
        Pad p = pads.get(d.getId());
        if (p != null)
            return p;
        p = new Pad();
        p.name = d.getName();
        if (has(d, MotionEvent.AXIS_Z) && has(d, MotionEvent.AXIS_RZ))
            p.pairs.add(new int[] { MotionEvent.AXIS_Z, MotionEvent.AXIS_RZ });
        if (has(d, MotionEvent.AXIS_RX) && has(d, MotionEvent.AXIS_RY))
            p.pairs.add(new int[] { MotionEvent.AXIS_RX, MotionEvent.AXIS_RY });
        if (p.pairs.isEmpty() && has(d, MotionEvent.AXIS_Z) && has(d, MotionEvent.AXIS_RX))
            p.pairs.add(new int[] { MotionEvent.AXIS_Z, MotionEvent.AXIS_RX });
        p.rest = new float[p.pairs.size()][2];
        p.moved = new boolean[p.pairs.size()][2];
        p.middle = new int[p.pairs.size()][2];
        p.negative = new boolean[p.pairs.size()];
        if (has(d, MotionEvent.AXIS_LTRIGGER) || has(d, MotionEvent.AXIS_BRAKE) || has(d, MotionEvent.AXIS_GAS)) {
            p.left = new int[] { MotionEvent.AXIS_LTRIGGER, MotionEvent.AXIS_BRAKE };
            p.right = new int[] { MotionEvent.AXIS_RTRIGGER, MotionEvent.AXIS_GAS };
        }
        pads.put(d.getId(), p);
        StringBuilder s = new StringBuilder("sticks from " + p.name + ":");
        for (InputDevice.MotionRange m : d.getMotionRanges())
            s.append(" ").append(axisName(m.getAxis())).append("[").append(m.getMin()).append("..")
             .append(m.getMax()).append("]");
        log.line(s.toString());
        return p;
    }

    /** Takes a controller's event; false when it is not one. */
    boolean read(MotionEvent e) {
        if (!e.isFromSource(InputDevice.SOURCE_JOYSTICK) || e.getActionMasked() != MotionEvent.ACTION_MOVE)
            return false;
        InputDevice d = e.getDevice();
        if (d == null || !has(d, MotionEvent.AXIS_X) || !has(d, MotionEvent.AXIS_Y))
            return false;
        Pad p = pad(d);
        int take = -1;
        float best = 0;
        for (int i = 0; i < p.pairs.size(); i++) {
            for (int k = 0; k < 2; k++) {
                float v = value(e, d, p.pairs.get(i)[k]);
                if (!p.moved[i][k] && Math.abs(v) > 0.02f) {
                    p.moved[i][k] = true;
                    if (Math.abs(v) > 0.88f)
                        p.rest[i][k] = Math.signum(v);
                }
                // a stick flicked faster than it could be followed looked like
                // a trigger: it stays in the middle once let go
                p.middle[i][k] = Math.abs(v) < 0.06f ? p.middle[i][k] + 1 : 0;
                if (p.rest[i][k] != 0 && p.middle[i][k] >= 8)
                    p.rest[i][k] = 0;
                if (p.rest[i][k] == 0 && v < -0.1f)
                    p.negative[i] = true;
            }
            float score = 1;                // (the first unless another is likelier)
            if (p.rest[i][0] != 0 || p.rest[i][1] != 0)
                score = 0;
            else if (p.negative[i])
                score = 4;
            else if (p.moved[i][0] && p.moved[i][1])
                score = 3;
            else if (i == 0 && (p.moved[i][0] || p.moved[i][1]))
                score = 3.5f;
            else if (p.moved[i][0] || p.moved[i][1])
                score = 2;
            if (score > best) {
                best = score;
                take = i;
            }
        }
        if (wanted > 0 && wanted <= p.pairs.size())
            take = wanted - 1;
        if (take != p.pair) {
            p.pair = take;
            log.line("the right stick of " + p.name + " is "
                     + (take < 0 ? "none" : axisName(p.pairs.get(take)[0]) + " and " + axisName(p.pairs.get(take)[1])));
        }
        p.out[LX] = value(e, d, MotionEvent.AXIS_X);
        p.out[LY] = value(e, d, MotionEvent.AXIS_Y);
        p.out[RX] = take < 0 ? 0 : value(e, d, p.pairs.get(take)[0]);
        p.out[RY] = take < 0 ? 0 : value(e, d, p.pairs.get(take)[1]);
        p.out[LT] = trigger(e, d, p.left);
        p.out[RT] = trigger(e, d, p.right);
        if (p.left.length == 0)             // the other pair, by how far it is from where it rests
            for (int i = 0; i < p.pairs.size(); i++)
                if (i != take)
                    for (int k = 0; k < 2; k++) {
                        float rest = p.rest[i][k];
                        p.out[LT + k] = p.moved[i][k] ? Math.min(1, Math.abs(value(e, d, p.pairs.get(i)[k]) - rest) / (rest != 0 ? 2 : 1)) : 0;
                    }
        for (int k = 0; k < 6; k++) {       // of several controllers, the one pushed farthest
            out[k] = 0;
            for (int i = pads.size(); i-- > 0;) {
                if (InputDevice.getDevice(pads.keyAt(i)) == null) {
                    pads.removeAt(i);
                    continue;
                }
                float v = pads.valueAt(i).out[k];
                if (Math.abs(v) > Math.abs(out[k]))
                    out[k] = v;
            }
        }
        return true;
    }
}
