package io.github.mcpe061;

import android.app.AlertDialog;
import android.content.Intent;
import android.content.res.AssetManager;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.graphics.ImageDecoder;
import android.graphics.Rect;
import android.net.Uri;
import android.os.Build;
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
import java.nio.ByteBuffer;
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

    // ---- Custom menu background ----
    private static final int PICK_BACKGROUND = 4201;
    private static final int PICK_SKIN_BASE  = 4210;
    private static final int PICK_RESPACK    = 4230;

    /** Called from native code. */
    public void pickResourcePack() {
        runOnUiThread(() -> {
            Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
            intent.addCategory(Intent.CATEGORY_OPENABLE);
            // File managers disagree on the MIME type of a ZIP
            intent.setType("*/*");
            intent.putExtra(Intent.EXTRA_MIME_TYPES, new String[] {
                    "application/zip", "application/x-zip-compressed",
                    "application/octet-stream" });
            try {
                startActivityForResult(intent, PICK_RESPACK);
            } catch (Exception e) {
                Log.e("MCPE", "No file picker", e);
            }
        });
    }

    public void pickSkinSlot(int slot) {
        runOnUiThread(() -> {
            Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
            intent.addCategory(Intent.CATEGORY_OPENABLE);
            intent.setType("image/*");
            intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION);
            try {
                startActivityForResult(intent, PICK_SKIN_BASE + slot);
            } catch (Exception e) {
                Log.e("MCPE", "No skin picker", e);
            }
        });
    }
    private static final int BG_W = 1024, BG_H = 512; // must match native code

    private File backgroundFile() {
        File base = getExternalFilesDir(null);
        if (base == null) base = getFilesDir();
        return new File(base, "custom_bg.rgba");
    }

    /** Called from native code. */
    public void pickBackground() {
        runOnUiThread(() -> new AlertDialog.Builder(this)
                .setTitle("Background")
                .setItems(new String[] { "From gallery", "Default" }, (d, which) -> {
                    if (which == 1) {
                        backgroundFile().delete();
                        return;
                    }
                    Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
                        intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
                    intent.setType("image/*");
                    intent.addCategory(Intent.CATEGORY_OPENABLE);
                    try {
                        startActivityForResult(intent, PICK_BACKGROUND);
                    } catch (android.content.ActivityNotFoundException e) {
                        Log.e("MCPE", "No gallery app", e);
                    }
                })
                .show());
    }

    @Override
    protected void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        if (result != RESULT_OK || data == null || data.getData() == null) return;
        final Uri uri = data.getData();
        try {
            getContentResolver().takePersistableUriPermission(uri, Intent.FLAG_GRANT_READ_URI_PERMISSION);
        } catch (Exception ignored) {}
        if (request == PICK_RESPACK) {
            ResourcePacks.importZip(this, uri);
        } else if (request == PICK_BACKGROUND) {
            new Thread(() -> saveBackground(uri)).start();
        } else if (request >= PICK_SKIN_BASE && request < PICK_SKIN_BASE + 10) {
            SkinPicker.importUri(this, uri, request - PICK_SKIN_BASE);
        }
    }

    private Bitmap decode(Uri uri) throws IOException {
        if (Build.VERSION.SDK_INT >= 28) { // also applies photo rotation
            return ImageDecoder.decodeBitmap(
                    ImageDecoder.createSource(getContentResolver(), uri),
                    (decoder, info, source) -> {
                        decoder.setAllocator(ImageDecoder.ALLOCATOR_SOFTWARE);
                        int big = Math.max(info.getSize().getWidth(), info.getSize().getHeight());
                        decoder.setTargetSampleSize(Math.max(1, big / 2048));
                    });
        }
        BitmapFactory.Options o = new BitmapFactory.Options();
        o.inJustDecodeBounds = true;
        try (InputStream in = getContentResolver().openInputStream(uri)) {
            BitmapFactory.decodeStream(in, null, o);
        }
        o.inSampleSize = Math.max(1, Math.max(o.outWidth, o.outHeight) / 2048);
        o.inJustDecodeBounds = false;
        try (InputStream in = getContentResolver().openInputStream(uri)) {
            return BitmapFactory.decodeStream(in, null, o);
        }
    }

    private void saveBackground(Uri uri) {
        try {
            Bitmap src = decode(uri);
            if (src == null) return;
            // Center-crop to the screen's aspect, then stretch into the texture.
            int sw = getResources().getDisplayMetrics().widthPixels;
            int sh = getResources().getDisplayMetrics().heightPixels;
            float aspect = (float) Math.max(sw, sh) / Math.min(sw, sh);
            int w = src.getWidth(), h = src.getHeight();
            int cw = Math.min(w, Math.round(h * aspect));
            int ch = Math.min(h, Math.round(w / aspect));
            Rect crop = new Rect((w - cw) / 2, (h - ch) / 2, (w + cw) / 2, (h + ch) / 2);
            Bitmap out = Bitmap.createBitmap(BG_W, BG_H, Bitmap.Config.ARGB_8888);
            new Canvas(out).drawBitmap(src, crop, new Rect(0, 0, BG_W, BG_H),
                    new android.graphics.Paint(android.graphics.Paint.FILTER_BITMAP_FLAG));
            ByteBuffer pixels = ByteBuffer.allocate(BG_W * BG_H * 4);
            out.copyPixelsToBuffer(pixels);
            File tmp = new File(backgroundFile().getPath() + ".tmp");
            try (OutputStream os = new FileOutputStream(tmp)) {
                os.write(pixels.array());
            }
            if (!tmp.renameTo(backgroundFile())) Log.e("MCPE", "Cannot save background");
        } catch (IOException | RuntimeException e) {
            Log.e("MCPE", "Loading background failed", e);
        }
    }
}
