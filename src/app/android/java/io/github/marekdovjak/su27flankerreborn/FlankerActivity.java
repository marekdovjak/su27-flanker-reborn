package io.github.marekdovjak.su27flankerreborn;

import android.content.pm.ApplicationInfo;
import android.os.Process;

import org.libsdl.app.SDLActivity;

/** The application's window on Android: SDL's own, which runs the program (libmain.so, SDL linked into it). */
public class FlankerActivity extends SDLActivity {
    @Override
    protected String[] getLibraries() {
        return new String[] { "main" };
    }

    /**
     * The command line, in a package made for tests alone (package.py --debuggable), as any application may start
     * this one: am start ... --esa arguments "--mission,..." (tools/android/app.sh start).
     */
    @Override
    protected String[] getArguments() {
        boolean forTests = (getApplicationInfo().flags & ApplicationInfo.FLAG_DEBUGGABLE) != 0;
        String[] arguments = forTests ? getIntent().getStringArrayExtra("arguments") : null;
        return arguments == null ? new String[0] : arguments;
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
