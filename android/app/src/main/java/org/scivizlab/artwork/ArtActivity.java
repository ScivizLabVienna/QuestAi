package org.scivizlab.artwork;
import android.app.NativeActivity;
import android.content.pm.PackageManager;
import android.os.Bundle;
import java.util.ArrayList;

/** Only asks for sensors included in this artwork. A denial leaves motion available. */
public final class ArtActivity extends NativeActivity {
    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        if (state != null || getPreferences(MODE_PRIVATE).getBoolean("asked", false)) return;
        ArrayList<String> pending=new ArrayList<>();
        if (BuildConfig.MIC) addMissing(pending, "android.permission.RECORD_AUDIO");
        if (BuildConfig.CAMERA) addMissing(pending, "horizonos.permission.HEADSET_CAMERA");
        if (!pending.isEmpty()) {
            getPreferences(MODE_PRIVATE).edit().putBoolean("asked",true).apply();
            requestPermissions(pending.toArray(new String[0]), 23);
        }
    }
    private void addMissing(ArrayList<String> list,String name) {
        if (checkSelfPermission(name)!=PackageManager.PERMISSION_GRANTED) list.add(name);
    }
}
