package com.starengine.player;

import org.libsdl.app.SDLActivity;

public final class GameActivity extends SDLActivity {
    @Override
    protected String[] getLibraries() {
        return new String[] {"System.Security.Cryptography.Native.Android", "main"};
    }
}
