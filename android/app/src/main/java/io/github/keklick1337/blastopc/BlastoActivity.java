package io.github.keklick1337.blastopc;

import android.content.ActivityNotFoundException;
import android.content.Context;
import android.content.Intent;
import android.content.pm.ApplicationInfo;
import android.database.Cursor;
import android.media.AudioAttributes;
import android.media.AudioFocusRequest;
import android.media.AudioManager;
import android.net.Uri;
import android.os.Bundle;
import android.os.ParcelFileDescriptor;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.provider.OpenableColumns;
import android.system.Os;
import android.util.Log;
import android.view.Display;
import android.view.DisplayCutout;
import android.view.WindowInsets;
import android.view.HapticFeedbackConstants;
import android.view.KeyEvent;
import android.view.View;
import android.view.WindowManager;

import org.libsdl.app.SDL;
import org.libsdl.app.SDLActivity;

import java.io.BufferedInputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

/**
 * The game on SDL's activity. Before the native part starts, the files the APK carries (gamedata/, assets/, the
 * licenses: assets/base.zip, made by tools/android/build.sh) are unpacked into the app's own storage, which stands for
 * the folder of the program: the import, config.cfg, saves, logs and mods live there too. The public static methods
 * that take and give a String are called by src/engine/platform/phone.cpp.
 */
public class BlastoActivity extends SDLActivity {
    private static final String TAG = "BlastoPC";

    /** Audio focus, as phone.h names it: 0 lost for good, 1 lost for a while, 2 held. */
    private static native void nativeSoundFocus(int state);

    /** A line for the game's console, from adb; only a debuggable build passes one on. */
    private static native void nativeConsoleLine(String line);

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        File root = gameRoot(this);
        try {
            unpackProgramFiles(root);
        } catch (IOException e) {
            Log.e(TAG, "cannot unpack the program's files into " + root, e);
        }
        try {
            Os.setenv("BL_ANDROID_ROOT", root.getAbsolutePath(), true);
        } catch (Exception e) {
            Log.e(TAG, "cannot name the program's folder", e);
        }
        super.onCreate(savedInstanceState);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
    }

    private boolean debuggable() {
        return (getApplicationInfo().flags & ApplicationInfo.FLAG_DEBUGGABLE) != 0;
    }

    /**
     * A debuggable build takes the game's command line from the launching intent (tools/android/phone.sh):
     * am start -n <package>/.BlastoActivity --esa args --level,CITY1
     */
    @Override
    protected String[] getArguments() {
        String[] args = debuggable() && getIntent() != null ? getIntent().getStringArrayExtra("args") : null;
        return args != null ? args : new String[0];
    }

    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        String line = intent.getStringExtra("exec");
        if (line != null && debuggable()) {
            nativeConsoleLine(line);
        }
        // As if the player had picked this file: the picker itself cannot be driven by a test.
        if (intent.getStringExtra("pick") != null && debuggable()) {
            onActivityResult(REQUEST_DOCUMENT, RESULT_OK,
                    new Intent().setData(Uri.fromFile(new File(intent.getStringExtra("pick")))));
        }
    }

    /** The system's back key is Esc: a step back in the menus, the pause in the game. */
    @Override
    public boolean dispatchKeyEvent(KeyEvent event) {
        if (event.getKeyCode() == KeyEvent.KEYCODE_BACK) {
            event = new KeyEvent(event.getDownTime(), event.getEventTime(), event.getAction(),
                    KeyEvent.KEYCODE_ESCAPE, event.getRepeatCount(), event.getMetaState(), event.getDeviceId(),
                    event.getScanCode(), event.getFlags(), event.getSource());
        }
        return super.dispatchKeyEvent(event);
    }

    private static BlastoActivity activity() {
        Context context = SDL.getContext();
        return context instanceof BlastoActivity ? (BlastoActivity) context : null;
    }

    // ---- the program's files

    /** The app's folder on the shared storage where there is one (a computer reaches it over USB), else the internal. */
    private static File gameRoot(Context context) {
        File external = context.getExternalFilesDir(null);
        if (external != null && (external.isDirectory() || external.mkdirs())) {
            return external;
        }
        return context.getFilesDir();
    }

    /** Once for each build of the APK. Files of the same names are replaced, nothing else is touched. */
    private void unpackProgramFiles(File root) throws IOException {
        String stamp;
        try (InputStream in = getAssets().open("base.stamp")) {
            stamp = readAll(in);
        }
        File stampFile = new File(root, ".apk-files");
        if (stampFile.isFile()) {
            try (InputStream in = new FileInputStream(stampFile)) {
                if (stamp.equals(readAll(in))) {
                    return;
                }
            }
        }
        long started = System.currentTimeMillis();
        String rootPath = root.getCanonicalPath() + File.separator;
        byte[] buffer = new byte[1 << 16];
        int files = 0;
        try (ZipInputStream zip = new ZipInputStream(new BufferedInputStream(getAssets().open("base.zip")))) {
            for (ZipEntry entry; (entry = zip.getNextEntry()) != null; ) {
                File target = new File(root, entry.getName());
                if (!target.getCanonicalPath().startsWith(rootPath)) {
                    throw new IOException("bad entry " + entry.getName());
                }
                if (entry.isDirectory()) {
                    target.mkdirs();
                    continue;
                }
                File parent = target.getParentFile();
                if (parent != null) {
                    parent.mkdirs();
                }
                try (OutputStream out = new FileOutputStream(target)) {
                    for (int n; (n = zip.read(buffer)) > 0; ) {
                        out.write(buffer, 0, n);
                    }
                }
                ++files;
            }
        }
        try (OutputStream out = new FileOutputStream(stampFile)) {
            out.write(stamp.getBytes(StandardCharsets.UTF_8));
        }
        Log.i(TAG, "unpacked " + files + " files of the APK into " + root + " in "
                + (System.currentTimeMillis() - started) + " ms");
    }

    private static String readAll(InputStream in) throws IOException {
        java.io.ByteArrayOutputStream out = new java.io.ByteArrayOutputStream();
        byte[] buffer = new byte[4096];
        for (int n; (n = in.read(buffer)) > 0; ) {
            out.write(buffer, 0, n);
        }
        return new String(out.toByteArray(), StandardCharsets.UTF_8);
    }

    // ---- the display

    /** The refresh rates at the present resolution, joined by commas: "60.0,120.0". */
    public static String displayRates(String unused) {
        BlastoActivity activity = activity();
        if (activity == null) {
            return "";
        }
        Display display = activity.getWindowManager().getDefaultDisplay();
        Display.Mode current = display.getMode();
        StringBuilder rates = new StringBuilder();
        for (Display.Mode mode : display.getSupportedModes()) {
            if (mode.getPhysicalWidth() == current.getPhysicalWidth()
                    && mode.getPhysicalHeight() == current.getPhysicalHeight()) {
                rates.append(rates.length() > 0 ? "," : "").append(mode.getRefreshRate());
            }
        }
        return rates.toString();
    }

    /** What the camera's hole takes from each edge, in pixels: "left,top,right,bottom". */
    public static String cutout(String unused) {
        BlastoActivity activity = activity();
        WindowInsets insets = activity == null ? null : activity.getWindow().getDecorView().getRootWindowInsets();
        DisplayCutout cutout = insets == null ? null : insets.getDisplayCutout();
        return cutout == null ? "0,0,0,0"
                : cutout.getSafeInsetLeft() + "," + cutout.getSafeInsetTop() + ","
                        + cutout.getSafeInsetRight() + "," + cutout.getSafeInsetBottom();
    }

    // ---- what the hand feels

    /** The short tick of the system's own keys; silent when the player has switched touch feedback off. */
    public static String tick(String unused) {
        BlastoActivity activity = activity();
        if (activity != null) {
            activity.runOnUiThread(() -> {
                View view = activity.getWindow().getDecorView();
                view.performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
            });
        }
        return "";
    }

    /** "<milliseconds> <strength 1..255>"; "0 0" ends it. */
    public static String vibrate(String what) {
        BlastoActivity activity = activity();
        Vibrator vibrator = activity != null ? (Vibrator) activity.getSystemService(VIBRATOR_SERVICE) : null;
        if (vibrator == null || !vibrator.hasVibrator()) {
            return "";
        }
        String[] words = what.split(" ");
        int milliseconds = Integer.parseInt(words[0]);
        if (milliseconds <= 0) {
            vibrator.cancel();
            return "";
        }
        int strength = vibrator.hasAmplitudeControl() ? Integer.parseInt(words[1]) : VibrationEffect.DEFAULT_AMPLITUDE;
        vibrator.vibrate(VibrationEffect.createOneShot(milliseconds, strength), new AudioAttributes.Builder()
                .setUsage(AudioAttributes.USAGE_GAME).setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION).build());
        return "";
    }

    // ---- the sound of other apps

    private AudioFocusRequest soundFocus;

    /** "1" asks for the sound, "" gives it back. Answers "1" when the game may be heard. */
    public static String soundFocus(String wanted) {
        BlastoActivity activity = activity();
        AudioManager audio = activity != null ? (AudioManager) activity.getSystemService(AUDIO_SERVICE) : null;
        if (audio == null) {
            return "1";
        }
        if (wanted.isEmpty()) {
            if (activity.soundFocus != null) {
                audio.abandonAudioFocusRequest(activity.soundFocus);
                activity.soundFocus = null;
            }
            return "";
        }
        if (activity.soundFocus == null) {
            activity.soundFocus = new AudioFocusRequest.Builder(AudioManager.AUDIOFOCUS_GAIN)
                    .setAudioAttributes(new AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_GAME)
                            .setContentType(AudioAttributes.CONTENT_TYPE_MUSIC).build())
                    .setOnAudioFocusChangeListener(change -> {
                        if (change == AudioManager.AUDIOFOCUS_LOSS) {
                            nativeSoundFocus(0);
                        } else if (change == AudioManager.AUDIOFOCUS_LOSS_TRANSIENT) {
                            nativeSoundFocus(1);
                        } else if (change == AudioManager.AUDIOFOCUS_GAIN) {
                            nativeSoundFocus(2);
                        }  // for a short notice the system itself makes the game quieter
                    }).build();
        }
        int answer = audio.requestAudioFocus(activity.soundFocus);
        return answer == AudioManager.AUDIOFOCUS_REQUEST_GRANTED ? "1" : "";
    }

    // ---- the disc image

    private static final int REQUEST_DOCUMENT = 0x424C;
    private static final String PICKED_DIR = "picked";
    /**
     * null while nothing is picked, "~name" while the document is opened, "-" for a cancelled pick, "!reason" when
     * there is no picker, "?name" for a document that cannot be opened, else a path the importer can read. It is
     * static and set from onActivityResult: when the system ended the process while its picker was in front, the result
     * comes to the new process, whose first screen finds it here.
     */
    private static volatile String picked;

    /**
     * Opens the system's picker for any file: a provider may report another type for a .zip or a .bin than expected,
     * and the picker would grey such a file out.
     */
    public static String pickDocument(String unused) {
        BlastoActivity activity = activity();
        if (activity == null) {
            return "0";
        }
        picked = null;
        activity.runOnUiThread(() -> {
            try {
                Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
                intent.addCategory(Intent.CATEGORY_OPENABLE);
                intent.setType("*/*");
                activity.startActivityForResult(intent, REQUEST_DOCUMENT);
            } catch (ActivityNotFoundException e) {
                Log.e(TAG, "no document picker", e);
                picked = "!" + e.getMessage();
            }
        });
        return "1";
    }

    /** The answer of pickDocument, "" while there is none; a final one is given once. */
    public static String takeDocument(String unused) {
        String answer = picked;
        if (answer == null) {
            return "";
        }
        if (!answer.startsWith("~")) {
            picked = null;
        }
        return answer;
    }

    /** Removes what was made for picked documents: the import is done with them. */
    public static String forgetDocuments(String unused) {
        Context context = SDL.getContext();
        for (File dir : new File[] {new File(context.getCacheDir(), PICKED_DIR), new File(gameRoot(context), PICKED_DIR)}) {
            File[] files = dir.listFiles();
            if (files != null) {
                for (File file : files) {
                    file.delete();
                }
            }
            dir.delete();
        }
        return "";
    }

    // The game's code lives as long as the process: the next start is to find it fresh.
    @Override
    protected void onDestroy() {
        super.onDestroy();
        if (isFinishing()) {
            System.exit(0);
        }
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        if (requestCode != REQUEST_DOCUMENT) {
            super.onActivityResult(requestCode, resultCode, data);
            return;
        }
        Uri uri = resultCode == RESULT_OK && data != null ? data.getData() : null;
        if (uri == null) {
            picked = "-";
            return;
        }
        Context context = getApplicationContext();
        String name = displayName(context, uri);
        picked = "~" + name;
        // A cloud provider downloads the file first, and it may have to be copied: not on this thread.
        new Thread(() -> {
            String path = openDocument(context, uri, name);
            picked = path != null ? path : "?" + name;
        }, "document-open").start();
    }

    /**
     * A path the importer can read. The document stays open for the whole run, and a link named like it (the importer
     * goes by the extension) names the descriptor (formats/common/byte_source.cpp reads through that). A document
     * without random access, as some providers give it, is copied into the app's storage instead.
     */
    private static String openDocument(Context context, Uri uri, String name) {
        try {
            ParcelFileDescriptor document = context.getContentResolver().openFileDescriptor(uri, "r");
            if (document == null) {
                return null;
            }
            if (document.getStatSize() > 0) {
                File dir = new File(context.getCacheDir(), PICKED_DIR);
                dir.mkdirs();
                File link = new File(dir, name);
                link.delete();
                Os.symlink("/proc/self/fd/" + document.detachFd(), link.getPath());
                return link.getPath();
            }
            File dir = new File(gameRoot(context), PICKED_DIR);
            dir.mkdirs();
            File copy = new File(dir, name);
            Log.i(TAG, name + " has no random access: copying it");
            try (InputStream in = new ParcelFileDescriptor.AutoCloseInputStream(document);
                 OutputStream out = new FileOutputStream(copy)) {
                byte[] buffer = new byte[1 << 20];
                for (int n; (n = in.read(buffer)) > 0; ) {
                    out.write(buffer, 0, n);
                }
            }
            return copy.getPath();
        } catch (Exception e) {
            Log.e(TAG, "cannot open the picked document", e);
            return null;
        }
    }

    private static String displayName(Context context, Uri uri) {
        String name = null;
        try (Cursor cursor = context.getContentResolver().query(uri, new String[] {OpenableColumns.DISPLAY_NAME},
                null, null, null)) {
            if (cursor != null && cursor.moveToFirst()) {
                name = cursor.getString(0);
            }
        } catch (Exception e) {
            Log.w(TAG, "a picked document without a name", e);
        }
        if (name == null || name.isEmpty()) {
            name = uri.getLastPathSegment() != null ? uri.getLastPathSegment() : "disc.zip";
        }
        return name.replace('/', '_').replace('\0', '_');
    }
}
