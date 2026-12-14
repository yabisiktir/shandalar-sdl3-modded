package dev.shandalar;

import android.app.AlertDialog;
import android.app.Dialog;
import android.content.Intent;
import android.os.Bundle;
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
import java.io.File;
import java.nio.charset.Charset;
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

    protected abstract String gameLibrary();

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        if (mLayout != null) { // null if SDL could not start
            zoom = new PinchZoom(mLayout);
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

    /** Called from the game thread with one item per line; waits for the player. -1 if cancelled. */
    @SuppressWarnings("unused")
    public int chooseItem(byte[] lines, int current) throws InterruptedException {
        String[] items = new String(lines, Charset.forName("windows-1252")).split("\n", -1);
        SynchronousQueue<String> answer = new SynchronousQueue<>();
        runOnUiThread(() -> askItem(items, current, answer));
        String chosen = answer.take();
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
