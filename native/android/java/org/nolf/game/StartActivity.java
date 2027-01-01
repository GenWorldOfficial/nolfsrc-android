package org.nolf.game;

import android.app.Activity;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.ApplicationInfo;
import android.graphics.Color;
import android.net.Uri;
import android.os.Bundle;
import android.os.Environment;
import android.provider.DocumentsContract;
import android.provider.Settings;
import android.view.Gravity;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import java.io.File;
import java.util.ArrayList;
import java.util.List;

/**
 * Finds the game's folder, which the player copies to the device, and starts
 * the game. Shows itself only when something is missing.
 */
public class StartActivity extends Activity {
    private static final int PICK = 1;
    private boolean started;
    private Updater updater;            // M-P1-43
    private boolean asked, asking;
    private TextView words;

    @Override
    protected void onResume() {
        super.onResume();
        if (asking)
            updater.back();
        else
            look();
    }

    private SharedPreferences prefs() {
        return getSharedPreferences("nolf", MODE_PRIVATE);
    }

    /** The folder has the game's main archive, in any case, all of it. */
    static boolean isGame(File dir) {
        File[] files = dir.listFiles();
        if (files == null)
            return false;
        for (File f : files)
            if (f.getName().equalsIgnoreCase("nolf.rez") && f.length() > 100000000L)
                return true;
        return false;
    }

    private File find() {
        String saved = prefs().getString("dir", null);
        if (saved != null && isGame(new File(saved)))
            return new File(saved);
        List<File> roots = new ArrayList<>();
        roots.add(Environment.getExternalStorageDirectory());
        for (File f : getExternalFilesDirs(null))
            if (f != null) {
                roots.add(f);
                int n = f.getPath().indexOf("/Android/");
                if (n > 0)
                    roots.add(new File(f.getPath().substring(0, n)));
            }
        for (File r : roots)
            for (String sub : new String[] { "", "Download", "Games", "ROMs", "Roms" }) {
                File d = sub.isEmpty() ? r : new File(r, sub);
                File[] kids = d.listFiles();
                if (kids == null)
                    continue;
                for (File k : kids)
                    if (k.isDirectory() && k.getName().toLowerCase().contains("nolf") && isGame(k))
                        return k;
            }
        return null;
    }

    /** The headset's app (../quest/AndroidManifest.xml). */
    private boolean isVr() { return getPackageName().equals("org.nolf.vr"); }

    /** What is in the app's own folder needs no permission. */
    private File own() {
        File d = getExternalFilesDir(null);
        File[] kids = d == null ? null : d.listFiles();
        if (kids != null)
            for (File k : kids)
                if (k.isDirectory() && isGame(k))
                    return k;
        return d != null && isGame(d) ? d : null;
    }

    private void look() {
        File mine = isVr() ? own() : null;
        if (mine != null) {
            start(mine);
            return;
        }
        if (!Environment.isExternalStorageManager()) {
            show((isVr() ? "The game's files are not here yet.\n\nConnect the headset to your PC and copy your NOLF folder (the one "
                    + "with NOLF.REZ in it) into Android/data/org.nolf.vr/files on the headset. Then start this again.\n\n"
                    + "Is it at the top of the headset's storage instead? Then one permission is needed. "
                    : "One permission is needed to read the game's files.\n\n")
                 + "On the next screen, turn on access for No One Lives Forever, then come back.",
                 "Open settings", () -> {
                     try {
                         startActivity(new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION,
                                                  Uri.parse("package:" + getPackageName())));
                     } catch (Exception e) {
                         startActivity(new Intent(Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION));
                     }
                 }, null, null);
            return;
        }
        File dir = find();
        if (dir == null) {
            show("The game's files were not found.\n\n"
                 + "Copy your NOLF folder from the PC (the one with NOLF.REZ in it) to this "
                 + (isVr() ? "headset, into Android/data/org.nolf.vr/files, or" : "device's storage or SD card, so that it is a folder named NOLF")
                 + " at the top. Then press Look again, or show where it is.",
                 "Look again", this::look, "Choose the folder",
                 () -> startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE), PICK));
            return;
        }
        start(dir);
    }

    private void start(File dir) {
        if (started || asking)
            return;
        if (!asked && Updater.wanted(dir)) {
            asked = asking = true;
            boolean tests = (getApplicationInfo().flags & ApplicationInfo.FLAG_DEBUGGABLE) != 0;
            updater = new Updater(this, tests ? getIntent().getStringExtra("page") : null);
            updater.look(there -> {
                if (isFinishing())
                    return;
                long off = prefs().getLong("later", 0), now = System.currentTimeMillis();
                if (there && (updater.needed || now < off || now - off > 86400000L || !updater.version.equals(prefs().getString("laterVersion", ""))))
                    offer(dir);
                else
                    go(dir);
            });
            return;
        }
        started = true;
        prefs().edit().putString("dir", dir.getPath()).apply();      // (for LogProvider, too)
        Intent game = new Intent(this, isVr() ? VrActivity.class : NolfActivity.class).putExtra("dir", dir.getPath());
        if (isVr())     // (a task of its own, or it would be a picture in this window)
            game.setAction(Intent.ACTION_MAIN).addCategory("com.oculus.intent.category.VR")
                .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TASK);
        if ((getApplicationInfo().flags & ApplicationInfo.FLAG_DEBUGGABLE) != 0)
            game.putExtra("runtime", getIntent().getStringExtra("runtime")).putExtra("args", getIntent().getStringExtra("args"));  // more for the engine: tests only, any app can send them
        startActivity(game);
        finish();
    }

    private void go(File dir) {
        asking = false;
        start(dir);
    }

    private void offer(File dir) {
        Runnable later = () -> {
            updater.stop();
            prefs().edit().putString("laterVersion", updater.version).putLong("later", System.currentTimeMillis()).apply();
            go(dir);
        };
        show("Version " + updater.version + " is here.\n\n" + (updater.needed ? "You need it to play online.\n" : "") + updater.note,
             "Update now", () -> {
                 show("", "Not now", later, null, null);
                 updater.load((text, failed) -> {
                     if (failed)
                         show(text + "\n\nYou can go on with the version you have.", "Go on", later, "Try again", () -> offer(dir));
                     else
                         words.setText(text);
                 });
             }, "Not now", later);
    }

    @Override
    protected void onDestroy() {
        if (updater != null)
            updater.stop();
        super.onDestroy();
    }

    @Override
    protected void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        if (request != PICK || result != RESULT_OK || data == null || data.getData() == null)
            return;
        // "primary:NOLF" or "1234-ABCD:Games/NOLF"
        String[] id = DocumentsContract.getTreeDocumentId(data.getData()).split(":", 2);
        String root = id[0].equals("primary") ? Environment.getExternalStorageDirectory().getPath() : "/storage/" + id[0];
        File dir = new File(root, id.length > 1 ? id[1] : "");
        if (isGame(dir))
            prefs().edit().putString("dir", dir.getPath()).apply();
        look();
    }

    private void show(String text, String b1, Runnable r1, String b2, Runnable r2) {
        int pad = (int) (24 * getResources().getDisplayMetrics().density);
        LinearLayout box = new LinearLayout(this);
        box.setOrientation(LinearLayout.VERTICAL);
        box.setGravity(Gravity.CENTER);
        box.setPadding(pad * 2, pad, pad * 2, pad);
        box.setBackgroundColor(Color.rgb(20, 40, 110));
        TextView t = new TextView(this);
        words = t;
        t.setText(text);
        t.setTextSize(20);
        t.setTextColor(Color.WHITE);
        t.setGravity(Gravity.CENTER);
        t.setPadding(0, 0, 0, pad);
        box.addView(t);
        add(box, b1, r1).requestFocus();
        if (b2 != null)
            add(box, b2, r2);
        add(box, "Credits and licences", this::credits);
        ScrollView scroll = new ScrollView(this);
        scroll.setFillViewport(true);
        scroll.addView(box);
        setContentView(scroll);
    }

    /** packaging/NOTICE.txt, which build.sh puts in the app. */
    private void credits() {
        String text = "";
        try (java.util.Scanner s = new java.util.Scanner(getAssets().open("NOTICE.txt"), "UTF-8").useDelimiter("\\A")) {
            text = s.hasNext() ? s.next() : "";
        } catch (java.io.IOException e) {
            text = "https://github.com/GenWorldOfficial/nolfsrc-android";
        }
        new android.app.AlertDialog.Builder(this).setTitle("Credits and licences").setMessage(text)
            .setPositiveButton("Close", null).show();
    }

    private Button add(LinearLayout box, String label, Runnable r) {
        Button b = new Button(this);
        b.setText(label);
        b.setTextSize(18);
        b.setOnClickListener(v -> r.run());
        box.addView(b, new LinearLayout.LayoutParams(LinearLayout.LayoutParams.WRAP_CONTENT,
                                                     LinearLayout.LayoutParams.WRAP_CONTENT));
        return b;
    }
}
