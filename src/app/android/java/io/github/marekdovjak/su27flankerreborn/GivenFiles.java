package io.github.marekdovjak.su27flankerreborn;

import android.content.ClipData;
import android.content.ContentResolver;
import android.content.Context;
import android.content.Intent;
import android.database.Cursor;
import android.net.Uri;
import android.os.Parcelable;
import android.provider.OpenableColumns;

import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.List;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

/**
 * Files another application opens with this one or shares to it (platform.md "A file given by the system"): each read
 * once through the address given, on a thread of its own, and held until the program takes it. No address is kept.
 */
final class GivenFiles {
    // platform::GivenState
    private static final int WHOLE = 0, TOO_LARGE = 2, UNREADABLE = 3, NO_ROOM = 4;

    // As in GivenFiles.cpp and platform::kMostGivenBytes.
    private static final int MOST_BYTES = 16 << 20;
    private static final int MOST_FILES = 64;
    private static final long MOST_OF_ALL = 4L * MOST_BYTES;

    /** One file, as the program takes it: the name, the reason, the bytes, then the state and the count. */
    private static final class Given {
        final Object[] parts;
        final int size;

        Given(String name, String error, byte[] bytes, int state, int count) {
            parts = new Object[] { name.getBytes(StandardCharsets.UTF_8), error.getBytes(StandardCharsets.UTF_8), bytes,
                new int[] { state, count } };
            size = bytes.length;
        }
    }

    private final ExecutorService reader = Executors.newSingleThreadExecutor();
    private final ArrayDeque<Given> ready = new ArrayDeque<>();
    private long held;

    /** What the intent gives, if it gives files; its right to read them is the activity's. */
    void take(Context context, Intent intent) {
        final List<Uri> addresses = addresses(intent, context.getPackageName() + ".shared");
        if (addresses.isEmpty()) {
            return;
        }
        final ContentResolver resolver = context.getContentResolver();
        reader.execute(new Runnable() {
            @Override
            public void run() {
                readAll(resolver, addresses);
            }
        });
    }

    /** The next one, null when there is none. From the program's thread. */
    synchronized Object[] next() {
        final Given given = ready.poll();
        if (given == null) {
            return null;
        }
        held -= given.size;
        return given.parts;
    }

    /** Only what another application's provider gives: never a path, which could name a file of this one's own. */
    private static List<Uri> addresses(Intent intent, String own) {
        final List<Uri> all = new ArrayList<>();
        final String action = intent != null ? intent.getAction() : null;
        try {
            if (Intent.ACTION_VIEW.equals(action)) {
                all.add(intent.getData());
            } else if (Intent.ACTION_SEND.equals(action) || Intent.ACTION_SEND_MULTIPLE.equals(action)) {
                final ClipData clip = intent.getClipData(); // the system puts the stream there too
                for (int i = 0; clip != null && i < clip.getItemCount(); ++i) {
                    all.add(clip.getItemAt(i).getUri());
                }
                if (clip == null && Intent.ACTION_SEND.equals(action)) {
                    final Parcelable one = intent.getParcelableExtra(Intent.EXTRA_STREAM);
                    all.add(one instanceof Uri ? (Uri) one : null);
                }
            }
        } catch (RuntimeException e) { // an extra that is not what it should be
            all.clear();
        }
        final List<Uri> good = new ArrayList<>();
        for (Uri address : all) {
            if (address != null && ContentResolver.SCHEME_CONTENT.equals(address.getScheme())
                    && !own.equals(address.getAuthority())) {
                good.add(address);
            }
        }
        return good;
    }

    /** Given together, they are there together. */
    private void readAll(ContentResolver resolver, List<Uri> addresses) {
        final List<Given> read = new ArrayList<>();
        long size;
        int files;
        synchronized (this) {
            size = held;
            files = ready.size();
        }
        int leftOut = 0;
        for (Uri address : addresses) {
            if (files + read.size() >= MOST_FILES || size + MOST_BYTES > MOST_OF_ALL) {
                ++leftOut;
                continue;
            }
            final Given given = read(resolver, address);
            size += given.size;
            read.add(given);
        }
        if (leftOut != 0) {
            read.add(new Given("", "", new byte[0], NO_ROOM, leftOut));
        }
        synchronized (this) {
            for (Given given : read) {
                ready.add(given);
                held += given.size;
            }
        }
    }

    private static Given read(ContentResolver resolver, Uri address) {
        final String name = name(resolver, address);
        final ByteArrayOutputStream bytes = new ByteArrayOutputStream();
        try (InputStream in = resolver.openInputStream(address)) {
            final byte[] part = new byte[64 << 10];
            for (int count; in != null && (count = in.read(part)) >= 0;) {
                if (bytes.size() + count > MOST_BYTES) {
                    return new Given(name, "", new byte[0], TOO_LARGE, 1);
                }
                bytes.write(part, 0, count);
            }
            return new Given(name, "", bytes.toByteArray(), WHOLE, 1);
        } catch (IOException | RuntimeException | OutOfMemoryError e) { // the right to read it taken back, a card taken out
            return new Given(name, e.getClass().getSimpleName(), new byte[0], UNREADABLE, 1);
        }
    }

    private static String name(ContentResolver resolver, Uri address) {
        final String[] columns = { OpenableColumns.DISPLAY_NAME };
        try (Cursor cursor = resolver.query(address, columns, null, null, null)) {
            if (cursor != null && cursor.moveToFirst() && cursor.getString(0) != null) {
                return cursor.getString(0);
            }
        } catch (RuntimeException e) {
            // Without it the address's last part.
        }
        final String last = address.getLastPathSegment();
        return last != null ? last : "";
    }
}
