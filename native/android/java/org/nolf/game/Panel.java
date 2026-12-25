package org.nolf.game;

import android.app.Presentation;
import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.LinearGradient;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RectF;
import android.graphics.Shader;
import android.graphics.Typeface;
import android.os.Bundle;
import android.os.SystemClock;
import android.text.Layout;
import android.text.StaticLayout;
import android.text.TextPaint;
import android.text.TextUtils;
import android.util.SparseIntArray;
import android.view.Display;
import android.view.HapticFeedbackConstants;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.ViewConfiguration;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowManager;
import java.nio.charset.Charset;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;
import java.util.function.Consumer;

/**
 * The second screen of a handheld that has one: what is carried, to choose
 * from by touch, the objectives, and what was said and read last. The game
 * says what is on it (src/modern/cshell/p7_panel.cpp has how); what is
 * touched goes back to it.
 */
class Panel extends Presentation {
    final Face face;

    /** A key of the keyboard, as a real one's; and what it types, if it does. */
    interface Typed { void key(int code, boolean down, String text); }

    Panel(Context c, Display d, Consumer<String> touched, Typed typed, Runnable close) {
        super(c, d, android.R.style.Theme_DeviceDefault_NoActionBar_Fullscreen);
        // The controller stays the game's whatever is touched here: a window
        // that can have the focus takes it, and the buttons with it.
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE | WindowManager.LayoutParams.FLAG_NOT_TOUCH_MODAL
            | WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON | WindowManager.LayoutParams.FLAG_LAYOUT_IN_SCREEN
            | WindowManager.LayoutParams.FLAG_FULLSCREEN);
        setCancelable(false);
        face = new Face(getContext(), touched, typed, close, false);
    }

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        face.setSystemUiVisibility(View.SYSTEM_UI_FLAG_LAYOUT_STABLE | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
            | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_FULLSCREEN
            | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY);
        setContentView(face);
    }

    /** What the screen shows, and the touching of it. */
    static class Face extends View {
        private static final Charset LATIN = Charset.forName("windows-1252");
        private static final int
            NIGHT = 0xff0b1322, CELL = 0xff1b2943, LINE = 0xff33486e, BLUE = 0xff2e8fd8, SKY = 0xff59dcf5, ORANGE = 0xfff0a000,
            GREEN = 0xffb8cc60, YELLOW = 0xffffe860, WHITE = 0xfff4f6fa, GREY = 0xff93a3bf, RED = 0xffd8432f, ARMOR = 0xff3f74d8,
            PAPER = 0xfff3e6c0, INK = 0xff1a1408;
        private static final int GEAR = 0, GOALS = 1, TALK = 2, KEYS = 3;
        private static final String[] TABS = { "Weapons", "Objectives", "Messages", "Keyboard" };
        private static final int SPOKEN = 0, NOTE = 1;

        private static class Item { int id, count, key; String name, icon; boolean on, gadget, have = true; }
        private static class Goal { boolean done; String text; }
        private static class Line { int kind, number; String text; }
        /** What can be pressed: where it takes a touch, where it is drawn, and whether it scrolls. */
        private static class Spot {
            final RectF r, look;
            final String act;
            final boolean scrolls;
            Spot(RectF r, String act, RectF look, boolean scrolls) { this.r = r; this.act = act; this.look = look; this.scrolls = scrolls; }
        }

        private String mode = "menu", title = "", clipIcon = "";
        private String say;                         // what is being typed to be said, if anything
        private int health, maxHealth = 100, armor, maxArmor = 100, clip = -1, rest;
        private List<Item> weapons = new ArrayList<>(), ammo = new ArrayList<>(), keys = new ArrayList<>();
        private List<Goal> goals = new ArrayList<>();
        private List<String> choices = new ArrayList<>();
        private List<Line> lines = new ArrayList<>();
        private String goalsSeen = "";
        private int linesSeen = -1;
        private boolean first = true;

        private final Map<String, Bitmap> pictures = new HashMap<>();
        private final Consumer<String> touched;
        private final Runnable close;
        private int tab = GEAR;
        private final float[] scroll = new float[4], scrollMax = new float[4];
        private String armed = "", flash = "";      // a button that waits for its second tap; one just done
        private final Runnable disarm = () -> { armed = ""; flash = ""; invalidate(); };

        private final List<Spot> spots = new ArrayList<>();
        private final List<Spot> places = new ArrayList<>();    // those too that are scrolled out of sight
        private Spot down;
        private int downId;
        private float downY, lastY;
        private boolean dragging;
        /** A key held down takes the weapon in hand. */
        private final Runnable hold = this::held;

        private void held() {
            if (down == null || dragging || !down.act.startsWith("slot ") || !mode.equals("play"))
                return;
            String s = "key " + down.act.substring(5);
            down = null;
            removeCallbacks(disarm);
            armed = "";
            flash = s;
            postDelayed(disarm, 1000);
            touched.accept(s);
            invalidate();
        }

        private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
        private final TextPaint t = new TextPaint(Paint.ANTI_ALIAS_FLAG);
        private final Typeface bold = Typeface.create("sans-serif-condensed", Typeface.BOLD);
        private final Typeface plain = Typeface.create("sans-serif", Typeface.NORMAL);
        private float u = 1;                        // a pixel of the 1240 x 1080 this is laid out for
        private final RectF at = new RectF();       // the part of the screen that is free of the system's bars

        private final boolean over;                 // over the game, on a device with one screen

        Face(Context c, Consumer<String> touched, Typed typed, Runnable close, boolean over) {
            super(c);
            this.typed = typed;
            this.over = over;
            setFocusable(false);                    // the controller stays the game's
            this.touched = touched;
            this.close = close;
        }

        // ---- what there is to show

        void picture(byte[] name, int w, int h, int[] pixels) {
            pictures.put(new String(name, LATIN).toLowerCase(), Bitmap.createBitmap(pixels, w, h, Bitmap.Config.ARGB_8888));
            invalidate();
        }

        void state(byte[] text) {
            String[] rows = new String(text, LATIN).split("\n");
            String was = mode;
            List<Item> w = new ArrayList<>(), a = new ArrayList<>(), k = new ArrayList<>();
            List<Goal> g = new ArrayList<>();
            List<String> ch = new ArrayList<>();
            List<Line> l = new ArrayList<>();
            StringBuilder all = new StringBuilder();
            clip = -1;
            say = null;
            for (String row : rows) {
                String[] f = row.split("\t", -1);
                try {
                    switch (f[0]) {
                    case "mode": mode = f[1]; break;
                    case "title": title = f[1]; break;
                    case "typed": say = f[1]; break;
                    case "health": health = num(f[1]); maxHealth = Math.max(1, num(f[2])); break;
                    case "armor": armor = num(f[1]); maxArmor = Math.max(1, num(f[2])); break;
                    case "clip": clip = num(f[1]); rest = num(f[2]); clipIcon = f[3].toLowerCase(); break;
                    case "weapon":
                    case "ammo": {
                        Item i = new Item();
                        i.id = num(f[1]);
                        i.name = f[2].replace("<", "").replace(">", "");
                        i.icon = f[3].toLowerCase();
                        i.on = f[4].equals("1");
                        i.count = num(f[5]);
                        i.gadget = f.length > 6 && f[6].equals("1");
                        (f[0].equals("weapon") ? w : a).add(i);
                        break;
                    }
                    case "key": {
                        Item i = new Item();
                        i.key = num(f[1]);
                        i.id = num(f[2]);
                        i.name = f[3].replace("<", "").replace(">", "");
                        i.icon = f[4].toLowerCase();
                        i.on = f[5].equals("1");
                        i.count = num(f[6]);
                        i.have = f[7].equals("1");
                        k.add(i);
                        break;
                    }
                    case "goal": {
                        Goal o = new Goal();
                        o.done = f[1].equals("1");
                        o.text = f[2];
                        g.add(o);
                        all.append(row).append('\n');
                        break;
                    }
                    case "choice": ch.add(f[1]); break;
                    case "line": {
                        Line n = new Line();
                        n.kind = num(f[1]);
                        n.number = num(f[2]);
                        n.text = f[3];
                        l.add(n);
                        break;
                    }
                    default: break;
                    }
                } catch (RuntimeException e) {
                    // a line that is not as it should be: left out
                }
            }
            weapons = w;
            ammo = a;
            keys = k;
            goals = g;
            choices = ch;
            boolean atEnd = scroll[TALK] >= scrollMax[TALK] - 1;
            boolean more = !l.isEmpty() && (lines.isEmpty() || l.get(l.size() - 1).number != lines.get(lines.size() - 1).number);
            lines = l;
            if (more && atEnd)
                scroll[TALK] = Float.MAX_VALUE;         // (onDraw brings it to the end)
            if (first && !mode.equals("menu")) {        // (what was there before is no news)
                first = false;
                goalsSeen = all.toString();
                linesSeen = l.isEmpty() ? -1 : l.get(l.size() - 1).number;
            }
            goalsNow = all.toString();
            if (!was.equals(mode))
                disarm.run();
            invalidate();
        }
        private String goalsNow = "";

        // Opening and closing. Not with setScaleX: Android notes which part of
        // the game's picture the views cover once, as they are laid out, and
        // what a view grows to later stays behind the game.
        private float grown = 1;
        void grown(float f) {
            grown = f;
            invalidate();
        }

        private static int num(String s) { return Integer.parseInt(s); }

        // ---- drawing

        private void box(Canvas c, RectF r, int color, float round) {
            p.setStyle(Paint.Style.FILL);
            p.setColor(color);
            c.drawRoundRect(r, round * u, round * u, p);
        }

        private static int mix(int a, int b, float f) {
            int o = 0;
            for (int i = 0; i < 32; i += 8)
                o |= Math.round((a >>> i & 255) + ((b >>> i & 255) - (a >>> i & 255)) * f) << i;
            return o;
        }

        private void edge(Canvas c, RectF r, int color, float round, float width) {
            p.setStyle(Paint.Style.STROKE);
            p.setStrokeWidth(width * u);
            p.setColor(color);
            c.drawRoundRect(r, round * u, round * u, p);
            p.setStyle(Paint.Style.FILL);
        }

        /** Something to press: glass, or lit in a color, with a fine edge. */
        private void card(Canvas c, RectF r, int color, float round) {
            boolean glass = color == CELL;
            p.setStyle(Paint.Style.FILL);
            p.setColor(0xff000000);
            p.setShader(new LinearGradient(0, r.top, 0, r.bottom, glass ? 0x24a9c8ff : mix(color, 0xffffffff, .22f),
                                           glass ? 0x0fa9c8ff : mix(color, 0xff000000, .1f), Shader.TileMode.CLAMP));
            c.drawRoundRect(r, round * u, round * u, p);
            p.setShader(null);
            if (!glass)                                 // its light on what is around it
                for (int i = 1; i <= 3; i++) {
                    RectF o = new RectF(r);
                    o.inset(-i * 3 * u, -i * 3 * u);
                    edge(c, o, color & 0xffffff | 0x30000000 / i & 0xff000000, round + i * 3, 3);
                }
            edge(c, r, glass ? 0x2ea9c8ff : 0x70ffffff, round, 2);
        }

        /** What it all lies on: dark glass, the rings of the game's titles in it, and over the game a lit frame. */
        private void ground(Canvas c) {
            float round = over ? 44 * u : 0;
            Path in = new Path();
            in.addRoundRect(at, round, round, Path.Direction.CW);
            c.save();
            c.clipPath(in);
            p.setStyle(Paint.Style.FILL);
            p.setColor(0xff000000);
            p.setShader(new LinearGradient(at.left, at.top, at.right, at.bottom, new int[] { 0xff16284a, 0xff0c1427, 0xff1a1230 }, null,
                                           Shader.TileMode.CLAMP));
            p.setAlpha(over ? 0xe6 : 0xff);
            c.drawRect(at, p);
            p.setShader(null);
            p.setAlpha(255);
            for (int i = 1; i <= 6; i++) {
                p.setStyle(Paint.Style.STROKE);
                p.setStrokeWidth(46 * u);
                p.setColor(i % 2 == 0 ? 0x0affb52e : 0x0a59dcf5);
                c.drawCircle(at.right - 130 * u, at.bottom - 330 * u, i * 92 * u, p);
            }
            c.restore();
            if (over) {
                for (int i = 4; i >= 0; i--) {          // from its glow in to the line itself
                    RectF r = new RectF(at);
                    r.inset(-i * 3 * u, -i * 3 * u);
                    p.setStyle(Paint.Style.STROKE);
                    p.setStrokeWidth((i == 0 ? 4 : 5) * u);
                    p.setColor(0xff000000);
                    p.setShader(new LinearGradient(at.left, at.top, at.right, at.bottom, new int[] { SKY, 0xff3f74d8, 0xffffb02e }, null,
                                                   Shader.TileMode.CLAMP));
                    p.setAlpha(i == 0 ? 255 : 52 / i);
                    c.drawRoundRect(r, round + i * 3 * u, round + i * 3 * u, p);
                }
                p.setShader(null);
                p.setAlpha(255);
            }
            p.setStyle(Paint.Style.FILL);
        }

        private float text(Canvas c, String s, float x, float y, float size, int color, Typeface f, Paint.Align align, float width) {
            t.setTypeface(f);
            t.setTextSize(size * u);
            t.setColor(color);
            t.setTextAlign(align);
            if (width > 0)
                s = TextUtils.ellipsize(s, t, width, TextUtils.TruncateAt.END).toString();
            c.drawText(s, x, y, t);
            return t.measureText(s);
        }

        private final Map<String, StaticLayout> laid = new HashMap<>();

        /** Text of several lines; null for the canvas: only its height. */
        private float block(Canvas c, String s, float x, float y, float width, float size, int color, Typeface f, Layout.Alignment align,
                            int max) {
            t.setTypeface(f);
            t.setTextSize(size * u);
            t.setColor(color);
            t.setTextAlign(Paint.Align.LEFT);
            t.setLetterSpacing(0);
            // (kept: to lay text out is most of the work of drawing this)
            String kept = (int) width + "|" + size * u + "|" + (f == bold) + "|" + align.ordinal() + "|" + max + "|" + s;
            StaticLayout l = laid.get(kept);
            if (l == null) {
                if (laid.size() > 400)
                    laid.clear();
                l = StaticLayout.Builder.obtain(s, 0, s.length(), t, Math.max(1, (int) width)).setAlignment(align)
                    .setMaxLines(max).setEllipsize(TextUtils.TruncateAt.END).setIncludePad(false).build();
                laid.put(kept, l);
            }
            if (c != null) {
                c.save();
                c.translate(x, y);
                l.draw(c);
                c.restore();
            }
            return l.getHeight();
        }

        private void icon(Canvas c, String name, float cx, float cy, float side, int alpha) {
            Bitmap b = pictures.get(name);
            if (b == null)
                return;
            p.setAlpha(255);
            p.setColor(0xff000000);
            p.setAlpha(alpha);
            RectF r = new RectF(cx - side / 2, cy - side / 2, cx + side / 2, cy + side / 2);
            Path round = new Path();
            round.addRoundRect(r, side * .12f, side * .12f, Path.Direction.CW);
            c.save();
            c.clipPath(round);
            c.drawBitmap(b, null, r, p);
            c.restore();
            p.setAlpha(255);
        }

        private boolean pressed(String act) { return down != null && !dragging && down.act.equals(act); }

        private void bar(Canvas c, float x, float y, float w, float h, int now, int most, int color, String label) {
            RectF r = new RectF(x, y, x + w, y + h);
            text(c, label, x + 2 * u, y + h * .5f, 27, GREY, bold, Paint.Align.LEFT, 0);
            text(c, "" + now, x + w - 2 * u, y + h * .56f, 42, WHITE, bold, Paint.Align.RIGHT, 0);
            r.set(x, y + h - 16 * u, x + w, y + h);
            box(c, r, 0x26a9c8ff, 8);
            float part = Math.min(1, now / (float) most);
            if (part > 0) {
                c.save();
                c.clipRect(x, r.top, x + w * part, r.bottom);
                p.setColor(0xff000000);
                p.setShader(new LinearGradient(x, 0, x + w, 0, color, mix(color, 0xffffffff, .45f), Shader.TileMode.CLAMP));
                c.drawRoundRect(r, 8 * u, 8 * u, p);
                p.setShader(null);
                c.restore();
            }
        }

        @Override
        public WindowInsets onApplyWindowInsets(WindowInsets in) {
            if (over)
                return in;                          // it has its place inside the bars
            android.graphics.Insets i = in.getInsets(WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout());
            setPadding(i.left, i.top, i.right, i.bottom);
            invalidate();
            return in;
        }

        @Override
        protected void onDraw(Canvas c) {
            if (!over)
                c.drawColor(NIGHT);
            c.scale(grown, grown, getWidth() / 2f, getHeight() / 2f);
            at.set(getPaddingLeft(), getPaddingTop(), getWidth() - getPaddingRight(), getHeight() - getPaddingBottom());
            u = Math.min(at.width() / 1240, at.height() / 1080);
            if (over)
                at.inset(18 * u, 18 * u);               // the frame's glow
            u = Math.min(at.width() / 1240, at.height() / 1080);
            ground(c);
            spots.clear();
            places.clear();
            float m = 32 * u, head = at.top + 176 * u, foot = at.bottom - 140 * u;
            if (mode.equals("menu")) {                  // the keyboard is there all the same, for a name or an address
                if (tab == KEYS)
                    board(c, new RectF(at.left + m * .4f, at.top + m, at.right - m * .4f, foot - m * .6f));
                else
                    idle(c);
                footer(c, m, foot);
                ring(c);
                return;
            }
            header(c, m, head);
            if (tab == KEYS && choices.isEmpty()) {
                board(c, new RectF(at.left + m * .4f, head + m * .5f, at.right - m * .4f, foot - m * .6f));
                footer(c, m, foot);
                ring(c);
                return;
            }
            float row = choices.isEmpty() ? keys(c, m, head + m * .5f) : 0;
            RectF body = new RectF(at.left + m, head + m + row, at.right - m, foot - m * .6f);
            if (!choices.isEmpty())
                talk(c, body);
            else {
                if (tab == GEAR && ammo.size() > 1)
                    body.bottom -= kinds(c, body);
                list.set(body);
                c.save();
                c.clipRect(at.left, body.top, at.right, body.bottom);
                scrollMax[tab] = Math.max(0, (tab == GEAR ? gear(c, body) : tab == GOALS ? goals(c, body) : messages(c, body)) - body.height());
                c.restore();
                if (scroll[tab] > scrollMax[tab]) {
                    scroll[tab] = scrollMax[tab];
                    invalidate();
                }
                if (scrollMax[tab] > 0) {               // how far down this is
                    float h = body.height(), k = h * h / (h + scrollMax[tab]), y = body.top + (h - k) * scroll[tab] / scrollMax[tab];
                    box(c, new RectF(at.right - 18 * u, y, at.right - 12 * u, y + k), 0x9059dcf5, 3);
                }
            }
            footer(c, m, foot);
            ring(c);
        }

        /** Nothing is being played. */
        private void idle(Canvas c) {
            float x = at.centerX(), y = at.centerY() - 120 * u;
            p.setStyle(Paint.Style.FILL);
            for (int i = 0; i < 5; i++) {
                c.save();
                c.rotate(72 * i, x, y);
                p.setColor(i % 2 == 0 ? ORANGE : 0xffffc94a);
                c.drawOval(x - 62 * u, y - 210 * u, x + 62 * u, y - 30 * u, p);
                c.restore();
            }
            p.setColor(YELLOW);
            c.drawCircle(x, y, 52 * u, p);
            block(c, "Weapons, objectives and messages show up here while you play.", x - 420 * u, y + 270 * u, 840 * u, 42, GREY, plain,
                  Layout.Alignment.ALIGN_CENTER, 3);
        }

        private void header(Canvas c, float m, float bottom) {
            float x = at.left + m, right = at.right - m, half = at.left + at.width() * .56f;
            p.setStyle(Paint.Style.FILL);
            box(c, new RectF(x, at.top + 24 * u, x + 8 * u, at.top + 62 * u), ORANGE, 4);
            if (say != null) {                          // (over the game this hides where it shows there)
                t.setTypeface(bold);
                t.setTextSize(38 * u);
                text(c, TextUtils.ellipsize("Say: " + say + "_", t, right - x - 120 * u, TextUtils.TruncateAt.START).toString(), x + 26 * u,
                     at.top + 57 * u, 38, YELLOW, bold, Paint.Align.LEFT, 0);
            } else {
                t.setLetterSpacing(.08f);
                text(c, title.toUpperCase(), x + 26 * u, at.top + 57 * u, 38, WHITE, bold, Paint.Align.LEFT, right - x - 380 * u);
                t.setLetterSpacing(0);
            }
            p.setColor(0xff000000);
            p.setShader(new LinearGradient(x, 0, right, 0, 0xc059dcf5, 0x0059dcf5, Shader.TileMode.CLAMP));
            c.drawRect(x, at.top + 82 * u, right, at.top + 84 * u, p);
            p.setShader(null);
            boolean sure = armed.equals("close");
            RectF r = new RectF(right - (sure ? 300 : 56) * u, at.top + 15 * u, right, at.top + 71 * u);
            card(c, r, sure ? RED : pressed("close") ? BLUE : CELL, 28);
            if (sure)
                text(c, "Tap again to close", r.centerX(), r.centerY() + 11 * u, 32, WHITE, bold, Paint.Align.CENTER, 0);
            else {
                float k = 11 * u;
                p.setColor(WHITE);
                p.setStrokeWidth(4 * u);
                p.setStrokeCap(Paint.Cap.ROUND);
                c.drawLine(r.centerX() - k, r.centerY() - k, r.centerX() + k, r.centerY() + k, p);
                c.drawLine(r.centerX() - k, r.centerY() + k, r.centerX() + k, r.centerY() - k, p);
                p.setStrokeCap(Paint.Cap.BUTT);
            }
            put(new RectF(sure ? r.left : right - 130 * u, at.top, at.right, at.top + 84 * u), "close", r);
            // health and armour, and the ammunition in hand
            float y = at.top + 100 * u, w = (half - x - m) / 2;
            bar(c, x, y, w, 62 * u, health, maxHealth, health * 4 <= maxHealth ? 0xffff5a3c : RED, "HEALTH");
            bar(c, x + w + m, y, w, 62 * u, armor, maxArmor, ARMOR, "ARMOR");
            y -= 6 * u;
            if (clip >= 0) {
                float e = right;
                e -= text(c, " / " + rest, e, bottom - 18 * u, 52, GREY, bold, Paint.Align.RIGHT, 0);
                e -= text(c, "" + clip, e, bottom - 18 * u, 72, YELLOW, bold, Paint.Align.RIGHT, 0);
                icon(c, clipIcon, e - 56 * u, y + 31 * u, 72 * u, 255);
            }
        }

        /** The weapons on the keys 1 to 9, and the holster; the height they take. */
        private float keys(Canvas c, float m, float top) {
            boolean live = mode.equals("play");
            float gap = 8 * u, h = 138 * u, w = (at.width() - 2 * m - 9 * gap) / 10;
            for (int n = 1; n <= 10; n++) {
                float x = at.left + m + (n - 1) * (w + gap);
                RectF r = new RectF(x, top, x + w, top + h);
                if (n == 10) {
                    card(c, r, pressed("holster") && live ? ORANGE : BLUE, 20);
                    text(c, "HOLSTER", r.centerX(), r.centerY() + 9 * u, 24, live ? WHITE : LINE, bold, Paint.Align.CENTER, 0);
                    if (live)
                        put(r, "holster", r);
                    break;
                }
                Item i = null;
                for (Item k : keys)
                    if (k.key == n)
                        i = k;
                boolean have = i != null && i.have, on = have && i.on, set = flash.equals("key " + n);
                String act = "slot " + n;
                card(c, r, set ? GREEN : on ? ORANGE : pressed(act) && live ? BLUE : CELL, 20);
                int ink = set || on ? INK : have ? WHITE : GREY;
                text(c, "" + n, r.left + 13 * u, r.top + 36 * u, 30, ink, bold, Paint.Align.LEFT, 0);
                if (have) {
                    icon(c, i.icon, r.centerX(), r.bottom - 50 * u, 88 * u, live || on ? 255 : 120);
                    if (i.count >= 0)
                        text(c, "" + i.count, r.right - 12 * u, r.top + 35 * u, 26, set || on ? INK : YELLOW, bold, Paint.Align.RIGHT, 0);
                }
                if (live)
                    put(r, act, r);
            }
            return h + gap;
        }

        private void footer(Canvas c, float m, float top) {
            int n = TABS.length + 2;
            float gap = 12 * u, w = (at.width() - 2 * m - (n - 1) * gap) / n, x = at.left + m, bottom = at.bottom - m * .8f;
            boolean play = mode.equals("play"), load = play || mode.equals("dead");
            for (int i = 0; i < n; i++, x += w + gap) {
                RectF r = new RectF(x, top, x + w, bottom);
                boolean page = i < TABS.length, save = i == TABS.length;
                String act = page ? "tab " + i : save ? "save" : "load", label = page ? TABS[i] : save ? "Quick save" : "Quick load";
                boolean on = page && tab == i && choices.isEmpty(),
                    off = page ? !choices.isEmpty() : save ? !play : !load, sure = armed.equals(act);
                int back = on ? SKY : sure ? RED : flash.equals(act) ? GREEN : CELL;
                if (pressed(act) && !off)
                    back = on ? SKY : BLUE;
                card(c, r, back, 30);
                if (sure)
                    label = "Tap again to load";
                if (flash.equals(act))
                    label = "Saving";
                float h = block(null, label, 0, 0, w - gap, 34, WHITE, bold, Layout.Alignment.ALIGN_CENTER, 2);
                block(c, label, x + gap / 2, r.centerY() - h / 2, w - gap, 34, back == GREEN || back == SKY ? INK : off ? LINE : WHITE, bold,
                      Layout.Alignment.ALIGN_CENTER, 2);
                boolean news = i == GOALS && !goalsNow.equals(goalsSeen) && !goals.isEmpty()
                    || i == TALK && !lines.isEmpty() && lines.get(lines.size() - 1).number > linesSeen;
                if (news && !on) {
                    p.setColor(ORANGE);
                    c.drawCircle(r.right - 24 * u, r.top + 24 * u, 11 * u, p);
                }
                if (!off)
                    put(r, act, r);
            }
            if (choices.isEmpty()) {
                if (tab == GOALS)
                    goalsSeen = goalsNow;
                if (tab == TALK && !lines.isEmpty())
                    linesSeen = lines.get(lines.size() - 1).number;
            }
        }

        private void cell(Canvas c, RectF r, Item i, String act, boolean live, boolean wide) {
            int back = i.on ? ORANGE : pressed(act) && live ? BLUE : CELL, ink = i.on ? INK : live ? WHITE : GREY;
            card(c, r, back, 24);
            String count = i.count < 0 ? "" : "" + i.count;
            if (wide) {                                 // the picture beside the name
                float side = r.height() * .72f;
                icon(c, i.icon, r.left + r.height() / 2, r.centerY(), side, live || i.on ? 255 : 120);
                float n = text(c, count, r.right - 18 * u, r.centerY() + 13 * u, 38, i.on ? INK : YELLOW, bold, Paint.Align.RIGHT, 0);
                float w = r.width() - r.height() - n - 34 * u, h = block(null, i.name, 0, 0, w, 32, ink, bold, Layout.Alignment.ALIGN_NORMAL, 2);
                block(c, i.name, r.left + r.height(), r.centerY() - h / 2, w, 32, ink, bold, Layout.Alignment.ALIGN_NORMAL, 2);
            } else {
                float name = 72 * u, side = Math.min(r.height() - name - 26 * u, 144 * u);
                float n = text(c, count, r.right - 14 * u, r.top + 38 * u, 34, i.on ? INK : YELLOW, bold, Paint.Align.RIGHT, 0);
                float x = Math.min(r.centerX(), count.isEmpty() ? r.right : r.right - n - 24 * u - side / 2);
                icon(c, i.icon, Math.max(x, r.left + 12 * u + side / 2), r.top + 12 * u + side / 2, side, live || i.on ? 255 : 120);
                float w = r.width() - 16 * u, h = block(null, i.name, 0, 0, w, 30, ink, bold, Layout.Alignment.ALIGN_CENTER, 2);
                block(c, i.name, r.left + 8 * u, r.bottom - 10 * u - name / 2 - h / 2, w, 30, ink, bold, Layout.Alignment.ALIGN_CENTER, 2);
            }
        }

        /** The spot of something that scrolls: only where it shows. */
        private void spot(RectF r, String act, RectF body) {
            RectF s = new RectF(r);
            Spot n = new Spot(s, act, r, true);
            places.add(n);
            if (s.intersect(body))
                spots.add(n);
        }

        private void put(RectF r, String act, RectF look) {
            Spot n = new Spot(r, act, look, false);
            places.add(n);
            spots.add(n);
        }

        /** The kinds of ammunition for the weapon in hand, along the bottom; the height they take. */
        private float kinds(Canvas c, RectF body) {
            boolean live = mode.equals("play");
            float gap = 14 * u, h = 118 * u, x = body.left, w = Math.min((body.width() - gap * (ammo.size() - 1)) / ammo.size(), 420 * u);
            for (Item i : ammo) {
                RectF r = new RectF(x, body.bottom - h, x + w, body.bottom);
                cell(c, r, i, "ammo " + i.id, live, true);
                if (live)
                    put(r, "ammo " + i.id, r);
                x += w + gap;
            }
            return h + gap;
        }

        private float gear(Canvas c, RectF body) {
            boolean live = mode.equals("play");
            float gap = 14 * u, y = body.top - scroll[GEAR];
            if (weapons.isEmpty()) {
                block(c, "Nothing carried.", body.left, body.top + 40 * u, body.width(), 42, GREY, plain, Layout.Alignment.ALIGN_CENTER, 1);
                return 0;
            }
            int n = weapons.size(), cols = 4, rows;
            float h;
            for (;; cols++) {
                rows = (n + cols - 1) / cols;
                h = (body.height() - gap * (rows - 1)) / rows;
                if (h >= 186 * u || cols == 6)
                    break;
            }
            h = Math.max(186 * u, Math.min(h, 236 * u));
            float w = (body.width() - gap * (cols - 1)) / cols;
            for (int i = 0; i < n; i++) {
                float x = body.left + i % cols * (w + gap), top = y + i / cols * (h + gap);
                RectF r = new RectF(x, top, x + w, top + h);
                String act = "weapon " + weapons.get(i).id;
                if (RectF.intersects(r, body))
                    cell(c, r, weapons.get(i), act, live, false);
                if (live)
                    spot(r, act, body);
            }
            return rows * (h + gap) - gap;
        }

        private float goals(Canvas c, RectF body) {
            float y = body.top - scroll[GOALS] + 10 * u, y0 = y, side = 52 * u;
            if (goals.isEmpty())
                block(c, "No objectives yet.", body.left, body.top + 40 * u, body.width(), 42, GREY, plain, Layout.Alignment.ALIGN_CENTER, 1);
            for (Goal g : goals) {
                float x = body.left + 8 * u, tx = x + side + 26 * u, w = body.right - tx - 20 * u;
                float h = block(null, g.text, 0, 0, w, 44, WHITE, plain, Layout.Alignment.ALIGN_NORMAL, 9), row = Math.max(h, side);
                p.setStyle(Paint.Style.STROKE);
                p.setStrokeWidth(5 * u);
                p.setColor(g.done ? LINE : ORANGE);
                RectF b = new RectF(x, y + row / 2 - side / 2, x + side, y + row / 2 + side / 2);
                c.drawRoundRect(b, 8 * u, 8 * u, p);
                if (g.done) {
                    p.setColor(GREEN);
                    p.setStrokeWidth(8 * u);
                    p.setStrokeCap(Paint.Cap.ROUND);
                    c.drawLine(b.left + side * .22f, b.top + side * .5f, b.left + side * .43f, b.top + side * .75f, p);
                    c.drawLine(b.left + side * .43f, b.top + side * .75f, b.left + side * .85f, b.top + side * .15f, p);
                    p.setStrokeCap(Paint.Cap.BUTT);
                }
                block(c, g.text, tx, y + row / 2 - h / 2, w, 44, g.done ? GREY : WHITE, plain, Layout.Alignment.ALIGN_NORMAL, 9);
                y += row + 34 * u;
            }
            return y - y0;
        }

        private float messages(Canvas c, RectF body) {
            float x = body.left + 8 * u, w = body.width() - 40 * u, pad = 22 * u, total = 0;
            if (lines.isEmpty()) {
                block(c, "Nothing said or read yet.", body.left, body.top + 40 * u, body.width(), 42, GREY, plain, Layout.Alignment.ALIGN_CENTER, 1);
                return 0;
            }
            float[] h = new float[lines.size()];
            for (int i = 0; i < h.length; i++) {
                boolean note = lines.get(i).kind == NOTE;
                h[i] = block(null, lines.get(i).text, 0, 0, note ? w - 2 * pad : w, 40, WHITE, plain, Layout.Alignment.ALIGN_NORMAL, 20)
                    + (note ? 2 * pad : 0);
                total += h[i] + 24 * u;
            }
            float max = Math.max(0, total - body.height()), y = body.top - Math.min(scroll[TALK], max);
            if (total < body.height())
                y = body.bottom - total;                // the newest at the bottom
            for (int i = 0; i < h.length; i++) {
                Line l = lines.get(i);
                if (y + h[i] > body.top && y < body.bottom) {
                    if (l.kind == NOTE) {
                        box(c, new RectF(x, y, x + w, y + h[i]), PAPER, 6);
                        block(c, l.text, x + pad, y + pad, w - 2 * pad, 40, INK, plain, Layout.Alignment.ALIGN_NORMAL, 20);
                    } else
                        block(c, l.text, x, y, w, 40, l.kind == SPOKEN ? 0xffffff9a : SKY, plain, Layout.Alignment.ALIGN_NORMAL, 20);
                }
                y += h[i] + 24 * u;
            }
            return total;
        }

        /** A conversation waits for an answer. */
        private void talk(Canvas c, RectF body) {
            String said = "";
            for (Line l : lines)
                if (l.kind == SPOKEN)
                    said = l.text;
            float y = body.top + 10 * u;
            if (!said.isEmpty())
                y += block(c, said, body.left + 8 * u, y, body.width() - 16 * u, 42, 0xffffff9a, plain, Layout.Alignment.ALIGN_NORMAL, 5) + 34 * u;
            for (int i = 0; i < choices.size(); i++) {
                float w = body.width() - 60 * u, h = block(null, choices.get(i), 0, 0, w, 44, WHITE, bold, Layout.Alignment.ALIGN_NORMAL, 3);
                RectF r = new RectF(body.left, y, body.right, y + h + 60 * u);
                String act = "choice " + i;
                card(c, r, pressed(act) ? ORANGE : BLUE, 26);
                block(c, choices.get(i), r.left + 30 * u, r.top + 30 * u, w, 44, WHITE, bold, Layout.Alignment.ALIGN_NORMAL, 3);
                put(r, act, r);
                y = r.bottom + 18 * u;
            }
        }

        // ---- the keyboard
        //
        // Keys are pressed and let go as a real keyboard's are, so that they
        // do in the game whatever they are bound to, as long as they are held;
        // what they type goes with them. Shift tapped is for the next key only.

        private static class Key {
            final String low, high;                 // what it types; null: nothing
            final String name;
            final int code;
            final float wide;
            Key(String low, String high, String name, int code, float wide) {
                this.low = low;
                this.high = high;
                this.name = name;
                this.code = code;
                this.wide = wide;
            }
        }
        private static final Key[][] BOARD = {
            join(key("Esc", KeyEvent.KEYCODE_ESCAPE, 1), types("1!2@3#4$5%6^7&8*9(0)", KeyEvent.KEYCODE_1, KeyEvent.KEYCODE_2,
                KeyEvent.KEYCODE_3, KeyEvent.KEYCODE_4, KeyEvent.KEYCODE_5, KeyEvent.KEYCODE_6, KeyEvent.KEYCODE_7, KeyEvent.KEYCODE_8,
                KeyEvent.KEYCODE_9, KeyEvent.KEYCODE_0), types("-_=+", KeyEvent.KEYCODE_MINUS, KeyEvent.KEYCODE_EQUALS),
                key("\u232b", KeyEvent.KEYCODE_DEL, 1)),
            join(key("Tab", KeyEvent.KEYCODE_TAB, 1), letters("qwertyuiop"),
                types("[{]}\\|", KeyEvent.KEYCODE_LEFT_BRACKET, KeyEvent.KEYCODE_RIGHT_BRACKET, KeyEvent.KEYCODE_BACKSLASH)),
            join(key("Caps", KeyEvent.KEYCODE_CAPS_LOCK, 1.25f), letters("asdfghjkl"),
                types(";:'\"", KeyEvent.KEYCODE_SEMICOLON, KeyEvent.KEYCODE_APOSTROPHE), key("Enter", KeyEvent.KEYCODE_ENTER, 1.75f)),
            join(key("Shift", KeyEvent.KEYCODE_SHIFT_LEFT, 1.75f), letters("zxcvbnm"),
                types(",<.>/?", KeyEvent.KEYCODE_COMMA, KeyEvent.KEYCODE_PERIOD, KeyEvent.KEYCODE_SLASH),
                key("\u2191", KeyEvent.KEYCODE_DPAD_UP, 1), key("Shift", KeyEvent.KEYCODE_SHIFT_RIGHT, 1.25f)),
            join(key("Ctrl", KeyEvent.KEYCODE_CTRL_LEFT, 1.25f), key("Alt", KeyEvent.KEYCODE_ALT_LEFT, 1.25f),
                types("`~", KeyEvent.KEYCODE_GRAVE), new Key[] { new Key(" ", " ", "Space", KeyEvent.KEYCODE_SPACE, 7.25f) },
                key("\u2190", KeyEvent.KEYCODE_DPAD_LEFT, 1), key("\u2193", KeyEvent.KEYCODE_DPAD_DOWN, 1),
                key("\u2192", KeyEvent.KEYCODE_DPAD_RIGHT, 1.25f)),
        };
        private static final List<Key> ALL = new ArrayList<>();
        static {
            for (Key[] row : BOARD)
                for (Key k : row)
                    ALL.add(k);
        }
        private static Key[] key(String name, int code, float wide) { return new Key[] { new Key(null, null, name, code, wide) }; }
        private static Key[] types(String pairs, int... codes) {
            Key[] k = new Key[codes.length];
            for (int i = 0; i < k.length; i++)
                k[i] = new Key(pairs.substring(i * 2, i * 2 + 1), pairs.substring(i * 2 + 1, i * 2 + 2), null, codes[i], 1);
            return k;
        }
        private static Key[] letters(String s) {
            Key[] k = new Key[s.length()];
            for (int i = 0; i < k.length; i++)
                k[i] = new Key(s.substring(i, i + 1), s.substring(i, i + 1).toUpperCase(java.util.Locale.ROOT), null,
                               KeyEvent.KEYCODE_A + s.charAt(i) - 'a', 1);
            return k;
        }
        private static Key[] join(Key[]... parts) {
            List<Key> all = new ArrayList<>();
            for (Key[] part : parts)
                for (Key k : part)
                    all.add(k);
            return all.toArray(new Key[0]);
        }

        private static final int SHORTEST = 60;     // milliseconds; the game looks once a frame
        private final Typed typed;
        private final SparseIntArray fingers = new SparseIntArray();    // which key each is on
        private final int[] held = new int[ALL.size()];                 // by how many
        private final long[] since = new long[ALL.size()];
        private final Runnable[] ending = new Runnable[ALL.size()];
        private boolean caps, next, used;           // next: shift was tapped; used: something was typed while it was held
        private int last = -1;                      // the key that repeats

        private static boolean isShift(Key k) { return k.code == KeyEvent.KEYCODE_SHIFT_LEFT || k.code == KeyEvent.KEYCODE_SHIFT_RIGHT; }
        private static boolean isPlain(Key k) {     // one that is held for others, or that repeats nothing
            return k.low == null && k.code != KeyEvent.KEYCODE_DEL && (k.code < KeyEvent.KEYCODE_DPAD_UP || k.code > KeyEvent.KEYCODE_DPAD_RIGHT);
        }

        private boolean shifted() {
            for (int i = 0; i < held.length; i++)
                if (held[i] > 0 && isShift(ALL.get(i)))
                    return true;
            return next;
        }

        private String text(Key k) {
            if (k.low == null)
                return null;
            boolean letter = Character.isLetter(k.low.charAt(0));
            return shifted() != (letter && caps) ? k.high : k.low;
        }

        private void press(int i) {
            Key k = ALL.get(i);
            if (ending[i] != null) {                // pressed again before it was up
                removeCallbacks(ending[i]);
                ending[i].run();
            }
            if (held[i]++ > 0)
                return;
            since[i] = SystemClock.uptimeMillis();
            if (k.code == KeyEvent.KEYCODE_CAPS_LOCK)
                caps = !caps;
            else if (isShift(k)) {
                used = next;                        // (tapped twice: not after all)
                next = false;
            } else
                used = true;
            typed.key(k.code, true, text(k));
            if (k.low != null)
                next = false;
            removeCallbacks(again);
            last = isPlain(k) ? -1 : i;
            if (last >= 0)
                postDelayed(again, 450);
            invalidate();
        }

        private final Runnable again = this::repeat;
        private void repeat() {
            if (last < 0 || held[last] <= 0)
                return;
            typed.key(ALL.get(last).code, true, text(ALL.get(last)));
            postDelayed(again, 45);
        }

        private void release(int i) {
            if (held[i] <= 0)
                return;
            Runnable up = () -> {
                ending[i] = null;
                if (held[i] <= 0 || --held[i] > 0)
                    return;
                Key k = ALL.get(i);
                typed.key(k.code, false, null);
                if (isShift(k) && !used)
                    next = true;
                invalidate();
            };
            if (last == i)
                last = -1;
            long left = SHORTEST - (SystemClock.uptimeMillis() - since[i]);
            if (left <= 0 || held[i] > 1)
                up.run();
            else {
                ending[i] = up;
                postDelayed(up, left);
            }
        }

        /** Nothing stays pressed in the game when this goes away. */
        void releaseAll() {
            removeCallbacks(again);
            last = -1;
            fingers.clear();
            padKey = -1;
            for (int i = 0; i < held.length; i++) {
                if (ending[i] != null)
                    removeCallbacks(ending[i]);
                ending[i] = null;
                if (held[i] > 0)
                    typed.key(ALL.get(i).code, false, null);
                held[i] = 0;
            }
            next = false;
            invalidate();
        }

        @Override
        protected void onDetachedFromWindow() {
            leave();
            super.onDetachedFromWindow();
        }

        private int before = -1;                    // the page that the game's own asking took away

        /** The game has a field to type in, or no longer. */
        void typing(boolean on) {
            if (on && tab != KEYS) {
                before = tab;
                act("tab " + KEYS);
            } else if (!on && before >= 0) {
                if (tab == KEYS)
                    act("tab " + before);
                before = -1;
            }
            invalidate();
        }

        private void board(Canvas c, RectF body) {
            float gap = 7 * u, h = (body.height() + gap) / BOARD.length, one = (body.width() + gap) / 14, y = body.top;
            boolean up = shifted();
            int i = 0;
            for (Key[] row : BOARD) {
                float x = body.left;
                for (Key k : row) {
                    RectF take = new RectF(x, y, x + k.wide * one, y + h), r = new RectF(x, y, take.right - gap, take.bottom - gap);
                    boolean lit = isShift(k) && next || k.code == KeyEvent.KEYCODE_CAPS_LOCK && caps, now = held[i] > 0;
                    card(c, r, now ? BLUE : lit ? SKY : CELL, 16);
                    int ink = lit && !now ? INK : WHITE;
                    if (k.name != null)
                        text(c, k.name, r.centerX(), r.centerY() + (k.name.length() > 1 ? 11 : 17) * u, k.name.length() > 1 ? 30 : 48, ink, bold,
                             Paint.Align.CENTER, 0);
                    else if (Character.isLetter(k.low.charAt(0)))
                        text(c, up != caps ? k.high : k.low, r.centerX(), r.centerY() + 17 * u, 48, ink, bold, Paint.Align.CENTER, 0);
                    else {
                        text(c, up ? k.high : k.low, r.centerX(), r.centerY() + 26 * u, 46, ink, bold, Paint.Align.CENTER, 0);
                        text(c, up ? k.low : k.high, r.right - 12 * u, r.top + 32 * u, 26, GREY, bold, Paint.Align.RIGHT, 0);
                    }
                    put(take, "kb " + i, r);
                    x += k.wide * one;
                    i++;
                }
                y += h;
            }
        }

        // ---- by the d-pad (over the game only: NolfActivity.forPanel)

        private final RectF list = new RectF();     // where the page scrolls
        private String focus = "";
        private boolean steered;                    // the d-pad was last, not a finger: what it is at shows
        private int dirX, dirY, padKey = -1;
        private final Runnable further = new Runnable() {
            @Override public void run() {
                step();
                postDelayed(this, 110);
            }
        };

        void steered(boolean on) {
            steered = on;
            invalidate();
        }

        /** Held that way, until told otherwise. */
        void steer(int x, int y) {
            if (x == dirX && y == dirY)
                return;
            dirX = x;
            dirY = y;
            removeCallbacks(further);
            if (x == 0 && y == 0)
                return;
            if (steered && find(focus, places) != null)
                step();
            else                                    // the first press only shows where it is
                steered(true);
            postDelayed(further, 400);
        }

        /** The A button. */
        void push(boolean on) {
            if (on) {
                Spot s = steered ? find(focus, spots) : null;
                down = null;
                dragging = false;
                if (s == null)
                    steered(true);
                else if (s.act.startsWith("kb "))
                    press(padKey = num(s.act.substring(3)));
                else {
                    down = s;
                    removeCallbacks(hold);
                    if (s.act.startsWith("slot "))
                        postDelayed(hold, 600);
                }
            } else {
                removeCallbacks(hold);
                if (padKey >= 0)
                    release(padKey);
                padKey = -1;
                if (down != null)
                    act(down.act);
                down = null;
            }
            invalidate();
        }

        /** It closes, or a menu hides it. */
        void leave() {
            removeCallbacks(hold);
            removeCallbacks(further);
            dirX = dirY = 0;
            down = null;
            releaseAll();
        }

        private static Spot find(String act, List<Spot> in) {
            for (Spot s : in)
                if (s.act.equals(act))
                    return s;
            return null;
        }

        private static float apart(float a0, float a1, float b0, float b1) { return Math.max(0, Math.max(b0 - a1, a0 - b1)); }

        private void step() {
            Spot from = find(focus, places);
            invalidate();
            if (from == null)
                return;
            // a page of text goes by under the tabs
            if (dirY != 0 && (tab == GOALS || tab == TALK) && from.look.top > list.bottom) {
                float to = Math.max(0, Math.min(scrollMax[tab], scroll[tab] + dirY * 130 * u));
                if (to != scroll[tab]) {
                    scroll[tab] = to;
                    return;
                }
            }
            Spot best = null;
            for (int pass = from.scrolls ? 0 : 1; pass < 2 && best == null; pass++) {
                float least = Float.MAX_VALUE;
                for (Spot s : places) {
                    // the rest of a list first, in sight or not; from outside only what is in sight
                    if (s == from || (pass == 0 ? !s.scrolls : s.scrolls && !spots.contains(s)))
                        continue;
                    RectF a = from.look, b = s.look;
                    float ahead, aside, middle;
                    if (dirY != 0) {
                        ahead = dirY > 0 ? b.top - a.bottom : a.top - b.bottom;
                        aside = apart(a.left, a.right, b.left, b.right);
                        middle = Math.abs(a.centerX() - b.centerX());
                    } else {
                        ahead = dirX > 0 ? b.left - a.right : a.left - b.right;
                        aside = apart(a.top, a.bottom, b.top, b.bottom);
                        middle = Math.abs(a.centerY() - b.centerY());
                        if (aside > 0)
                            continue;
                    }
                    if (ahead < -4 * u)
                        continue;
                    float f = ahead * 4 + aside * 2 + middle;
                    if (f < least) {
                        least = f;
                        best = s;
                    }
                }
            }
            if (best == null)
                return;
            focus = best.act;
            if (best.scrolls) {
                float by = Math.max(0, best.look.bottom - list.bottom) - Math.max(0, list.top - best.look.top);
                scroll[tab] = Math.max(0, Math.min(scrollMax[tab], scroll[tab] + by));
            }
        }

        /** Around what the d-pad is at. */
        private void ring(Canvas c) {
            if (!steered)
                return;
            Spot s = find(focus, spots);
            if (s == null && find(focus, places) == null) {     // it is gone, or this is new: what is in hand, or the page
                for (Item i : weapons)
                    if (i.on && tab == GEAR)
                        focus = "weapon " + i.id;
                if (find(focus, spots) == null)
                    focus = "tab " + tab;
                s = find(focus, spots);
            }
            if (s == null)
                return;
            RectF r = new RectF(s.look);
            float round = s.act.equals("close") ? r.height() / 2 / u : s.act.startsWith("kb ") ? 16 : s.act.startsWith("tab ") ? 30 : 22;
            r.inset(-4 * u, -4 * u);
            edge(c, r, 0x5059dcf5, round + 6, 14);
            edge(c, r, WHITE, round + 4, 5);
        }

        // ---- touching

        @Override
        public boolean onTouchEvent(MotionEvent e) {
            if (!isEnabled())                       // closed, and on its way out
                return false;
            int what = e.getActionMasked(), finger = e.getActionIndex(), id = e.getPointerId(finger);
            steered = false;
            switch (what) {                         // the keyboard's keys: as many fingers as there are
            case MotionEvent.ACTION_DOWN:
            case MotionEvent.ACTION_POINTER_DOWN:
                for (Spot s : spots)
                    if (s.act.startsWith("kb ") && s.r.contains(e.getX(finger), e.getY(finger))) {
                        if (what == MotionEvent.ACTION_DOWN)
                            down = null;
                        int k = num(s.act.substring(3));
                        fingers.put(id, k);
                        performHapticFeedback(HapticFeedbackConstants.KEYBOARD_TAP);
                        press(k);
                        return true;
                    }
                break;
            case MotionEvent.ACTION_UP:
            case MotionEvent.ACTION_POINTER_UP:
                boolean mine = fingers.indexOfKey(id) >= 0;
                for (int i = fingers.size() - 1; i >= 0; i--)
                    if (what == MotionEvent.ACTION_UP || fingers.keyAt(i) == id) {      // (the last one up: none is left)
                        int k = fingers.valueAt(i);
                        fingers.removeAt(i);
                        release(k);
                    }
                if (mine)
                    return true;
                if (what == MotionEvent.ACTION_POINTER_UP && down != null && id == downId) {
                    if (down.r.contains(e.getX(finger), e.getY(finger)))
                        act(down.act);
                    down = null;
                    invalidate();
                }
                break;
            case MotionEvent.ACTION_CANCEL:
                releaseAll();
                break;
            default:
                break;
            }
            switch (what) {
            case MotionEvent.ACTION_DOWN:
                down = null;
                downId = id;
                for (Spot s : spots)
                    if (s.r.contains(e.getX(), e.getY()))
                        down = s;
                downY = lastY = e.getY();
                dragging = false;
                removeCallbacks(hold);
                if (down != null && down.act.startsWith("slot "))
                    postDelayed(hold, 600);
                invalidate();
                return true;
            case MotionEvent.ACTION_MOVE:
                if (!dragging && Math.abs(e.getY() - downY) > ViewConfiguration.get(getContext()).getScaledTouchSlop() && choices.isEmpty()
                    && scrollMax[tab] > 0 && downY < at.bottom - 140 * u)
                    dragging = true;
                if (dragging) {
                    scroll[tab] = Math.max(0, Math.min(scrollMax[tab], scroll[tab] + lastY - e.getY()));
                    invalidate();
                }
                lastY = e.getY();
                return true;
            case MotionEvent.ACTION_UP:
                removeCallbacks(hold);
                if (down != null && !dragging && down.r.contains(e.getX(), e.getY()))
                    act(down.act);
                down = null;
                invalidate();
                return true;
            case MotionEvent.ACTION_CANCEL:
                removeCallbacks(hold);
                down = null;
                invalidate();
                return true;
            default:
                return true;
            }
        }

        private void act(String s) {
            boolean sure = armed.equals(s);
            removeCallbacks(disarm);
            armed = flash = "";
            if (s.startsWith("tab ")) {
                releaseAll();
                tab = s.charAt(4) - '0';
                return;
            }
            if ((s.equals("load") || s.equals("close") && !over) && !sure) {     // these lose something: twice
                armed = s;
                postDelayed(disarm, 3000);
                return;
            }
            if (s.equals("close")) {
                close.run();
                return;
            }
            if (s.startsWith("slot ")) {
                for (Item i : keys)
                    if (i.have && s.equals("slot " + i.key))
                        touched.accept("weapon " + i.id);
                return;
            }
            if (s.equals("save")) {
                flash = s;
                postDelayed(disarm, 1200);
            }
            touched.accept(s);
        }
    }

    /** On a device with one screen: opens the panel over the game, and closes it. */
    static class Tab extends View {
        private static final float SHUT = .3f;      // seen through: 70 parts of 100
        private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        private boolean open;

        Tab(Context c, Runnable tapped) {
            super(c);
            setFocusable(false);
            setAlpha(SHUT);
            setOnTouchListener((v, e) -> {
                if (e.getActionMasked() == MotionEvent.ACTION_DOWN)
                    tapped.run();
                return true;
            });
        }

        void open(boolean open) {
            this.open = open;
            animate().alpha(open ? .9f : SHUT).setDuration(160);
            invalidate();
        }

        @Override
        protected void onDraw(Canvas c) {
            float w = getWidth(), h = getHeight(), x = w * .54f, y = h / 2, r = Math.min(w, h) * .4f, s = r * .36f;
            p.setStyle(Paint.Style.FILL);
            p.setColor(open ? 0xff16284a : 0xff0c1427);
            c.drawCircle(x, y, r, p);
            p.setStyle(Paint.Style.STROKE);
            p.setStrokeWidth(r * .09f);
            p.setColor(0xff000000);
            p.setShader(new LinearGradient(x - r, y - r, x + r, y + r, 0xff59dcf5, 0xffffb02e, Shader.TileMode.CLAMP));
            c.drawCircle(x, y, r, p);
            p.setShader(null);
            p.setColor(0xffffffff);
            p.setStrokeWidth(r * .13f);
            p.setStrokeCap(Paint.Cap.ROUND);
            if (open) {
                c.drawLine(x - s, y - s, x + s, y + s, p);
                c.drawLine(x - s, y + s, x + s, y - s, p);
            } else
                for (int i = -1; i <= 1; i++)
                    c.drawLine(x - s, y + i * s * .85f, x + (i == 1 ? s * .2f : s), y + i * s * .85f, p);
        }
    }
}
