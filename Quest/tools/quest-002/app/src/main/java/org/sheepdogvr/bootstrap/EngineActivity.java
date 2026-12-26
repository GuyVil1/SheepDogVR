package org.sheepdogvr.bootstrap;

import android.util.Log;
import android.content.Intent;
import java.io.File;
import android.widget.Toast;
import org.libsdl.app.SDLActivity;

public class EngineActivity extends SDLActivity {
    public static final class Resume extends EngineActivity {}
    private static final int RESTART = 0x4D52; // vr_restart_protocol.h
    private MenuCanvas menuCanvas;
    public int renderVrCard(java.nio.ByteBuffer output, java.nio.ByteBuffer lines,
                            int page, int count, int stride, int width, int height) {
        if (menuCanvas==null) menuCanvas=new MenuCanvas();
        return menuCanvas.draw(output,lines,page,count,stride,width,height);
    }

    private volatile boolean nativeReturned;
    private String TAG = "SDW-Q002";

    @Override protected String[] getLibraries() {
        return new String[] {"c++_shared", "SDL3", "main"};
    }

    protected boolean isQuestXR() {
        return BuildConfig.QUEST_XR;
    }

    @Override protected String[] getArguments() {
        if (!isQuestXR()) return super.getArguments();
        if (BuildConfig.GAMEPLAY && !getIntent().getBooleanExtra("panel", false)) {
            String id = getIntent().getStringExtra("testProfile");
            String mode = getIntent().getStringExtra("testMode");
            // Only a private marker created by the local ADB harness enables tests.
            if (id != null && id.matches("[0-9a-f]{32}") && mode != null &&
                    mode.matches("[a-z0-9-]{1,48}") &&
                    new File(getFilesDir(), "q006-tests/" + id + "/" + mode).isFile()) {
                return new String[]{"--vr", "--test-profile", id, mode};
            }
        }
        if (BuildConfig.STEREO && !getIntent().getBooleanExtra("panel", false))
            return getIntent().getBooleanExtra("capture", false)
                ? new String[]{"--vr", "--capture-eyes"} : new String[]{"--vr"};
        return new String[]{getIntent().getBooleanExtra("bootstrap", false) ? "--xr-bootstrap" : "--xr-panel"};
    }

    @Override public void loadLibraries() {
        boolean original = "org.sheepdogvr.original".equals(getPackageName());
        if (original) TAG = "SDW-Q003";
        boolean xr = isQuestXR();
        if (xr) TAG = "SDW-Q004";
        if (BuildConfig.STEREO) TAG = "SDW-Q005";
        if (BuildConfig.GAMEPLAY) TAG = "SDW-Q006";
        String run = getIntent().getStringExtra(BuildConfig.GAMEPLAY ? "q006run" : BuildConfig.STEREO ? "q005run" : xr ? "q004run" : original ? "q003run" : "q002run");
        Log.i(TAG, "Activity start run=" +
                (run != null && run.matches("[0-9a-f]{32}") ? run : "manual"));
        try {
            super.loadLibraries();
            Log.i(TAG, "Libraries loaded");
        } catch (LinkageError | RuntimeException e) {
            Log.e(TAG, "Library load failed", e);
            throw e;
        }
    }

    // SDL starts this thread and finishes the activity when it returns.
    @Override protected void main() {
        Log.i(TAG, "Dispatch SDL_main");
        int status = nativeRunMain(getMainSharedObject(), getMainFunction(), getArguments());
        Log.i(TAG, "Native return=" + status);
        nativeReturned = true;
        if (BuildConfig.GAMEPLAY && status == RESTART) {
            // SDL finishes this activity after main returns. Queue the successor first.
            Intent next = new Intent(this, this instanceof Resume ? EngineActivity.class : Resume.class);
            next.setAction(Intent.ACTION_MAIN).addCategory("com.oculus.intent.category.VR");
            for (String key : new String[]{"q006run", "testProfile", "testMode"})
                next.putExtra(key, getIntent().getStringExtra(key));
            Log.i(TAG, "RC6 restart requested");
            startActivity(next);
            return;
        }
        if (status != 0) {
            String message = status == 2
                ? "SheepDogVR : données originales absentes ou invalides (GREET_txt.BSM). Arrêt."
                : "SheepDogVR : arrêt du moteur. Consulter " + TAG;
            runOnUiThread(() -> Toast.makeText(getApplicationContext(), message, Toast.LENGTH_LONG).show());
        }
    }

    @Override protected void onDestroy() {
        super.onDestroy();
        Log.i(TAG, "Activity destroyed");
        // Fresh process on every completed SDL session, including a manual relaunch.
        if (BuildConfig.GAMEPLAY && isFinishing() && nativeReturned)
            android.os.Process.killProcess(android.os.Process.myPid());
    }
}
