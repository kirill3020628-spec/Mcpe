package io.github.mcpe061;

import android.app.Activity;
import android.content.Context;
import android.database.Cursor;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.net.Uri;
import android.provider.OpenableColumns;
import android.util.Log;
import android.widget.Toast;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.charset.StandardCharsets;
import java.util.Arrays;
import java.util.List;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

/** Resource pack import, and PNG decoding for the native texture loader. */
public final class ResourcePacks {
    private static final long MAX_BYTES = 128L * 1024 * 1024;

    private static final String[] MARKERS = {
            "assets/minecraft/textures/", "data/images/", "assets/images/", "data/" };
    private static final List<String> FOLDERS = Arrays.asList(
            "gui", "mob", "environment", "armor", "art", "item", "misc", "font",
            "achievement", "terrain");

    private ResourcePacks() {}

    /** Called from native code: width, height (little endian), then RGBA. */
    public static byte[] decode(String path, int maxSize) {
        BitmapFactory.Options options = new BitmapFactory.Options();
        options.inScaled = false;
        options.inPremultiplied = false;
        options.inPreferredConfig = Bitmap.Config.ARGB_8888;
        options.inJustDecodeBounds = true;
        BitmapFactory.decodeFile(path, options);
        int w = options.outWidth, h = options.outHeight;
        // OpenGL ES 1.1 needs powers of two
        if (w <= 0 || h <= 0 || (w & (w - 1)) != 0 || (h & (h - 1)) != 0) return null;

        options.inJustDecodeBounds = false;
        options.inSampleSize = 1;
        while (Math.max(w, h) / options.inSampleSize > maxSize) options.inSampleSize *= 2;
        Bitmap bitmap = BitmapFactory.decodeFile(path, options);
        if (bitmap == null || bitmap.getConfig() != Bitmap.Config.ARGB_8888) return null;

        w = bitmap.getWidth();
        h = bitmap.getHeight();
        ByteBuffer out = ByteBuffer.allocate(8 + w * h * 4).order(ByteOrder.LITTLE_ENDIAN);
        out.putInt(w).putInt(h);
        bitmap.copyPixelsToBuffer(out);
        bitmap.recycle();
        return out.array();
    }

    public static void importZip(Activity activity, Uri uri) {
        Context context = activity.getApplicationContext();
        new Thread(() -> unpack(context, uri)).start();
    }

    /** Where a PNG from the archive belongs inside the pack, or null. */
    private static String target(String entry) {
        String name = entry.replace('\\', '/');
        if (!name.toLowerCase().endsWith(".png") || name.startsWith("__MACOSX/")) return null;
        for (String marker : MARKERS) {
            int at = name.indexOf(marker);
            if (at >= 0) {
                name = name.substring(at + marker.length());
                return name.contains("..") ? null : name;
            }
        }
        // Skip any wrapping folders: start at a known folder, else take the file
        String[] parts = name.split("/");
        int start = parts.length - 1;
        for (int i = 0; i < parts.length - 1; i++) {
            if (FOLDERS.contains(parts[i])) {
                start = i;
                break;
            }
        }
        String result = String.join("/", Arrays.copyOfRange(parts, start, parts.length));
        return result.contains("..") ? null : result;
    }

    private static String packName(Context context, Uri uri) {
        String name = "pack";
        try (Cursor c = context.getContentResolver().query(uri,
                new String[] { OpenableColumns.DISPLAY_NAME }, null, null, null)) {
            if (c != null && c.moveToFirst() && c.getString(0) != null) name = c.getString(0);
        }
        name = name.replaceAll("(?i)\\.zip$", "").replaceAll("[^\\p{L}\\p{N} _.-]", "_").trim();
        while (name.startsWith(".")) name = name.substring(1);
        if (name.length() > 48) name = name.substring(0, 48);
        return name.isEmpty() || name.equals("active_pack.txt") ? "pack" : name;
    }

    private static void delete(File file) {
        File[] children = file.listFiles();
        if (children != null) for (File child : children) delete(child);
        file.delete();
    }

    private static void unpack(Context context, Uri uri) {
        File base = context.getExternalFilesDir(null);
        if (base == null) base = context.getFilesDir();
        File packs = new File(base, "resource_packs");
        File temp = new File(packs, ".import");
        try {
            String name = packName(context, uri);
            delete(temp);
            if (!temp.mkdirs()) throw new IOException("Cannot create " + temp);

            int count = 0;
            long total = 0;
            byte[] buffer = new byte[65536];
            try (InputStream in = context.getContentResolver().openInputStream(uri);
                 ZipInputStream zip = new ZipInputStream(in)) {
                for (ZipEntry e = zip.getNextEntry(); e != null; e = zip.getNextEntry()) {
                    String path = e.isDirectory() ? null : target(e.getName());
                    if (path == null) continue;
                    File out = new File(temp, path);
                    if (!out.getCanonicalPath().startsWith(temp.getCanonicalPath() + "/")) continue;
                    out.getParentFile().mkdirs();
                    try (OutputStream os = new FileOutputStream(out)) {
                        int n;
                        while ((n = zip.read(buffer)) > 0) {
                            total += n;
                            if (total > MAX_BYTES) throw new IOException("Pack is too big");
                            os.write(buffer, 0, n);
                        }
                    }
                    count++;
                }
            }
            if (count == 0) throw new IOException("No PNG files in the archive");

            File pack = new File(packs, name);
            delete(pack);
            if (!temp.renameTo(pack)) throw new IOException("Cannot rename");
            // The time stamp makes a re-import of the same pack count as a change
            try (OutputStream os = new FileOutputStream(new File(packs, "active_pack.txt"))) {
                os.write((name + "\n" + System.currentTimeMillis() + "\n")
                        .getBytes(StandardCharsets.UTF_8));
            }
            toast(context, "Imported " + name);
        } catch (IOException | RuntimeException e) {
            Log.e("MCPE", "Pack import failed", e);
            delete(temp);
            toast(context, "Cannot import this pack");
        }
    }

    private static void toast(Context context, String text) {
        new android.os.Handler(context.getMainLooper()).post(
                () -> Toast.makeText(context, text, Toast.LENGTH_LONG).show());
    }
}
