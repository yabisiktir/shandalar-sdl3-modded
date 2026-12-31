package dev.shandalar;

import android.app.AlertDialog;
import android.app.Dialog;
import android.content.ActivityNotFoundException;
import android.content.ClipData;
import android.content.Intent;
import android.database.Cursor;
import android.net.Uri;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.provider.OpenableColumns;
import android.text.Editable;
import android.text.InputType;
import android.text.TextWatcher;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.Window;
import android.view.WindowManager;
import android.view.inputmethod.EditorInfo;
import android.widget.ArrayAdapter;
import android.widget.Button;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ListView;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.charset.Charset;
import java.nio.charset.StandardCharsets;
import java.text.DateFormat;
import java.text.SimpleDateFormat;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Date;
import java.util.List;
import java.util.Locale;
import java.util.concurrent.SynchronousQueue;
import java.util.function.Consumer;
import org.libsdl.app.SDLActivity;

/** Runs one of the games. Each has its own process: they keep their state in C globals. */
public abstract class GameActivity extends SDLActivity {
    /** The game was written for a desktop program's stack; Java threads get about 1 MB. */
    private static final long STACK_SIZE = 64L * 1024 * 1024;

    /** Lists longer than this get a search box. */
    private static final int SEARCH_FROM = 12;

    private PinchZoom zoom;
    private boolean touchCancelled;

    /** No picture for this long: frozen, or a phone slower than any we know. */
    private static final long FROZEN_AFTER_MS = 20_000;
    private static final long WATCH_EVERY_MS = 2_000;

    private final Handler watcher = new Handler(Looper.getMainLooper());
    private long frozenAfter = FROZEN_AFTER_MS;
    private long watchedSince;
    /** The game thread waits for an answer to one of our dialogs. */
    private volatile boolean asking;
    private AlertDialog frozenDialog;

    private static native long nativeLastFrame();

    private static native boolean nativeCapture(String path);

    protected abstract String gameLibrary();

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        if (mLayout != null) { // null if SDL could not start
            zoom = new PinchZoom(mLayout);
        }
    }

    @Override
    protected void onResume() {
        super.onResume();
        watchedSince = SystemClock.uptimeMillis();
        watcher.postDelayed(this::watch, WATCH_EVERY_MS);
    }

    @Override
    protected void onPause() {
        watcher.removeCallbacksAndMessages(null);
        // For "Report a problem" on the app's icon: the player has to leave a stuck game for it.
        capture(CrashReports.lastState(this));
        super.onPause();
    }

    private synchronized boolean capture(File file) {
        try {
            return nativeLastFrame() != 0 && nativeCapture(file.getPath());
        } catch (UnsatisfiedLinkError e) {
            return false; // the game's library did not load
        }
    }

    /** Looks a few times, to tell what the game is stuck in from what that happens to be doing. */
    private void captureFreeze(File file) {
        capture(file);
        File sample = new File(getCacheDir(), "sample.txt");
        for (int i = 0; i < 6; i++) {
            SystemClock.sleep(70 + 40 * i);
            if (!capture(sample)) {
                return;
            }
            CrashReports.addSample(file, sample);
        }
    }

    private void watch() {
        watcher.postDelayed(this::watch, WATCH_EVERY_MS);
        long lastFrame;
        try {
            lastFrame = nativeLastFrame();
        } catch (UnsatisfiedLinkError e) {
            return;
        }
        long now = SystemClock.uptimeMillis();
        if (lastFrame == 0 || asking) {
            watchedSince = now;
            return;
        }
        long still = now - Math.max(lastFrame, watchedSince);
        if (still < WATCH_EVERY_MS * 2) {
            frozenAfter = FROZEN_AFTER_MS;
            if (frozenDialog != null) { // it was only slow
                frozenDialog.dismiss();
                frozenDialog = null;
            }
        } else if (still > frozenAfter && frozenDialog == null) {
            File file = CrashReports.newReport(this, "freeze");
            new Thread(() -> captureFreeze(file), "Report").start();
            frozenDialog = new AlertDialog.Builder(this)
                .setTitle(R.string.frozen_title)
                .setMessage(R.string.frozen_message)
                .setCancelable(false)
                .setPositiveButton(R.string.frozen_close, (dialog, which) -> {
                    // The report is offered when the game starts again, which it does now.
                    startActivity(new Intent(this, SetupActivity.class)
                        .putExtra(SetupActivity.ADVENTURE, this instanceof ShandalarActivity)
                        .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TASK));
                    finishAndRemoveTask();
                    watcher.postDelayed(() -> android.os.Process.killProcess(android.os.Process.myPid()), 500);
                })
                .setNegativeButton(R.string.frozen_wait, (dialog, which) -> {
                    file.delete();
                    frozenDialog = null;
                    frozenAfter = still + 60_000;
                })
                .show();
        }
    }

    /** Called from the game thread, by its "Report a problem..." menu entry. */
    @SuppressWarnings("unused")
    public void reportProblem() {
        runOnUiThread(() -> {
            File file = CrashReports.newReport(this, "player");
            capture(file);
            CrashReports.ask(this, file, () -> { });
        });
    }

    @Override
    public int messageboxShowMessageBox(int flags, String title, String message, int[] buttonFlags,
            int[] buttonIds, String[] buttonTexts, int[] colors) {
        asking = true;
        try {
            return super.messageboxShowMessageBox(flags, title, message, buttonFlags, buttonIds,
                buttonTexts, colors);
        } finally {
            asking = false;
        }
    }

    private String waitForAnswer(SynchronousQueue<String> answer) throws InterruptedException {
        asking = true;
        try {
            return answer.take();
        } finally {
            asking = false;
        }
    }

    @Override
    public boolean dispatchTouchEvent(MotionEvent event) {
        if (event.getActionMasked() == MotionEvent.ACTION_DOWN) {
            touchCancelled = false;
        }
        if (zoom == null || !zoom.onTouch(event)) {
            return super.dispatchTouchEvent(event);
        }
        if (!touchCancelled) {
            // The first finger was not a tap after all.
            touchCancelled = true;
            MotionEvent cancel = MotionEvent.obtain(event);
            cancel.setAction(MotionEvent.ACTION_CANCEL);
            super.dispatchTouchEvent(cancel);
            cancel.recycle();
        }
        return true;
    }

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
        nativeSetenv("SHANDALAR_REPORT_DIR", CrashReports.folder(this).getPath());
        nativeSetenv("SHANDALAR_VERSION", CrashReports.setting(this, "version"));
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

    /* My Decks: deck files in and out through the system's file picker. */

    private static final int PICK_DECKS = 0x7d01;
    private static final int SAVE_DECK = 0x7d02;
    /** Far more than any zip of decks. */
    private static final int LARGEST_PICK = 32 * 1024 * 1024;

    private byte[] saving;

    private static native void nativeDeckPicked(byte[] name, byte[] bytes);

    private static native void nativeDeckPickDone();

    /** Called from the game thread; the answer arrives in nativeDeckPicked. */
    @SuppressWarnings("unused")
    public void pickDecks() {
        runOnUiThread(() -> {
            Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT)
                .addCategory(Intent.CATEGORY_OPENABLE)
                .setType("*/*")
                .putExtra(Intent.EXTRA_ALLOW_MULTIPLE, true);
            try {
                startActivityForResult(intent, PICK_DECKS);
            } catch (ActivityNotFoundException e) {
                nativeDeckPickDone();
            }
        });
    }

    /** Called from the game thread: the player says where `bytes` go. */
    @SuppressWarnings("unused")
    public void saveDeck(byte[] name, byte[] bytes) {
        String title = new String(name, StandardCharsets.UTF_8);
        runOnUiThread(() -> {
            saving = bytes;
            Intent intent = new Intent(Intent.ACTION_CREATE_DOCUMENT)
                .addCategory(Intent.CATEGORY_OPENABLE)
                .setType(title.endsWith(".zip") ? "application/zip" : "application/octet-stream")
                .putExtra(Intent.EXTRA_TITLE, title);
            try {
                startActivityForResult(intent, SAVE_DECK);
            } catch (ActivityNotFoundException e) {
                saving = null;
            }
        });
    }

    @Override
    protected void onActivityResult(int request, int result, Intent data) {
        if (request == PICK_DECKS) {
            List<Uri> chosen = new ArrayList<>();
            if (result == RESULT_OK && data != null) {
                ClipData several = data.getClipData();
                if (several != null) {
                    for (int i = 0; i < several.getItemCount(); i++) {
                        chosen.add(several.getItemAt(i).getUri());
                    }
                } else if (data.getData() != null) {
                    chosen.add(data.getData());
                }
            }
            new Thread(() -> readDecks(chosen), "Decks").start(); // a cloud file takes a while
        } else if (request == SAVE_DECK) {
            byte[] bytes = saving;
            saving = null;
            if (result == RESULT_OK && data != null && data.getData() != null && bytes != null) {
                try (OutputStream out = getContentResolver().openOutputStream(data.getData(), "wt")) {
                    out.write(bytes);
                } catch (IOException | RuntimeException e) {
                    android.util.Log.e("Shandalar", "Could not save the deck file", e);
                }
            }
        } else {
            super.onActivityResult(request, result, data);
        }
    }

    private void readDecks(List<Uri> chosen) {
        for (Uri uri : chosen) {
            try (InputStream in = getContentResolver().openInputStream(uri)) {
                ByteArrayOutputStream bytes = new ByteArrayOutputStream();
                byte[] buffer = new byte[64 * 1024];
                int read;
                while ((read = in.read(buffer)) > 0 && bytes.size() <= LARGEST_PICK) {
                    bytes.write(buffer, 0, read);
                }
                nativeDeckPicked(documentName(uri).getBytes(StandardCharsets.UTF_8), bytes.toByteArray());
            } catch (IOException | RuntimeException e) {
                android.util.Log.e("Shandalar", "Could not read a deck file", e);
            }
        }
        nativeDeckPickDone();
    }

    private String documentName(Uri uri) {
        try (Cursor cursor = getContentResolver().query(uri,
                new String[] {OpenableColumns.DISPLAY_NAME}, null, null, null)) {
            if (cursor != null && cursor.moveToFirst() && cursor.getString(0) != null) {
                return cursor.getString(0);
            }
        }
        String path = uri.getLastPathSegment();
        return path == null ? "deck" : path;
    }

    /** Called from the game thread with one item per line; waits for the player. -1 if cancelled. */
    @SuppressWarnings("unused")
    public int chooseItem(byte[] lines, int current) throws InterruptedException {
        String[] items = new String(lines, Charset.forName("windows-1252")).split("\n", -1);
        SynchronousQueue<String> answer = new SynchronousQueue<>();
        runOnUiThread(() -> askItem(items, current, answer));
        String chosen = waitForAnswer(answer);
        return chosen.isEmpty() ? -1 : Integer.parseInt(chosen);
    }

    private void askItem(String[] items, int current, SynchronousQueue<String> answer) {
        List<Integer> shown = new ArrayList<>();
        ArrayAdapter<String> adapter =
            new ArrayAdapter<>(this, android.R.layout.simple_list_item_single_choice);
        ListView list = new ListView(this);
        list.setChoiceMode(ListView.CHOICE_MODE_SINGLE);
        list.setFastScrollEnabled(true);
        list.setAdapter(adapter);
        Consumer<String> filter = text -> {
            String wanted = text.trim().toLowerCase(Locale.ROOT);
            List<String> labels = new ArrayList<>();
            shown.clear();
            for (int i = 0; i < items.length; i++) {
                if (items[i].toLowerCase(Locale.ROOT).contains(wanted)) {
                    shown.add(i);
                    labels.add(items[i].trim());
                }
            }
            adapter.setNotifyOnChange(false);
            adapter.clear();
            adapter.addAll(labels);
            adapter.notifyDataSetChanged();
            list.clearChoices();
            int position = shown.indexOf(current);
            if (position >= 0) {
                list.setItemChecked(position, true);
            }
            list.setSelection(wanted.isEmpty() ? Math.max(0, position - 1) : 0);
        };
        filter.accept("");

        // One row above the list: a phone's keyboard leaves little more.
        LinearLayout top = new LinearLayout(this);
        if (items.length > SEARCH_FROM) {
            EditText search = new EditText(this);
            search.setSingleLine(true);
            search.setHint(R.string.search);
            search.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
            // Landscape keyboards would otherwise cover the list with a text box of their own.
            search.setImeOptions(EditorInfo.IME_ACTION_DONE | EditorInfo.IME_FLAG_NO_EXTRACT_UI
                | EditorInfo.IME_FLAG_NO_FULLSCREEN);
            search.addTextChangedListener(new TextWatcher() {
                @Override
                public void beforeTextChanged(CharSequence s, int start, int count, int after) {
                }

                @Override
                public void onTextChanged(CharSequence s, int start, int before, int count) {
                    filter.accept(s.toString());
                }

                @Override
                public void afterTextChanged(Editable s) {
                }
            });
            top.addView(search, new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1));
            top.setFocusableInTouchMode(true); // no keyboard until the box is tapped
        } else {
            top.setGravity(Gravity.END);
        }
        Button cancel = new Button(this, null, android.R.attr.buttonBarButtonStyle);
        cancel.setText(android.R.string.cancel);
        top.addView(cancel);

        int margin = Math.round(16 * getResources().getDisplayMetrics().density);
        LinearLayout content = new LinearLayout(this);
        content.setOrientation(LinearLayout.VERTICAL);
        content.setPadding(margin, 0, margin, 0);
        content.addView(top);
        content.addView(list, new LinearLayout.LayoutParams(
            LinearLayout.LayoutParams.MATCH_PARENT, 0, 1));

        Dialog dialog = new Dialog(this, android.R.style.Theme_DeviceDefault_Dialog_NoActionBar);
        dialog.setContentView(content);
        dialog.setOnCancelListener(d -> reply(answer, ""));
        cancel.setOnClickListener(view -> dialog.cancel());
        list.setOnItemClickListener((parent, view, position, id) -> {
            reply(answer, String.valueOf(shown.get(position)));
            list.setOnItemClickListener(null); // only one answer
            dialog.dismiss();
        });
        Window window = dialog.getWindow();
        window.setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE);
        window.setLayout(getResources().getDisplayMetrics().widthPixels * 2 / 3,
            WindowManager.LayoutParams.MATCH_PARENT);
        dialog.show();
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
        String path = waitForAnswer(answer);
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
