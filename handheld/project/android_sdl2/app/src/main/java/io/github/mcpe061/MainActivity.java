package io.github.mcpe061;

import android.app.AlertDialog;
import android.content.res.AssetManager;
import android.os.Bundle;
import android.text.InputType;
import android.util.Log;
import android.view.inputmethod.EditorInfo;
import android.widget.EditText;
import android.widget.LinearLayout;

import org.libsdl.app.SDLActivity;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;

public class MainActivity extends SDLActivity {
    // Same values as AppPlatform_sdl::USERINPUT_*
    private static final int CANCEL = 0;
    private static final int OK = 1;
    private static final int PENDING = -2;

    private volatile String[] dialogValues = new String[0];
    private volatile int dialogStatus = PENDING;

    @Override
    protected String[] getLibraries() {
        return new String[] { "SDL2", "main" };
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        // The game reads assets with fopen(), so unpack them before SDL starts.
        // Must match the directory android_entry.cpp chdirs into.
        File base = getExternalFilesDir(null);
        if (base == null) base = getFilesDir();
        try {
            copyAssets("data", new File(base, "data"));
        } catch (IOException e) {
            Log.e("MCPE", "Unpacking assets failed", e);
        }
        super.onCreate(savedInstanceState);
    }

    private void copyAssets(String path, File out) throws IOException {
        AssetManager assets = getAssets();
        String[] children = assets.list(path);
        if (children != null && children.length > 0) {
            if (!out.isDirectory() && !out.mkdirs()) {
                throw new IOException("Cannot create " + out);
            }
            for (String child : children) {
                copyAssets(path + "/" + child, new File(out, child));
            }
            return;
        }
        try (InputStream in = assets.open(path);
             OutputStream os = new FileOutputStream(out)) {
            byte[] buffer = new byte[65536];
            int n;
            while ((n = in.read(buffer)) > 0) os.write(buffer, 0, n);
        }
    }

    /** Called from native code on the SDL thread. */
    public void showTextDialog(final String title, final String okLabel,
                               final String[] labels, final String[] values) {
        dialogStatus = PENDING;
        runOnUiThread(() -> {
            LinearLayout layout = new LinearLayout(this);
            layout.setOrientation(LinearLayout.VERTICAL);
            final EditText[] fields = new EditText[labels.length];
            for (int i = 0; i < labels.length; i++) {
                fields[i] = new EditText(this);
                fields[i].setHint(labels[i]);
                fields[i].setText(values[i]);
                fields[i].setInputType(InputType.TYPE_CLASS_TEXT);
                fields[i].setImeOptions(EditorInfo.IME_FLAG_NO_EXTRACT_UI);
                layout.addView(fields[i]);
            }
            new AlertDialog.Builder(this)
                    .setTitle(title)
                    .setView(layout)
                    .setPositiveButton(okLabel, (d, w) -> {
                        String[] result = new String[fields.length];
                        for (int i = 0; i < fields.length; i++) {
                            result[i] = fields[i].getText().toString();
                        }
                        dialogValues = result;
                        dialogStatus = OK;
                    })
                    .setNegativeButton(android.R.string.cancel, (d, w) -> dialogStatus = CANCEL)
                    .setOnCancelListener(d -> dialogStatus = CANCEL)
                    .show();
        });
    }

    /** Called from native code. */
    public int dialogStatus() {
        return dialogStatus;
    }

    /** Called from native code; bytes so that the text is real UTF-8. */
    public byte[] dialogValue(int index) {
        String[] values = dialogValues;
        String value = index >= 0 && index < values.length ? values[index] : "";
        return value.getBytes(StandardCharsets.UTF_8);
    }
}
