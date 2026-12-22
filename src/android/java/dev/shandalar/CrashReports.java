package dev.shandalar;

import android.app.Activity;
import android.app.ActivityManager;
import android.app.AlertDialog;
import android.app.ApplicationExitInfo;
import android.content.ActivityNotFoundException;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Context;
import android.content.Intent;
import android.net.Uri;
import android.os.Build;
import android.os.Handler;
import android.text.InputType;
import android.util.DisplayMetrics;
import android.view.View;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import android.widget.Toast;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;
import java.util.Locale;
import java.util.Properties;
import java.util.regex.Matcher;
import java.util.regex.Pattern;
import org.json.JSONException;

/**
 * Problem reports. game_report.c writes them when a game crashes, GameActivity when one freezes
 * or the player asks. They wait in a folder until the player has seen them: nothing is sent before
 * the player agrees. They become GitHub issues if the app was built for that (README.md); otherwise
 * the player can only share the text.
 */
final class CrashReports {
    /** In an issue's text, before what the same problem has in common everywhere. */
    static final String ID = "Problem ID: ";
    private static final String ALWAYS = "always";
    private static final String CHECKED = "checked";
    private static final String[] LIBRARIES = {"libmagic-duel.so", "libshandalar.so"};
    /** Enough for any report; the player's comment comes on top. */
    private static final int MAX_BYTES = 64 * 1024;
    /** GitHub refuses longer addresses. */
    private static final int MAX_URL = 7000;

    private CrashReports() {
    }

    static File folder(Context context) {
        File folder = new File(context.getFilesDir(), "reports");
        folder.mkdirs();
        return folder;
    }

    static File lastState(Context context) {
        return new File(context.getCacheDir(), "last-state.txt");
    }

    /** An empty one, of kind "freeze" or "player"; "crash" ones come from the game itself. */
    static File newReport(Context context, String kind) {
        return new File(folder(context), kind + ".txt");
    }

    /** What the game was doing when the player left it for the launcher. */
    static File fromLastState(Context context) {
        File report = newReport(context, "player");
        report.delete();
        lastState(context).renameTo(report);
        return report;
    }

    /** Reports of earlier runs, one after the other. Then goes on with "next". */
    static void offerPending(Activity activity, Runnable next) {
        findClosedByAndroid(activity);
        File[] found = folder(activity).listFiles(
            file -> file.getName().equals("crash.txt") || file.getName().equals("freeze.txt"));
        if (found == null || found.length == 0) {
            next.run();
            return;
        }
        GitHub gitHub = new GitHub(activity);
        if (load(activity, ALWAYS).equals("true") && gitHub.login() != null) {
            for (File file : found) {
                send(activity, file, text(activity, file), "", false, sent -> { });
            }
            next.run();
            return;
        }
        ask(activity, found[0], () -> offerPending(activity, next));
    }

    /**
     * Shows the report until the player closes it. It can be sent as a ticket, shared, or both.
     * Deleted then, unless sending was tried and failed and it was not shared either.
     */
    static void ask(Activity activity, File report, Runnable next) {
        String kind = kind(report);
        GitHub gitHub = new GitHub(activity);
        int margin = Math.round(20 * activity.getResources().getDisplayMetrics().density);
        // Read now: sending moves the file away, and the report may still be shared then.
        String text = text(activity, report);
        boolean[] shared = new boolean[1]; // UI thread only, as is "failed"
        boolean[] failed = new boolean[1];

        EditText comment = new EditText(activity);
        comment.setHint(R.string.report_comment);
        TextView contents = new TextView(activity);
        contents.setText(text);
        contents.setTextIsSelectable(true);
        contents.setTextSize(12);
        contents.setVisibility(View.GONE);
        TextView show = link(activity, activity.getString(R.string.report_contents), () -> contents.setVisibility(
            contents.getVisibility() == View.GONE ? View.VISIBLE : View.GONE));
        CheckBox always = new CheckBox(activity);
        always.setText(R.string.report_always);
        always.setChecked(load(activity, ALWAYS).equals("true"));
        always.setOnCheckedChangeListener((box, checked) -> save(activity, ALWAYS, String.valueOf(checked)));
        TextView explain = new TextView(activity);
        explain.setText(gitHub.hasRepository() ? R.string.report_explain : R.string.report_explain_share);

        LinearLayout column = new LinearLayout(activity);
        column.setOrientation(LinearLayout.VERTICAL);
        column.setPadding(margin, margin / 2, margin, 0);
        column.addView(explain);
        column.addView(comment);
        if (gitHub.canSignIn() || gitHub.login() != null) {
            column.addView(always);
        }
        if (gitHub.login() != null) {
            TextView account = new TextView(activity);
            account.setPadding(0, margin / 2, 0, 0);
            account.setText(activity.getString(R.string.report_account, gitHub.login()));
            account.setOnClickListener(view -> {
                gitHub.signOut();
                account.setText(R.string.report_signed_out);
            });
            column.addView(account);
        }
        TextView browser = link(activity, activity.getString(R.string.report_browser),
            () -> openGitHub(activity, text, comment.getText().toString()));
        if (gitHub.hasRepository() && !gitHub.canSignIn() && gitHub.login() == null) {
            column.addView(browser);
        }
        column.addView(show);
        column.addView(contents);
        ScrollView scroll = new ScrollView(activity);
        scroll.addView(column);

        AlertDialog.Builder builder = new AlertDialog.Builder(activity)
            .setTitle(kind.equals("crash") ? R.string.report_crash
                : kind.equals("freeze") ? R.string.report_freeze : R.string.report_player)
            .setView(scroll)
            .setCancelable(false)
            .setNegativeButton(R.string.report_skip, (dialog, which) -> {
                if (!failed[0] || shared[0]) {
                    report.delete();
                }
                next.run();
            })
            .setNeutralButton(R.string.report_share, null);
        if (gitHub.hasRepository()) {
            builder.setPositiveButton(sendLabel(gitHub), null);
        }
        AlertDialog dialog = builder.show();
        Button close = dialog.getButton(AlertDialog.BUTTON_NEGATIVE);
        // Set after show(), these buttons leave the dialog open, so that both can be used.
        dialog.getButton(AlertDialog.BUTTON_NEUTRAL).setOnClickListener(view -> {
            share(activity, text, comment.getText().toString());
            shared[0] = true;
            close.setText(R.string.report_done);
        });
        if (gitHub.hasRepository()) {
            Button ticket = dialog.getButton(AlertDialog.BUTTON_POSITIVE);
            ticket.setOnClickListener(view -> signedIn(activity, gitHub, () -> {
                ticket.setEnabled(false);
                send(activity, report, text, comment.getText().toString(), true, sent -> {
                    failed[0] = !sent;
                    if (sent) {
                        ticket.setText(R.string.report_ticket_sent);
                        browser.setVisibility(View.GONE); // it would file the report twice
                        close.setText(R.string.report_done);
                    } else {
                        ticket.setText(sendLabel(gitHub)); // signed out, maybe
                        ticket.setEnabled(true);
                    }
                });
            }));
        }
    }

    private static int sendLabel(GitHub gitHub) {
        return gitHub.login() != null ? R.string.report_send
            : gitHub.canSignIn() ? R.string.report_sign_in : R.string.report_add_token;
    }

    private static TextView link(Activity activity, String label, Runnable click) {
        TextView link = new TextView(activity);
        link.setText(label);
        link.setPaintFlags(link.getPaintFlags() | android.graphics.Paint.UNDERLINE_TEXT_FLAG);
        int space = Math.round(10 * activity.getResources().getDisplayMetrics().density);
        link.setPadding(0, space, 0, space);
        link.setOnClickListener(view -> click.run());
        return link;
    }

    // ---- What is in a report --------------------------------------------------

    private static String kind(File report) {
        String name = report.getName();
        return name.startsWith("crash") ? "crash" : name.startsWith("freeze") ? "freeze" : "player";
    }

    /** Everything that would be sent, without the player's comment. */
    private static String text(Context context, File report) {
        DisplayMetrics display = context.getResources().getDisplayMetrics();
        String details = read(report).replaceFirst("^kind: .*\n", "");
        String version = setting(context, "version");
        // The app may have been updated since; then the addresses are for another library.
        if (!details.startsWith("version: ") || details.startsWith("version: " + version + "\n")) {
            details = withNames(context, details);
        }
        if (!details.startsWith("version: ")) {
            details = "version: " + version + "\n" + details;
        }
        return "kind: " + kind(report) + "\n"
            + "device: " + Build.MANUFACTURER + " " + Build.MODEL + ", " + Build.SUPPORTED_ABIS[0] + "\n"
            + "android: " + Build.VERSION.RELEASE + " (" + Build.VERSION.SDK_INT + ")\n"
            + "screen: " + display.widthPixels + "x" + display.heightPixels + ", " + display.densityDpi + " dpi\n"
            + stuckIn(details);
    }

    /** Adds the names of the game's functions to its addresses. */
    private static String withNames(Context context, String details) {
        String[] lines = details.split("\n", -1);
        for (String library : LIBRARIES) {
            List<Integer> places = new ArrayList<>();
            for (int i = 0; i < lines.length; i++) {
                if (lines[i].startsWith(library + "+0x")) {
                    places.add(i);
                }
            }
            long[] addresses = new long[places.size()];
            for (int i = 0; i < addresses.length; i++) {
                int line = places.get(i);
                addresses[i] = Long.parseLong(lines[line].substring(library.length() + 3), 16);
                if (!lines[line - 1].equals("stack:")) {
                    addresses[i]--; // it returns to after the call, maybe to another function
                }
            }
            if (addresses.length == 0) {
                continue;
            }
            String[] names = FunctionNames.find(
                new File(context.getApplicationInfo().nativeLibraryDir, library), addresses);
            for (int i = 0; i < names.length; i++) {
                if (names[i] != null) {
                    lines[places.get(i)] += " " + names[i];
                }
            }
        }
        return String.join("\n", lines);
    }

    /**
     * A frozen game was looked at several times. What it is stuck in is what all of these have in
     * common; what that calls differs by chance. Keeps the first and adds that.
     */
    private static String stuckIn(String details) {
        String[] samples = details.split("(?m)^sample:\n");
        if (samples.length < 2) {
            return details;
        }
        List<String> common = null;
        for (String sample : samples) {
            List<String> names = functions(sample);
            Collections.reverse(names); // from main() on
            if (common == null) {
                common = names;
            }
            int same = 0;
            while (same < common.size() && same < names.size() && common.get(same).equals(names.get(same))) {
                same++;
            }
            common = new ArrayList<>(common.subList(0, same));
        }
        Collections.reverse(common);
        return common.isEmpty() ? samples[0]
            : samples[0].replaceFirst("(?m)^stack:$", Matcher.quoteReplacement(
                "stuck in: " + String.join(" < ", common.subList(0, Math.min(3, common.size()))) + "\nstack:"));
    }

    /** The game's functions on a report's stack, the innermost first. */
    private static List<String> functions(String details) {
        List<String> names = new ArrayList<>();
        int stack = details.indexOf("stack:\n");
        for (String line : stack < 0 ? new String[0] : details.substring(stack + 7).split("\n")) {
            if (!line.contains("+0x") && !line.equals("?")) {
                break;
            }
            for (String library : LIBRARIES) {
                int name = line.indexOf(' ');
                // The first two lines are often the same function.
                if (line.startsWith(library) && name > 0
                    && (names.isEmpty() || !names.get(names.size() - 1).equals(line.substring(name + 1)))) {
                    names.add(line.substring(name + 1));
                }
            }
        }
        return names;
    }

    /** The last thing the game itself complained about, if that ended it. */
    private static String complaint(String text) {
        Matcher note = Pattern.compile("(?m)^note: (Assertion failed: .*)$").matcher(text);
        String last = "";
        while (note.find()) {
            last = note.group(1);
        }
        return text.startsWith("kind: crash") && text.contains("\nsignal: 6\n") ? last : "";
    }

    private static String line(String text, String name) {
        Matcher line = Pattern.compile("(?m)^" + name + ": (.*)$").matcher(text);
        return line.find() ? line.group(1) : "";
    }

    /** What makes it this problem, in words that stay the same in other versions; "" if unknown. */
    private static String problem(String text) {
        if (text.startsWith("kind: player")) {
            return ""; // the same place may trouble players in many ways
        }
        if (!complaint(text).isEmpty()) {
            return complaint(text).replaceAll(":\\d+", "");
        }
        if (text.startsWith("kind: freeze") && !line(text, "stuck in").isEmpty()) {
            return "stuck in " + line(text, "stuck in");
        }
        List<String> names = functions(text);
        if (!names.isEmpty()) {
            return String.join(" < ", names.subList(0, Math.min(3, names.size())));
        }
        return line(text, "closed by Android").replaceAll(",.*", "");
    }

    private static String title(String text) {
        String kind = text.startsWith("kind: crash") ? "Crash" : text.startsWith("kind: freeze") ? "Freeze" : "Problem";
        String problem = problem(text);
        if (problem.isEmpty()) {
            return kind + " report";
        }
        if (complaint(text).isEmpty()) {
            problem = "in " + problem.replaceFirst("^stuck in ", "").replaceAll(" < .*", "");
        }
        return kind + " " + (problem.length() <= 90 ? problem : problem.substring(0, 89) + "…");
    }

    private static String id(String text) {
        String problem = problem(text);
        if (problem.isEmpty()) {
            return "";
        }
        try {
            byte[] hash = MessageDigest.getInstance("SHA-256")
                .digest((line(text, "kind") + " " + problem).getBytes(StandardCharsets.UTF_8));
            StringBuilder hex = new StringBuilder();
            for (int i = 0; i < 6; i++) {
                hex.append(String.format(Locale.ROOT, "%02x", hash[i]));
            }
            return hex.toString();
        } catch (NoSuchAlgorithmException e) {
            return "";
        }
    }

    private static String body(String text, String comment) {
        String id = id(text);
        return (comment.trim().isEmpty() ? "" : comment.trim() + "\n\n")
            + "```\n" + text.replace("```", "'''") + (text.endsWith("\n") ? "" : "\n") + "```\n"
            + (id.isEmpty() ? "" : "\n" + ID + id + "\n");
    }

    // ---- Sending --------------------------------------------------------------

    /** Runs "then" when the player is signed in, asking them to if necessary. */
    private static void signedIn(Activity activity, GitHub gitHub, Runnable then) {
        if (gitHub.login() != null) {
            then.run();
            return;
        }
        if (!gitHub.canSignIn()) {
            askForToken(activity, gitHub, then);
            return;
        }
        AlertDialog dialog = new AlertDialog.Builder(activity)
            .setTitle(R.string.sign_in_title)
            .setMessage(R.string.sign_in_wait)
            .setCancelable(false)
            .setNegativeButton(android.R.string.cancel, null)
            .setPositiveButton(R.string.sign_in_open, null)
            .show();
        dialog.getButton(AlertDialog.BUTTON_POSITIVE).setEnabled(false);
        Thread[] signingIn = new Thread[1];
        boolean[] gone = new boolean[1]; // UI thread only
        dialog.getButton(AlertDialog.BUTTON_NEGATIVE).setOnClickListener(view -> {
            gone[0] = true;
            signingIn[0].interrupt();
            dialog.dismiss();
        });
        signingIn[0] = new Thread(() -> {
            boolean done = false;
            try {
                GitHub.SignIn signIn = gitHub.startSignIn();
                activity.runOnUiThread(() -> {
                    dialog.setMessage(activity.getString(R.string.sign_in_message, signIn.code));
                    // Stays open: the player comes back to it.
                    dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(view -> {
                        activity.getSystemService(ClipboardManager.class)
                            .setPrimaryClip(ClipData.newPlainText("GitHub", signIn.code));
                        start(activity, new Intent(Intent.ACTION_VIEW, Uri.parse(signIn.page)));
                    });
                    dialog.getButton(AlertDialog.BUTTON_POSITIVE).setEnabled(true);
                });
                done = gitHub.finishSignIn(signIn);
            } catch (IOException | JSONException e) {
                // No network, or GitHub has trouble.
            } catch (InterruptedException e) {
                return;
            }
            boolean signedIn = done;
            activity.runOnUiThread(() -> {
                if (gone[0] || activity.isDestroyed()) {
                    return;
                }
                dialog.dismiss();
                if (signedIn) {
                    then.run();
                } else {
                    Toast.makeText(activity, R.string.sign_in_failed, Toast.LENGTH_LONG).show();
                }
            });
        }, "Sign in");
        signingIn[0].start();
    }

    /** Without a GitHub App to sign in with: the player pastes a token of their own. */
    private static void askForToken(Activity activity, GitHub gitHub, Runnable then) {
        int margin = Math.round(20 * activity.getResources().getDisplayMetrics().density);
        TextView explain = new TextView(activity);
        explain.setText(activity.getString(R.string.token_message, gitHub.repository()));
        EditText field = new EditText(activity);
        field.setHint(R.string.token_hint);
        field.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_PASSWORD
            | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);

        LinearLayout column = new LinearLayout(activity);
        column.setOrientation(LinearLayout.VERTICAL);
        column.setPadding(margin, margin / 2, margin, 0);
        column.addView(explain);
        for (boolean fine : new boolean[] {true, false}) {
            column.addView(link(activity, activity.getString(fine ? R.string.token_fine : R.string.token_classic),
                () -> start(activity, new Intent(Intent.ACTION_VIEW, Uri.parse(gitHub.tokenPage(fine))))));
        }
        column.addView(field);
        ScrollView scroll = new ScrollView(activity);
        scroll.addView(column);

        AlertDialog dialog = new AlertDialog.Builder(activity)
            .setTitle(R.string.token_title)
            .setView(scroll)
            .setCancelable(false)
            .setNegativeButton(android.R.string.cancel, null)
            .setPositiveButton(R.string.token_save, null)
            .show();
        Button keep = dialog.getButton(AlertDialog.BUTTON_POSITIVE);
        keep.setOnClickListener(view -> {
            String token = field.getText().toString().trim();
            if (token.isEmpty()) {
                return;
            }
            keep.setEnabled(false);
            new Thread(() -> {
                String name = null;
                try {
                    name = gitHub.useToken(token);
                } catch (IOException | JSONException | IllegalArgumentException e) {
                    // No network, or not something that can be a token.
                }
                boolean taken = name != null;
                activity.runOnUiThread(() -> {
                    if (activity.isDestroyed() || !dialog.isShowing()) {
                        return;
                    }
                    if (taken) {
                        dialog.dismiss();
                        then.run();
                    } else {
                        keep.setEnabled(true);
                        Toast.makeText(activity, R.string.token_failed, Toast.LENGTH_LONG).show();
                    }
                });
            }, "Token").start();
        });
    }

    /** What became of a ticket, told on the UI thread. */
    private interface Sent {
        void done(boolean sent);
    }

    private static void send(Context activity, File report, String text, String comment, boolean tell, Sent after) {
        Context context = activity.getApplicationContext();
        // Out of the way, so that the next crash does not overwrite it.
        File sending = new File(report.getParentFile(), report.getName() + ".sending");
        sending.delete();
        report.renameTo(sending);
        Handler main = new Handler(context.getMainLooper());
        new Thread(() -> {
            String message;
            boolean sent = false;
            GitHub gitHub = new GitHub(context);
            try {
                GitHub.Result result = gitHub.file(title(text), body(text, comment), id(text),
                    line(text, "version"), !comment.trim().isEmpty());
                message = context.getString(result == GitHub.Result.NEW ? R.string.report_sent : R.string.report_known);
                sent = true;
                sending.delete();
            } catch (GitHub.Refused e) {
                gitHub.signOut(); // so that another token can be given
                message = context.getString(R.string.report_refused, gitHub.repository());
            } catch (IOException | JSONException | GitHub.SignInNeeded e) {
                message = context.getString(R.string.report_not_sent);
            }
            if (!sent && !report.exists()) {
                sending.renameTo(report);
            }
            String answer = message;
            boolean done = sent;
            main.post(() -> {
                if (tell) {
                    Toast.makeText(context, answer, Toast.LENGTH_LONG).show();
                }
                after.done(done);
            });
        }, "Report").start();
    }

    /** Without signing in here: GitHub's own pages, which ask for it. */
    private static void openGitHub(Activity activity, String all, String comment) {
        GitHub gitHub = new GitHub(activity);
        new Thread(() -> {
            String page = gitHub.findPage(id(all));
            for (String text = all; page == null || page.length() > MAX_URL;
                    text = text.substring(0, text.length() * 9 / 10)) {
                page = gitHub.newPage(title(all), body(text, comment).replaceAll(ID + ".*", ID + id(all)));
            }
            Uri address = Uri.parse(page);
            activity.runOnUiThread(() -> start(activity, new Intent(Intent.ACTION_VIEW, address)));
        }, "Report").start();
    }

    private static void share(Activity activity, String text, String comment) {
        start(activity, Intent.createChooser(new Intent(Intent.ACTION_SEND)
            .setType("text/plain")
            .putExtra(Intent.EXTRA_SUBJECT, title(text))
            .putExtra(Intent.EXTRA_TEXT, body(text, comment)), null));
    }

    private static void start(Activity activity, Intent intent) {
        try {
            activity.startActivity(intent);
        } catch (ActivityNotFoundException e) {
            Toast.makeText(activity, R.string.report_nowhere, Toast.LENGTH_LONG).show();
        }
    }

    // ---- Crashes the game could not write down --------------------------------

    /** Errors in our Java code, and games Android itself closed while they were in front. */
    private static void findClosedByAndroid(Context context) {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.R) {
            return;
        }
        ActivityManager manager = context.getSystemService(ActivityManager.class);
        String before = load(context, CHECKED);
        long checked = before.isEmpty() ? 0 : Long.parseLong(before);
        save(context, CHECKED, String.valueOf(System.currentTimeMillis()));
        File report = new File(folder(context), "crash.txt");
        if (checked == 0 || report.exists()) {
            return; // the first start, or the game's own report says more
        }
        for (ApplicationExitInfo exit : manager.getHistoricalProcessExitReasons(null, 0, 5)) {
            int reason = exit.getReason();
            boolean front = exit.getImportance() <= ActivityManager.RunningAppProcessInfo.IMPORTANCE_FOREGROUND;
            if (exit.getTimestamp() > checked && exit.getProcessName().contains(":")
                && (reason == ApplicationExitInfo.REASON_CRASH
                    || reason == ApplicationExitInfo.REASON_CRASH_NATIVE
                    || front && (reason == ApplicationExitInfo.REASON_LOW_MEMORY
                        || reason == ApplicationExitInfo.REASON_ANR))) {
                write(report, "kind: crash\nclosed by Android: reason " + reason + ", status " + exit.getStatus()
                    + ", memory " + exit.getRss() / 1024 + " MB\n");
                return;
            }
        }
    }

    // ---- Files ----------------------------------------------------------------

    /** What is remembered: not in SharedPreferences, as the games' processes would not see changes. */
    private static File memory(Context context) {
        return new File(folder(context), "settings.properties");
    }

    private static Properties remembered(Context context) {
        Properties settings = new Properties();
        try (InputStream in = new FileInputStream(memory(context))) {
            settings.load(in);
        } catch (IOException | IllegalArgumentException e) {
            // Nothing yet.
        }
        return settings;
    }

    static String load(Context context, String name) {
        return remembered(context).getProperty(name, "");
    }

    static synchronized void save(Context context, String... namesAndValues) {
        Properties settings = remembered(context);
        for (int i = 0; i < namesAndValues.length; i += 2) {
            settings.setProperty(namesAndValues[i], namesAndValues[i + 1]);
        }
        File part = new File(folder(context), "settings.part");
        try (OutputStream out = new FileOutputStream(part)) {
            settings.store(out, null);
        } catch (IOException e) {
            return;
        }
        part.renameTo(memory(context));
    }

    /** Set when the app was built. */
    static String setting(Context context, String name) {
        Properties settings = new Properties();
        try (InputStream in = context.getAssets().open("report.properties")) {
            settings.load(in);
        } catch (IOException e) {
            return "";
        }
        return settings.getProperty(name, "").trim();
    }

    /** Another look at a frozen game: only its stack. */
    static void addSample(File report, File sample) {
        Matcher stack = Pattern.compile("(?m)^stack:\n(?:.*\\+0x.*\n|\\?\n)*").matcher(read(sample));
        if (stack.find() && report.exists()) {
            try (OutputStream out = new FileOutputStream(report, true)) {
                out.write(("sample:\n" + stack.group()).getBytes(StandardCharsets.UTF_8));
            } catch (IOException e) {
                // One less, then.
            }
        }
    }

    private static String read(File file) {
        ByteArrayOutputStream bytes = new ByteArrayOutputStream();
        try (InputStream in = new FileInputStream(file)) {
            byte[] buffer = new byte[4096];
            int count;
            while (bytes.size() < MAX_BYTES && (count = in.read(buffer)) > 0) {
                bytes.write(buffer, 0, count);
            }
        } catch (IOException e) {
            return "the game was not running\n";
        }
        byte[] content = bytes.toByteArray();
        return new String(Arrays.copyOf(content, Math.min(content.length, MAX_BYTES)), StandardCharsets.UTF_8);
    }

    private static void write(File file, String text) {
        try (OutputStream out = new FileOutputStream(file)) {
            out.write(text.getBytes(StandardCharsets.UTF_8));
        } catch (IOException e) {
            file.delete();
        }
    }
}
