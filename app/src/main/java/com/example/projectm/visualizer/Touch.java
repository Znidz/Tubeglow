package com.example.projectm.visualizer;

import android.content.Context;
import android.content.pm.PackageManager;

/** Whether fingers can reach this screen. The TV app is also installed on phones and tablets. */
final class Touch {
    private Touch() { }

    static boolean on(Context context) {
        return BuildConfig.TOUCHSCREEN
                || context.getPackageManager().hasSystemFeature(PackageManager.FEATURE_TOUCHSCREEN);
    }
}
