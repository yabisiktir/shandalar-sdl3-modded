package dev.shandalar;

import android.content.Context;
import java.io.BufferedInputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;
import java.util.Locale;
import java.util.Properties;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

/**
 * The game data folder: the contents of a Manalink folder. The small APK asks for a zip of it;
 * the full APK has one inside, which is unpacked at the first start and when an update changes it.
 */
final class GameData {
    interface Progress {
        /** The total is 0 if it is not known. */
        void files(int count, int total);
    }

    private static final String BUNDLE = "gamedata.zip";
    private static final String BUNDLE_INFO = "gamedata.properties";
    /** In the data folder: which bundle it came from. */
    private static final String INSTALLED_INFO = ".bundle.properties";
    /** There while files are being unpacked, so that an interrupted start begins again. */
    private static final String UNFINISHED = ".unfinished";

    private GameData() {
    }

    static File folder(Context context) {
        File copied = copiedFolder(context);
        return hasCards(copied) ? copied : new File(context.getFilesDir(), "assets");
    }

    /** Where build-android.sh --push-data puts it; adb cannot reach the app's private folder. */
    private static File copiedFolder(Context context) {
        File base = context.getExternalFilesDir(null);
        return new File(base != null ? base : context.getFilesDir(), "assets");
    }

    static boolean isInstalled(Context context) {
        File dir = folder(context);
        return hasCards(dir) && !new File(dir, UNFINISHED).exists();
    }

    /** Whether the APK has game data that is not unpacked yet. */
    static boolean hasNewBundle(Context context) {
        Properties bundle = bundleInfo(context);
        if (bundle == null || hasCards(copiedFolder(context))) {
            return false;
        }
        Properties installed = new Properties();
        try (InputStream in = new FileInputStream(new File(folder(context), INSTALLED_INFO))) {
            installed.load(in);
        } catch (IOException e) {
            return true;
        }
        return !isInstalled(context) || !bundle.getProperty("id", "").equals(installed.getProperty("id"));
    }

    private static Properties bundleInfo(Context context) {
        try (InputStream in = context.getAssets().open(BUNDLE_INFO)) {
            Properties info = new Properties();
            info.load(in);
            return info;
        } catch (IOException e) {
            return null; // the small APK
        }
    }

    private static boolean hasCards(File dir) {
        File[] cards = dir.listFiles((d, name) -> name.equalsIgnoreCase("cards.dat"));
        return cards != null && cards.length > 0;
    }

    /** Unpacks the APK's game data over what is there. The player's own decks stay. */
    static void installBundle(Context context, Progress progress) throws IOException {
        Properties info = bundleInfo(context);
        if (info == null) {
            throw new IOException("No game data in the app");
        }
        File target = folder(context);
        File unfinished = new File(target, UNFINISHED);
        boolean update = isInstalled(context);
        long need = Long.parseLong(info.getProperty("bytes", "0"));
        if (!update && target.getParentFile() != null
                && target.getParentFile().getUsableSpace() + size(target) < need + need / 10) {
            throw new IOException(context.getString(R.string.no_space, (need + need / 10) / 1_000_000));
        }
        target.mkdirs();
        new FileOutputStream(unfinished).close();
        int total = Integer.parseInt(info.getProperty("files", "0"));
        try (InputStream source = context.getAssets().open(BUNDLE)) {
            unpack(source, target, total, update, progress);
        }
        try (OutputStream out = new FileOutputStream(new File(target, INSTALLED_INFO))) {
            info.store(out, null);
        }
        if (!unfinished.delete()) {
            throw new IOException("Cannot delete " + unfinished);
        }
    }

    /** Unpacks a zip of the game folder, whether or not the folder itself is in it. */
    static void installZip(Context context, InputStream source, Progress progress) throws IOException {
        File target = new File(context.getFilesDir(), "assets");
        File work = new File(target.getPath() + ".part");
        delete(work);
        if (!work.mkdirs()) {
            throw new IOException("Cannot create " + work);
        }
        try {
            unpack(source, work, 0, false, progress);
            File data = work;
            for (int depth = 0; !hasCards(data) && depth < 3; depth++) {
                File next = null;
                File[] children = data.listFiles(File::isDirectory);
                if (children != null) {
                    for (File child : children) {
                        if (children.length == 1 || hasCards(child)) {
                            next = child;
                        }
                    }
                }
                if (next == null) {
                    break;
                }
                data = next;
            }
            if (!hasCards(data)) {
                throw new IOException(context.getString(R.string.not_game_data));
            }
            delete(target);
            if (!data.renameTo(target)) {
                throw new IOException("Cannot move the files to " + target);
            }
        } finally {
            delete(work);
        }
    }

    private static void unpack(InputStream source, File target, int total, boolean keepDecks,
            Progress progress) throws IOException {
        String root = target.getCanonicalPath() + File.separator;
        byte[] buffer = new byte[1 << 16];
        int count = 0;
        // Names without the UTF-8 flag can hold any bytes; this charset accepts them all.
        try (ZipInputStream zip = new ZipInputStream(
                new BufferedInputStream(source, 1 << 16), StandardCharsets.ISO_8859_1)) {
            for (ZipEntry entry; (entry = zip.getNextEntry()) != null; ) {
                String name = entry.getName().replace('\\', '/');
                String lower = name.toLowerCase(Locale.ROOT);
                if (name.startsWith("__MACOSX/") || name.endsWith("/.DS_Store")
                        || lower.endsWith(".exe") || lower.endsWith(".dll")) {
                    continue;
                }
                File file = new File(target, name);
                if (!(file.getCanonicalPath() + File.separator).startsWith(root)) {
                    throw new IOException("Unsafe name in zip: " + name);
                }
                if (name.endsWith("/")) {
                    file.mkdirs();
                    continue;
                }
                if (++count % 50 == 0) {
                    progress.files(count, total);
                }
                if (keepDecks && lower.startsWith("playdeck/") && file.exists()) {
                    continue;
                }
                File parent = file.getParentFile();
                if (parent != null) {
                    parent.mkdirs();
                }
                try (OutputStream out = new FileOutputStream(file)) {
                    for (int n; (n = zip.read(buffer)) > 0; ) {
                        out.write(buffer, 0, n);
                    }
                }
            }
        }
        if (count < total) {
            throw new IOException("The game data in the app is damaged");
        }
    }

    private static long size(File file) {
        File[] children = file.listFiles();
        if (children == null) {
            return file.length();
        }
        long size = 0;
        for (File child : children) {
            size += size(child);
        }
        return size;
    }

    private static void delete(File file) {
        File[] children = file.listFiles();
        if (children != null) {
            for (File child : children) {
                delete(child);
            }
        }
        file.delete();
    }
}
