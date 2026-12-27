package io.github.marekdovjak.su27flankerreborn;

import android.content.ContentProvider;
import android.content.ContentValues;
import android.content.Context;
import android.database.Cursor;
import android.database.MatrixCursor;
import android.net.Uri;
import android.os.ParcelFileDescriptor;
import android.provider.OpenableColumns;

import java.io.File;
import java.io.FileNotFoundException;
import java.util.ArrayList;
import java.util.List;

/**
 * The files the player shared, for the application chosen in the system's window: read only, each under an address of
 * its own that only that application was given. No other file of this one's can be asked for.
 */
public class SharedFiles extends ContentProvider {
    private static final List<File> shared = new ArrayList<File>();

    /** The file's address from now on, until the program ends. */
    static Uri offer(Context context, File file) {
        synchronized (shared) {
            int at = shared.indexOf(file);
            if (at < 0) {
                at = shared.size();
                shared.add(file);
            }
            return new Uri.Builder().scheme("content").authority(context.getPackageName() + ".shared")
                    .appendPath(Integer.toString(at)).appendPath(file.getName()).build();
        }
    }

    private static File find(Uri address) {
        final List<String> parts = address.getPathSegments();
        synchronized (shared) {
            for (int i = 0; parts.size() == 2 && i < shared.size(); ++i) {
                if (parts.get(0).equals(Integer.toString(i)) && parts.get(1).equals(shared.get(i).getName())) {
                    return shared.get(i);
                }
            }
        }
        return null;
    }

    @Override
    public boolean onCreate() {
        return true;
    }

    @Override
    public ParcelFileDescriptor openFile(Uri address, String mode) throws FileNotFoundException {
        final File file = find(address);
        if (file == null || !"r".equals(mode)) {
            throw new FileNotFoundException(address.toString());
        }
        return ParcelFileDescriptor.open(file, ParcelFileDescriptor.MODE_READ_ONLY);
    }

    /** The name and the size, which the other application asks for. */
    @Override
    public Cursor query(Uri address, String[] columns, String where, String[] with, String order) {
        final File file = find(address);
        final String[] asked = columns != null ? columns
                : new String[] { OpenableColumns.DISPLAY_NAME, OpenableColumns.SIZE };
        final MatrixCursor answer = new MatrixCursor(asked);
        if (file != null) {
            final Object[] row = new Object[asked.length];
            for (int i = 0; i < asked.length; ++i) {
                row[i] = OpenableColumns.DISPLAY_NAME.equals(asked[i]) ? file.getName()
                        : OpenableColumns.SIZE.equals(asked[i]) ? (Object) file.length() : null;
            }
            answer.addRow(row);
        }
        return answer;
    }

    @Override
    public String getType(Uri address) {
        return find(address) != null ? "application/octet-stream" : null;
    }

    @Override
    public Uri insert(Uri address, ContentValues values) {
        return null;
    }

    @Override
    public int delete(Uri address, String where, String[] with) {
        return 0;
    }

    @Override
    public int update(Uri address, ContentValues values, String where, String[] with) {
        return 0;
    }
}
