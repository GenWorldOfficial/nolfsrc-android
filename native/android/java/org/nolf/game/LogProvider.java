package org.nolf.game;

import android.content.ContentProvider;
import android.content.ContentValues;
import android.content.Context;
import android.content.Intent;
import android.database.Cursor;
import android.database.MatrixCursor;
import android.net.Uri;
import android.os.ParcelFileDescriptor;
import android.provider.OpenableColumns;
import java.io.File;
import java.io.FileNotFoundException;
import java.util.ArrayList;

/** Gives the game's logs, and nothing else, to the app the player sends them with. */
public class LogProvider extends ContentProvider {
    private static final String[] NAMES = { "nolf.log", "nolf-previous.log" };

    private static File file(Context c, String name) {
        String dir = c.getSharedPreferences("nolf", Context.MODE_PRIVATE).getString("dir", null);
        for (String n : NAMES)
            if (dir != null && n.equals(name) && new File(dir, n).length() > 0)
                return new File(dir, n);
        return null;
    }

    /** What sends the logs there are, or null. */
    static Intent send(Context c) {
        ArrayList<Uri> uris = new ArrayList<>();
        for (String n : NAMES)
            if (file(c, n) != null)
                uris.add(Uri.parse("content://" + c.getPackageName() + ".log/" + n));
        if (uris.isEmpty())
            return null;
        Intent i = new Intent(Intent.ACTION_SEND_MULTIPLE).setType("text/plain")
            .putParcelableArrayListExtra(Intent.EXTRA_STREAM, uris).addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
        return Intent.createChooser(i, "Send NOLF's log");
    }

    @Override
    public boolean onCreate() { return true; }

    @Override
    public String getType(Uri uri) { return "text/plain"; }

    @Override
    public ParcelFileDescriptor openFile(Uri uri, String mode) throws FileNotFoundException {
        File f = file(getContext(), uri.getLastPathSegment());
        if (f == null || !mode.equals("r"))
            throw new FileNotFoundException(uri.toString());
        return ParcelFileDescriptor.open(f, ParcelFileDescriptor.MODE_READ_ONLY);
    }

    @Override
    public Cursor query(Uri uri, String[] columns, String where, String[] args, String order) {
        if (columns == null)
            columns = new String[] { OpenableColumns.DISPLAY_NAME, OpenableColumns.SIZE };
        MatrixCursor c = new MatrixCursor(columns, 1);
        File f = file(getContext(), uri.getLastPathSegment());
        if (f == null)
            return c;
        Object[] row = new Object[columns.length];
        for (int i = 0; i < row.length; i++)
            row[i] = columns[i].equals(OpenableColumns.DISPLAY_NAME) ? f.getName()
                : columns[i].equals(OpenableColumns.SIZE) ? (Object) f.length() : null;
        c.addRow(row);
        return c;
    }

    @Override
    public Uri insert(Uri uri, ContentValues v) { return null; }

    @Override
    public int update(Uri uri, ContentValues v, String where, String[] args) { return 0; }

    @Override
    public int delete(Uri uri, String where, String[] args) { return 0; }
}
