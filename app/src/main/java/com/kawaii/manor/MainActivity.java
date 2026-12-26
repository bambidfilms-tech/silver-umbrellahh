package com.kawaii.manor;

import android.Manifest;
import android.app.NativeActivity;
import android.content.pm.PackageManager;

public final class MainActivity extends NativeActivity {
    public void requestMicrophonePermission() {
        runOnUiThread(() -> {
            if (checkSelfPermission(Manifest.permission.RECORD_AUDIO)
                    != PackageManager.PERMISSION_GRANTED) {
                requestPermissions(
                        new String[]{Manifest.permission.RECORD_AUDIO}, 2456);
            }
        });
    }
}
