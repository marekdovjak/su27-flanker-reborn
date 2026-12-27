package io.github.marekdovjak.su27flankerreborn;

import android.content.ClipData;
import android.content.Context;
import android.content.Intent;
import android.content.pm.ApplicationInfo;
import android.graphics.Insets;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Process;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowInsets;

import org.libsdl.app.SDLActivity;
import org.libsdl.app.SDLSurface;

import java.io.File;

/** The application's window on Android: SDL's own, which runs the program (libmain.so, SDL linked into it). */
public class FlankerActivity extends SDLActivity {
    private volatile FolderCopy copy;

    /** Before the program runs: a copy of the game the system ended in the middle leaves its files. */
    @Override
    protected void onCreate(Bundle saved) {
        super.onCreate(saved);
        FolderCopy.removeHalf(getExternalFilesDir(null));
        if (Build.VERSION.SDK_INT >= 26 && mLayout != null) {
            // SDL lays an empty field of the system's over the one typed into ("Surface" says why no highlight).
            mLayout.setOnHierarchyChangeListener(new ViewGroup.OnHierarchyChangeListener() {
                @Override
                public void onChildViewAdded(View parent, View child) {
                    child.setDefaultFocusHighlightEnabled(false);
                }

                @Override
                public void onChildViewRemoved(View parent, View child) {
                }
            });
        }
    }

    @Override
    protected String[] getLibraries() {
        return new String[] { "main" };
    }

    /**
     * The edges the program keeps clear: SDL's, but at the top only what is really there (a camera's cut-out, a bar
     * shown). SDL counts the zone a bar is pulled down from too, where a button is tapped as anywhere else, and the
     * controls would be pushed over the HUD for it.
     */
    @Override
    protected SDLSurface createSDLSurface(Context context) {
        return new Surface(context);
    }

    private static final class Surface extends SDLSurface {
        Surface(Context context) {
            super(context);
            // Once a key of a keyboard is pressed, the system draws what has its focus as chosen: a grey plate over
            // the whole picture.
            if (Build.VERSION.SDK_INT >= 26) {
                setDefaultFocusHighlightEnabled(false);
            }
        }

        @Override
        public WindowInsets onApplyWindowInsets(View view, WindowInsets insets) {
            final WindowInsets given = super.onApplyWindowInsets(view, insets);
            if (Build.VERSION.SDK_INT >= 30) {
                final Insets there = insets.getInsets(
                        WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout());
                final Insets sides = Insets.max(there, insets.getInsets(WindowInsets.Type.systemGestures()
                        | WindowInsets.Type.mandatorySystemGestures() | WindowInsets.Type.tappableElement()));
                SDLActivity.onNativeInsetsChanged(sides.left, sides.right, there.top, sides.bottom);
            }
            return given;
        }
    }

    /**
     * The command line, in a package made for tests alone (package.py --debuggable), as any application may start
     * this one: am start ... --esa arguments "--mission,..." (tools/android/app.sh start).
     */
    @Override
    protected String[] getArguments() {
        boolean forTests = (getApplicationInfo().flags & ApplicationInfo.FLAG_DEBUGGABLE) != 0;
        String[] arguments = forTests ? getIntent().getStringArrayExtra("arguments") : null;
        if (arguments == null) {
            return new String[0];
        }
        for (int i = 0; i < arguments.length; ++i) {
            arguments[i] = arguments[i].replace("\\,", ","); // am parts at commas and leaves the escapes in
        }
        return arguments;
    }

    /** Called by the program (src/platform/sdl/AndroidFolder.cpp), from its own thread, as the two below. */
    public void startFolderCopy(String title, String to, String[] needed) {
        final FolderCopy started = new FolderCopy(this, title, to, needed);
        copy = started;
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                started.ask();
            }
        });
    }

    public int folderCopyState() {
        return copy.state();
    }

    public String folderCopyError() {
        return copy.error();
    }

    /**
     * The system's window for giving a file to another application, a device near by or a person. Called by the program
     * (src/platform/sdl/AndroidShare.cpp), from its own thread. Whom the person chooses may read this one file.
     */
    public boolean shareFile(String path, String title) {
        final File file = new File(path);
        if (!file.isFile()) {
            return false;
        }
        final Uri address = SharedFiles.offer(this, file);
        final Intent send = new Intent(Intent.ACTION_SEND);
        send.setType("application/octet-stream");
        send.putExtra(Intent.EXTRA_STREAM, address);
        send.putExtra(Intent.EXTRA_SUBJECT, title);
        send.setClipData(ClipData.newRawUri(file.getName(), address)); // the right to read goes with it
        send.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
        final Intent window = Intent.createChooser(send, title);
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                startActivity(window);
            }
        });
        return true;
    }

    @Override
    protected void onActivityResult(int request, int result, Intent data) {
        if (request == FolderCopy.REQUEST && copy != null) {
            copy.answered(result, data);
        } else {
            super.onActivityResult(request, result, data);
        }
    }

    /**
     * The process ends with its window: the program's own state is made once in a process, so the next start needs a
     * new one. Killed, not left by exit, which would destroy that state under a thread still running.
     */
    @Override
    protected void onDestroy() {
        super.onDestroy();
        Process.killProcess(Process.myPid());
    }
}
