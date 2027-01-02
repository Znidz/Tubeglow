package com.example.projectm.visualizer;

import android.content.Context;
import android.content.pm.PackageManager;

/** Whether the app is used with fingers. The TV app is also installed on phones and tablets. */
final class Touch {
    private Touch() { }

    static boolean on(Context context) {
        if (BuildConfig.TOUCHSCREEN) return true;
        PackageManager device = context.getPackageManager();
        // Some televisions say that they have a touchscreen. Nobody touches those.
        return device.hasSystemFeature(PackageManager.FEATURE_TOUCHSCREEN)
                && !device.hasSystemFeature(PackageManager.FEATURE_LEANBACK);
    }
}
