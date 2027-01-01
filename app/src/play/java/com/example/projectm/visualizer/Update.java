package com.example.projectm.visualizer;

import android.app.Activity;

/** Google Play updates the app and allows no other way, so this does nothing and the menu has no Update row. */
final class Update {
    private Update() { }
    static String says() { return ""; }
    static boolean isBusy() { return false; }
    static void press(Activity activity) { }
}
