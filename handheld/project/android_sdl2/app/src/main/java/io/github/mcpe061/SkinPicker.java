package io.github.mcpe061;

import android.app.Activity;
import android.app.Fragment;
import android.content.Context;
import android.content.Intent;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.graphics.Rect;
import android.net.Uri;
import android.os.Bundle;
import android.util.Log;
import android.widget.Toast;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.ByteBuffer;

/**
 * Imports a skin into a slot. A fragment without a view, so that it receives
 * the gallery's answer without any change to the activity.
 * Both static methods are called from native code.
 */
@SuppressWarnings("deprecation")
public class SkinPicker extends Fragment {
    private static final int REQUEST = 4202;

    public static void pick(Activity activity, int slot) {
        activity.runOnUiThread(() -> {
            SkinPicker picker = new SkinPicker();
            Bundle args = new Bundle();
            args.putInt("slot", slot);
            picker.setArguments(args);
            activity.getFragmentManager().beginTransaction().add(picker, "skin_picker")
                    .commitAllowingStateLoss();
        });
    }

    public static void importFile(Activity activity, String path, int slot) {
        Context context = activity.getApplicationContext();
        new Thread(() -> save(context, Uri.fromFile(new File(path)), slot)).start();
    }

    @Override
    public void onCreate(Bundle state) {
        super.onCreate(state);
        if (state != null) return;
        Intent intent = new Intent(Intent.ACTION_GET_CONTENT);
        intent.setType("image/png");
        intent.addCategory(Intent.CATEGORY_OPENABLE);
        try {
            startActivityForResult(intent, REQUEST);
        } catch (android.content.ActivityNotFoundException e) {
            Log.e("MCPE", "No file picker", e);
        }
    }

    @Override
    public void onActivityResult(int request, int result, Intent data) {
        if (request != REQUEST) return;
        if (result == Activity.RESULT_OK && data != null && data.getData() != null) {
            Context context = getActivity().getApplicationContext();
            Uri uri = data.getData();
            int slot = getArguments().getInt("slot");
            new Thread(() -> save(context, uri, slot)).start();
        }
        getFragmentManager().beginTransaction().remove(this).commitAllowingStateLoss();
    }

    private static InputStream open(Context context, Uri uri) throws IOException {
        return "file".equals(uri.getScheme())
                ? new FileInputStream(uri.getPath())
                : context.getContentResolver().openInputStream(uri);
    }

    private static void save(Context context, Uri uri, int slot) {
        try {
            BitmapFactory.Options options = new BitmapFactory.Options();
            options.inScaled = false;
            options.inJustDecodeBounds = true;
            try (InputStream in = open(context, uri)) {
                BitmapFactory.decodeStream(in, null, options);
            }
            int w = options.outWidth, h = options.outHeight;
            // Classic 2:1 or modern 1:1, up to 1024 wide
            if (w < 64 || w > 1024 || w % 64 != 0 || (h != w && h != w / 2)) {
                toast(context, "Not a skin: need 64x32 or 64x64");
                return;
            }
            options.inJustDecodeBounds = false;
            Bitmap source;
            try (InputStream in = open(context, uri)) {
                source = BitmapFactory.decodeStream(in, null, options);
            }
            if (source == null) throw new IOException("Cannot decode");

            // The top half of a 64x64 skin is the classic layout
            Bitmap skin = Bitmap.createBitmap(64, 32, Bitmap.Config.ARGB_8888);
            new Canvas(skin).drawBitmap(source, new Rect(0, 0, w, w / 2),
                    new Rect(0, 0, 64, 32), null);

            File dir = context.getExternalFilesDir(null);
            if (dir == null) dir = context.getFilesDir();
            ByteBuffer pixels = ByteBuffer.allocate(64 * 32 * 4);
            skin.copyPixelsToBuffer(pixels);

            try (OutputStream out = new FileOutputStream(new File(dir, "skin_slot" + slot + ".png"))) {
                skin.compress(Bitmap.CompressFormat.PNG, 100, out);
            }
            File tmp = new File(dir, "skin_slot" + slot + ".tmp");
            try (OutputStream out = new FileOutputStream(tmp)) {
                out.write(pixels.array());
            }
            if (!tmp.renameTo(new File(dir, "skin_slot" + slot + ".rgba")))
                throw new IOException("Cannot rename");
        } catch (IOException | RuntimeException e) {
            Log.e("MCPE", "Skin import failed", e);
            toast(context, "Cannot load this skin");
        }
    }

    private static void toast(Context context, String text) {
        new android.os.Handler(context.getMainLooper()).post(
                () -> Toast.makeText(context, text, Toast.LENGTH_LONG).show());
    }
}
