package dev.shandalar;

import android.app.Activity;
import android.content.ActivityNotFoundException;
import android.content.Intent;
import android.net.Uri;
import android.os.Bundle;
import android.view.Gravity;
import android.view.View;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.ScrollView;
import android.widget.TextView;
import java.io.IOException;
import java.io.InputStream;

/** The launcher icons' target: starts the game, after unpacking or asking for its data. */
public final class SetupActivity extends Activity {
    /** Start Shandalar rather than Magic Duel, when not started by an icon. */
    static final String ADVENTURE = "dev.shandalar.ADVENTURE";
    private static final String REPORT = "dev.shandalar.REPORT";
    private static final int PICK_ZIP = 1;
    private static final Object INSTALLING = new Object();
    private TextView message;
    private ProgressBar bar;
    private Button button;
    private boolean bundled;

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        if (REPORT.equals(getIntent().getAction())) { // the icon's "Report a problem"
            CrashReports.ask(this, CrashReports.fromLastState(this), this::finish);
            return;
        }
        CrashReports.offerPending(this, this::setUp);
    }

    private void setUp() {
        if (isDestroyed()) {
            return;
        }
        bundled = GameData.hasNewBundle(this);
        if (!bundled && GameData.isInstalled(this)) {
            startGame();
            return;
        }
        int space = Math.round(24 * getResources().getDisplayMetrics().density);
        LinearLayout column = new LinearLayout(this);
        column.setOrientation(LinearLayout.VERTICAL);
        column.setGravity(Gravity.CENTER);
        column.setPadding(space, space, space, space);
        message = new TextView(this);
        message.setTextSize(18);
        message.setText(R.string.need_data);
        column.addView(message);
        bar = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        bar.setVisibility(View.INVISIBLE);
        LinearLayout.LayoutParams wide = new LinearLayout.LayoutParams(
            LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        wide.topMargin = space;
        column.addView(bar, wide);
        button = new Button(this);
        button.setText(bundled ? R.string.try_again : R.string.choose_zip);
        button.setOnClickListener(view -> {
            if (bundled) {
                install(null);
            } else {
                chooseZip();
            }
        });
        LinearLayout.LayoutParams layout = new LinearLayout.LayoutParams(
            LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        layout.topMargin = space;
        layout.gravity = Gravity.CENTER_HORIZONTAL;
        column.addView(button, layout);
        ScrollView scroll = new ScrollView(this);
        scroll.setFillViewport(true);
        scroll.setFitsSystemWindows(true);
        scroll.addView(column);
        setContentView(scroll);
        if (bundled) {
            install(null);
        }
    }

    private void startGame() {
        boolean adventure = getIntent().getBooleanExtra(ADVENTURE, false)
            || getIntent().getComponent() != null
            && getIntent().getComponent().getClassName().endsWith("ShandalarLauncher");
        startActivity(new Intent(this, adventure ? ShandalarActivity.class : DuelActivity.class));
        finish();
    }

    private void chooseZip() {
        Intent pick = new Intent(Intent.ACTION_OPEN_DOCUMENT)
            .addCategory(Intent.CATEGORY_OPENABLE)
            .setType("*/*")
            .putExtra(Intent.EXTRA_MIME_TYPES, new String[] {
                "application/zip", "application/x-zip-compressed", "application/octet-stream"});
        try {
            startActivityForResult(pick, PICK_ZIP);
        } catch (ActivityNotFoundException e) {
            message.setText(R.string.no_file_picker);
        }
    }

    @Override
    protected void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        if (request == PICK_ZIP && result == RESULT_OK && data != null && data.getData() != null) {
            install(data.getData());
        }
    }

    /** Null for the data inside the APK. */
    private void install(Uri zip) {
        button.setEnabled(false);
        button.setVisibility(zip == null ? View.INVISIBLE : View.VISIBLE);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        message.setText(zip == null ? R.string.unpacking : R.string.copying);
        bar.setIndeterminate(true);
        bar.setVisibility(View.VISIBLE);
        new Thread(() -> {
            String error = null;
            synchronized (INSTALLING) { // the other icon may have started one already
                try {
                    if (zip != null) {
                        try (InputStream source = getContentResolver().openInputStream(zip)) {
                            if (source == null) {
                                throw new IOException("Cannot open the file");
                            }
                            GameData.installZip(this, source, this::showProgress);
                        }
                    } else if (GameData.hasNewBundle(this)) {
                        GameData.installBundle(this, this::showProgress);
                    }
                } catch (IOException | RuntimeException e) {
                    error = e.getMessage() != null ? e.getMessage() : e.toString();
                }
            }
            String failure = error;
            runOnUiThread(() -> {
                getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
                bar.setVisibility(View.INVISIBLE);
                if (isDestroyed()) {
                    return;
                }
                if (failure == null) {
                    startGame();
                } else {
                    message.setText(getString(R.string.copy_failed, failure));
                    button.setVisibility(View.VISIBLE);
                    button.setEnabled(true);
                }
            });
        }, "GameData").start();
    }

    private void showProgress(int count, int total) {
        runOnUiThread(() -> {
            if (total > 0) {
                bar.setIndeterminate(false);
                bar.setMax(total);
                bar.setProgress(count);
            } else {
                message.setText(getString(R.string.copied, count));
            }
        });
    }
}
