package io.github.marekdovjak.su27flankerreborn;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.ContentResolver;
import android.content.DialogInterface;
import android.content.Intent;
import android.database.Cursor;
import android.net.Uri;
import android.os.Environment;
import android.provider.DocumentsContract;
import android.provider.DocumentsContract.Document;
import android.view.WindowManager;
import android.widget.ProgressBar;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

/**
 * A folder the player shows in the system's own window, copied into the application's (platform.md "The dialogs"):
 * a program on Android may not read another's folder by its path. The native side starts it and asks for its state.
 * The copy grows in a folder of its own beside its place (the cache's files count apart: none can be moved from there)
 * and takes that place only when it is whole, so half a copy is never found.
 */
final class FolderCopy {
    static final int REQUEST = 0x5247;
    static final int RUNS = 0, DONE = 1, CANCELLED = 2, FAILED = 3;

    private static final String COPYING = "Copying"; // where the copy grows, in the application's folder
    private static final long SPARE = 32L << 20; // what is left free on the device
    private static final int DEEPEST = 2;        // how far below the folder shown the wanted one may lie
    private static final int MOST_FOLDERS = 400; // looked into for it: a whole storage shown by mistake

    private final Activity activity;
    private final String title;
    private final File to;
    private final String[] needed;
    private volatile int state = RUNS;
    private volatile String error = "";
    private volatile boolean stop;
    private AlertDialog window;
    private ProgressBar bar;

    /** What could not be done, in words for the player. */
    private static final class Trouble extends Exception {
        Trouble(String text) {
            super(text);
        }
    }

    private static final class Entry {
        final String id, name;
        final boolean folder;
        final long size;

        Entry(String id, String name, boolean folder, long size) {
            this.id = id;
            this.name = name;
            this.folder = folder;
            this.size = size;
        }
    }

    FolderCopy(Activity activity, String title, String to, String[] needed) {
        this.activity = activity;
        this.title = title;
        this.to = new File(to);
        this.needed = needed;
    }

    int state() {
        return state;
    }

    String error() {
        return error;
    }

    /** The system's window for a folder, open in Download, where a copy from a computer or the net mostly is. */
    void ask() {
        final Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);
        intent.putExtra(DocumentsContract.EXTRA_INITIAL_URI, DocumentsContract.buildDocumentUri(
                "com.android.externalstorage.documents", "primary:" + Environment.DIRECTORY_DOWNLOADS));
        try {
            activity.startActivityForResult(intent, REQUEST);
        } catch (RuntimeException e) {
            end(FAILED, "This device has no window to choose a folder in.");
        }
    }

    void answered(int result, Intent data) {
        final Uri tree = result == Activity.RESULT_OK && data != null ? data.getData() : null;
        if (tree == null) {
            end(CANCELLED, "");
            return;
        }
        bar = new ProgressBar(activity, null, android.R.attr.progressBarStyleHorizontal);
        bar.setIndeterminate(true);
        bar.setMax(1000);
        final int edge = Math.round(24 * activity.getResources().getDisplayMetrics().density);
        bar.setPadding(edge, edge, edge, 0);
        window = new AlertDialog.Builder(activity).setTitle(title).setMessage("Looking into the folder...").setView(bar)
                .setCancelable(false).setNegativeButton("Cancel", new DialogInterface.OnClickListener() {
                    @Override
                    public void onClick(DialogInterface dialog, int which) {
                        stop = true;
                    }
                }).create();
        window.show();
        window.getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        new Thread("FolderCopy") {
            @Override
            public void run() {
                work(tree);
            }
        }.start();
    }

    private void work(Uri tree) {
        final File copies = new File(to.getParentFile(), COPYING);
        final File part = new File(copies, to.getName());
        int ended = FAILED;
        String text = "";
        try {
            copy(tree, part);
            ended = stop ? CANCELLED : DONE;
        } catch (Trouble e) {
            text = e.getMessage();
        } catch (RuntimeException e) { // a storage taken out, a permission taken back
            text = "The folder cannot be read (" + e.getMessage() + ").";
        }
        delete(copies);
        final int answer = ended;
        final String reason = text;
        activity.runOnUiThread(new Runnable() {
            @Override
            public void run() {
                if (!activity.isDestroyed()) {
                    window.dismiss();
                }
                end(answer, reason);
            }
        });
    }

    private void copy(Uri tree, File part) throws Trouble {
        final Entry root = new Entry(DocumentsContract.getTreeDocumentId(tree), "", true, 0);
        final Entry folder = find(tree, root);
        if (folder == null) {
            if (stop) {
                return;
            }
            throw new Trouble("That folder does not hold " + String.join(" and ", needed) + ".");
        }
        final List<Entry> files = new ArrayList<>();
        final List<String> paths = new ArrayList<>();
        list(tree, folder, "", files, paths);
        long all = 0;
        for (Entry file : files) {
            all += file.size;
        }
        delete(part);
        final long free = to.getParentFile().getUsableSpace();
        if (free < all + SPARE) {
            throw new Trouble("The folder has " + megabytes(all) + " MB and this device only " + megabytes(free)
                    + " MB free. Please free " + megabytes(all + SPARE - free) + " MB more and try again.");
        }
        long done = 0;
        for (int i = 0; i < files.size() && !stop; ++i) {
            done = copyFile(tree, files.get(i), new File(part, paths.get(i)), done, all);
        }
        if (stop) {
            return;
        }
        delete(to);
        if (!part.renameTo(to)) {
            throw new Trouble("The copy cannot be put into " + to + ".");
        }
    }

    /** The folder that holds every needed file: the one shown, or one a little below it. */
    private Entry find(Uri tree, Entry root) {
        List<Entry> level = new ArrayList<>();
        level.add(root);
        int seen = 0;
        for (int depth = 0; depth <= DEEPEST; ++depth) {
            final List<Entry> below = new ArrayList<>();
            for (Entry folder : level) {
                if (stop || ++seen > MOST_FOLDERS) {
                    return null;
                }
                int found = 0;
                for (Entry entry : children(tree, folder.id)) {
                    if (entry.folder) {
                        below.add(entry);
                        continue;
                    }
                    for (String name : needed) {
                        found += name.equalsIgnoreCase(entry.name) ? 1 : 0;
                    }
                }
                if (found >= needed.length) {
                    return folder;
                }
            }
            level = below;
        }
        return null;
    }

    private void list(Uri tree, Entry folder, String path, List<Entry> files, List<String> paths) {
        for (Entry entry : children(tree, folder.id)) {
            if (stop) {
                return;
            }
            if (entry.folder) {
                list(tree, entry, path + entry.name + "/", files, paths);
            } else {
                files.add(entry);
                paths.add(path + entry.name);
            }
        }
    }

    private List<Entry> children(Uri tree, String id) {
        final List<Entry> entries = new ArrayList<>();
        final String[] columns = {Document.COLUMN_DOCUMENT_ID, Document.COLUMN_DISPLAY_NAME, Document.COLUMN_MIME_TYPE,
            Document.COLUMN_SIZE};
        try (Cursor cursor = activity.getContentResolver().query(
                DocumentsContract.buildChildDocumentsUriUsingTree(tree, id), columns, null, null, null)) {
            while (cursor != null && cursor.moveToNext()) {
                final String name = cursor.getString(1);
                // A name from another program: never one that leads out of the copy.
                if (name == null || name.isEmpty() || name.contains("/") || name.equals(".") || name.equals("..")) {
                    continue;
                }
                entries.add(new Entry(cursor.getString(0), name, Document.MIME_TYPE_DIR.equals(cursor.getString(2)),
                        cursor.isNull(3) ? 0 : cursor.getLong(3)));
            }
        }
        return entries;
    }

    private long copyFile(Uri tree, Entry file, File target, long done, long all) throws Trouble {
        final ContentResolver resolver = activity.getContentResolver();
        final byte[] bytes = new byte[256 << 10];
        final File folder = target.getParentFile();
        if (!folder.isDirectory() && !folder.mkdirs()) {
            throw new Trouble("The folder " + folder.getName() + " cannot be made on this device.");
        }
        try (InputStream in = resolver.openInputStream(DocumentsContract.buildDocumentUriUsingTree(tree, file.id));
                FileOutputStream out = new FileOutputStream(target)) {
            for (int read; !stop && (read = in.read(bytes)) >= 0; done += read) {
                out.write(bytes, 0, read);
                show(done, all);
            }
        } catch (IOException | RuntimeException e) {
            final boolean full = to.getParentFile().getUsableSpace() < bytes.length;
            throw new Trouble(full ? "This device has no more room: " + file.name + " could not be copied."
                                   : file.name + " cannot be copied (" + e.getMessage() + ").");
        }
        return done;
    }

    private long shown;

    private void show(final long done, final long all) {
        final long now = System.nanoTime();
        if (now - shown < 100_000_000L) {
            return;
        }
        shown = now;
        final String text = String.format(Locale.ROOT, "%d of %d MB", megabytes(done), megabytes(all));
        activity.runOnUiThread(new Runnable() {
            @Override
            public void run() {
                bar.setIndeterminate(false);
                bar.setProgress((int) (1000 * done / Math.max(1, all)));
                window.setMessage(text);
            }
        });
    }

    private void end(int answer, String reason) {
        error = reason;
        state = answer;
    }

    private static long megabytes(long bytes) {
        return (bytes + (1 << 20) - 1) >> 20;
    }

    /** What a copy left in the application's folder when its process was ended; no copy may run. */
    static void removeHalf(File folder) {
        if (folder != null) {
            delete(new File(folder, COPYING));
        }
    }

    /** A folder of the application's own with all in it; nothing when it is not there. */
    private static void delete(File file) {
        final File[] inside = file.listFiles();
        for (int i = 0; inside != null && i < inside.length; ++i) {
            delete(inside[i]);
        }
        file.delete();
    }
}
