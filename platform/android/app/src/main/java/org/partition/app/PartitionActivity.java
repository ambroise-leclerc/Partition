package org.partition.app;

import android.app.Activity;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.os.Bundle;
import android.view.WindowManager;

import org.webfront.android.WebFrontHost;
import org.webfront.android.WebFrontView;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

/** The only screen: the page of the application, over the native library that holds the studio (MainAndroid.cpp). */
public final class PartitionActivity extends Activity {
    static {
        System.loadLibrary("partition");
    }

    private static native String headersVersion();
    private static native void start(WebFrontView view, String resources, String data);

    private WebFrontView view;

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);   // the hands are on the piano, not on the screen
        WebFrontHost.requireHeaders(headersVersion());
        Pianos.start(getApplicationContext());
        view = new WebFrontView(this);
        setContentView(view.view());
        start(view, resources().getAbsolutePath(), new File(getFilesDir(), "user").getAbsolutePath());
    }

    /** A score that the user chooses to import. */
    @Override
    @SuppressWarnings("deprecation")
    protected void onActivityResult(int request, int result, Intent data) {
        if (!view.onActivityResult(request, result, data)) super.onActivityResult(request, result, data);
    }

    @Override
    @SuppressWarnings("deprecation")
    public void onBackPressed() {
        if (!view.goBack()) super.onBackPressed();
    }

    /** The scores, the catalogue and the music fonts as files, which the library reads: unpacked once for each version of the application. */
    private File resources() {
        try {
            final long version = getPackageManager().getPackageInfo(getPackageName(), 0).lastUpdateTime;
            final File root = new File(getNoBackupFilesDir(), "resources"), folder = new File(root, Long.toString(version));
            if (folder.isDirectory()) return folder;
            remove(root);
            final File partial = new File(root, "partial");
            try (ZipInputStream zip = new ZipInputStream(getAssets().open("partition.zip"))) {
                final byte[] chunk = new byte[65536];
                for (ZipEntry entry; (entry = zip.getNextEntry()) != null; ) {
                    final File file = new File(partial, entry.getName());
                    if (entry.isDirectory()) continue;
                    file.getParentFile().mkdirs();
                    try (FileOutputStream out = new FileOutputStream(file)) {
                        for (int count; (count = zip.read(chunk)) > 0; ) out.write(chunk, 0, count);
                    }
                }
            }
            if (!partial.renameTo(folder)) throw new IOException("cannot name " + folder);
            return folder;
        } catch (IOException | PackageManager.NameNotFoundException error) {
            throw new IllegalStateException(error);
        }
    }

    private static void remove(File file) {
        final File[] children = file.listFiles();
        if (children != null) for (File child : children) remove(child);
        file.delete();
    }
}
