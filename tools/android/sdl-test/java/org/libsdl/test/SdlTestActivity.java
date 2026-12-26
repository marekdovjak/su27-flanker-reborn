package org.libsdl.test;

import org.libsdl.app.SDLActivity;

/** One of SDL's own tests as an app: SDL is linked into the test's library, so that one alone is loaded. */
public class SdlTestActivity extends SDLActivity {
    @Override
    protected String[] getLibraries() {
        return new String[] { "main" };
    }

    /** The test's arguments: am start ... --es arguments "--log all". */
    @Override
    protected String[] getArguments() {
        String arguments = getIntent().getStringExtra("arguments");
        return arguments == null || arguments.isEmpty() ? new String[0] : arguments.split(" ");
    }
}
