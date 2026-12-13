package dev.shandalar;

import android.app.AlertDialog;
import android.content.Intent;
import android.os.Bundle;
import android.text.InputType;
import android.widget.EditText;
import android.widget.FrameLayout;
import java.io.File;
import java.text.DateFormat;
import java.text.SimpleDateFormat;
import java.util.Arrays;
import java.util.Date;
import java.util.Locale;
import java.util.concurrent.SynchronousQueue;
import org.libsdl.app.SDLActivity;

/** Runs one of the games. Each has its own process: they keep their state in C globals. */
public abstract class GameActivity extends SDLActivity {
    /** The game was written for a desktop program's stack; Java threads get about 1 MB. */
    private static final long STACK_SIZE = 64L * 1024 * 1024;

    protected abstract String gameLibrary();

    @Override
    protected String[] getLibraries() {
        return new String[] {"SDL3", gameLibrary()};
    }

    @Override
    protected String[] getArguments() {
        return new String[] {GameData.folder(this).getPath()};
    }

    @Override
    public void loadLibraries() {
        super.loadLibraries();
        File user = new File(getFilesDir(), "userdata");
        user.mkdirs();
        nativeSetenv("SHANDALAR_USER_DATA_DIR", user.getPath());
        nativeSetenv("TMPDIR", getCacheDir().getPath());
    }

    @Override
    protected void main() {
        Thread game = new Thread(null, () -> super.main(), "Game", STACK_SIZE);
        game.start();
        boolean done = false;
        while (!done) {
            try {
                game.join();
                done = true;
            } catch (InterruptedException e) {
                // SDL interrupts this thread when the activity closes; the game is told itself.
            }
        }
    }

    @Override
    protected void onDestroy() {
        boolean closing = isFinishing();
        super.onDestroy();
        if (closing) {
            // The next start needs fresh C globals.
            System.exit(0);
        }
    }

    /** Called from the game thread; waits for the player. Null if cancelled. */
    @SuppressWarnings("unused")
    public String chooseSave(boolean save, String folder, String extension) throws InterruptedException {
        File dir = new File(folder);
        SynchronousQueue<String> answer = new SynchronousQueue<>();
        runOnUiThread(() -> {
            if (save) {
                askSaveName(dir, extension, answer);
            } else {
                askSavedGame(dir, extension, answer);
            }
        });
        String path = answer.take();
        return path.isEmpty() ? null : path;
    }

    private static void reply(SynchronousQueue<String> answer, String path) {
        new Thread(() -> {
            try {
                answer.put(path);
            } catch (InterruptedException e) {
                Thread.currentThread().interrupt();
            }
        }).start();
    }

    private void askSaveName(File dir, String extension, SynchronousQueue<String> answer) {
        EditText name = new EditText(this);
        name.setSingleLine(true);
        name.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
        name.setText(new SimpleDateFormat("yyyy-MM-dd HH.mm", Locale.ROOT).format(new Date()));
        name.selectAll();
        FrameLayout frame = new FrameLayout(this);
        int margin = Math.round(20 * getResources().getDisplayMetrics().density);
        frame.setPadding(margin, 0, margin, 0);
        frame.addView(name);
        new AlertDialog.Builder(this)
            .setTitle(R.string.save_title)
            .setView(frame)
            .setPositiveButton(R.string.save, (dialog, which) -> {
                String text = name.getText().toString().replaceAll("[\\\\/:*?\"<>|\\x00-\\x1f]", "").trim();
                if (text.isEmpty()) {
                    reply(answer, "");
                } else {
                    dir.mkdirs();
                    reply(answer, new File(dir, text + "." + extension).getPath());
                }
            })
            .setNegativeButton(android.R.string.cancel, (dialog, which) -> reply(answer, ""))
            .setOnCancelListener(dialog -> reply(answer, ""))
            .show();
    }

    private void askSavedGame(File dir, String extension, SynchronousQueue<String> answer) {
        String suffix = "." + extension.toLowerCase(Locale.ROOT);
        File[] found = dir.listFiles(f -> f.isFile() && f.getName().toLowerCase(Locale.ROOT).endsWith(suffix));
        File[] saves = found == null ? new File[0] : found;
        Arrays.sort(saves, (a, b) -> Long.compare(b.lastModified(), a.lastModified()));
        AlertDialog.Builder builder = new AlertDialog.Builder(this)
            .setTitle(R.string.load_title)
            .setNegativeButton(android.R.string.cancel, (dialog, which) -> reply(answer, ""))
            .setOnCancelListener(dialog -> reply(answer, ""));
        if (saves.length == 0) {
            builder.setMessage(R.string.no_saves);
        } else {
            DateFormat format = DateFormat.getDateTimeInstance(DateFormat.MEDIUM, DateFormat.SHORT);
            String[] labels = new String[saves.length];
            for (int i = 0; i < saves.length; i++) {
                String name = saves[i].getName();
                labels[i] = name.substring(0, name.length() - suffix.length())
                    + "  (" + format.format(new Date(saves[i].lastModified())) + ")";
            }
            builder.setItems(labels, (dialog, which) -> reply(answer, saves[which].getPath()));
        }
        builder.show();
    }

    @SuppressWarnings("unused")
    public void startAdventure() {
        startActivity(new Intent(this, ShandalarActivity.class).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
    }
}
