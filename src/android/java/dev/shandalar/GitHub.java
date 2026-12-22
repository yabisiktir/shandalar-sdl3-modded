package dev.shandalar;

import android.content.Context;
import android.net.Uri;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

/**
 * Files problem reports as issues, in the name of the player. With a GitHub App set up (REPORTS.md)
 * the player signs in to GitHub in the browser ("device flow"), and what this app gets is a token
 * that can only write issues, and only in the repository where the App is installed. Without one,
 * the player pastes a token of their own. This app never sees a password.
 * Everything here waits for the network; not for the UI thread.
 */
final class GitHub {
    enum Result { NEW, COMMENT, REACTION }

    /** The player has to sign in, for the first time or again. */
    static final class SignInNeeded extends Exception {
        SignInNeeded() {
            super("Not signed in");
        }
    }

    /** A write GitHub turned down: most likely a token without the permission. */
    static final class Refused extends IOException {
        Refused(int status) {
            super("GitHub: " + status);
        }
    }

    static final class SignIn {
        String code;
        String page;
        private String device;
        private long interval;
        private long until;
    }

    private static final String TOKEN = "token";
    private static final String REFRESH = "refresh";
    private static final String LOGIN = "login";

    private final Context context;
    private final String repository;
    private final String client;
    private final String site;
    private final String api;

    GitHub(Context context) {
        this.context = context.getApplicationContext();
        repository = CrashReports.setting(context, "repository");
        client = CrashReports.setting(context, "client");
        String test = CrashReports.setting(context, "server");
        site = test.isEmpty() ? "https://github.com" : test;
        api = test.isEmpty() ? "https://api.github.com" : test;
    }

    boolean hasRepository() {
        return !repository.isEmpty();
    }

    boolean canSignIn() {
        return hasRepository() && !client.isEmpty();
    }

    String repository() {
        return repository;
    }

    /** Null if not signed in. */
    String login() {
        return hasRepository() && !CrashReports.load(context, TOKEN).isEmpty()
            ? CrashReports.load(context, LOGIN) : null;
    }

    /** GitHub's page for making a token. */
    String tokenPage(boolean fineGrained) {
        return site + (fineGrained ? "/settings/personal-access-tokens/new"
            : "/settings/tokens/new?scopes=public_repo&description=Shandalar%20reports");
    }

    /** Keeps a token the player made. Their name, or null if GitHub does not take the token. */
    String useToken(String token) throws IOException, JSONException {
        HttpURLConnection connection = open(api + "/user", "GET");
        try {
            connection.setRequestProperty("Accept", "application/vnd.github+json");
            connection.setRequestProperty("Authorization", "Bearer " + token);
            if (connection.getResponseCode() != 200) {
                return null;
            }
            String name = new JSONObject(read(connection.getInputStream())).getString("login");
            CrashReports.save(context, TOKEN, token, REFRESH, "", LOGIN, name);
            return name;
        } finally {
            connection.disconnect();
        }
    }

    void signOut() {
        CrashReports.save(context, TOKEN, "", REFRESH, "", LOGIN, "");
    }

    // ---- Signing in -----------------------------------------------------------

    SignIn startSignIn() throws IOException, JSONException {
        JSONObject answer = new JSONObject(form("/login/device/code", "client_id", client));
        SignIn signIn = new SignIn();
        signIn.code = answer.getString("user_code");
        signIn.device = answer.getString("device_code");
        signIn.interval = Math.max(1, answer.optInt("interval", 5)) * 1000L;
        signIn.until = System.currentTimeMillis() + answer.optInt("expires_in", 900) * 1000L;
        signIn.page = site + "/login/device"; // not one from the answer: the player trusts it
        return signIn;
    }

    /** Waits for the player to enter the code. False if they refuse or take too long. */
    boolean finishSignIn(SignIn signIn) throws InterruptedException {
        while (System.currentTimeMillis() < signIn.until) {
            Thread.sleep(signIn.interval);
            try {
                JSONObject answer = new JSONObject(form("/login/oauth/access_token", "client_id", client,
                    "device_code", signIn.device, "grant_type", "urn:ietf:params:oauth:grant-type:device_code"));
                if (answer.has("access_token")) {
                    keep(answer);
                    CrashReports.save(context, LOGIN, new JSONObject(request("GET", "/user", null)).getString("login"));
                    return true;
                }
                String error = answer.optString("error");
                if (error.equals("slow_down")) {
                    signIn.interval += 5000;
                } else if (!error.equals("authorization_pending")) {
                    return false;
                }
            } catch (IOException e) {
                // No network for a moment; usual when switching to the browser and back.
            } catch (JSONException | SignInNeeded e) {
                return false;
            }
        }
        return false;
    }

    private void keep(JSONObject answer) throws JSONException {
        CrashReports.save(context, TOKEN, answer.getString("access_token"), REFRESH, answer.optString("refresh_token"));
    }

    /** Tokens last some hours; a newer one needs no secret when signed in by device flow. */
    private boolean renew() throws IOException {
        String refresh = CrashReports.load(context, REFRESH);
        if (refresh.isEmpty()) {
            return false;
        }
        try {
            JSONObject answer = new JSONObject(form("/login/oauth/access_token", "client_id", client,
                "grant_type", "refresh_token", "refresh_token", refresh));
            if (!answer.has("access_token")) {
                return false;
            }
            keep(answer);
            return true;
        } catch (JSONException e) {
            return false;
        }
    }

    // ---- Reports --------------------------------------------------------------

    /**
     * One issue for one problem. If it has one, which may be closed: a comment if that says
     * something new, otherwise a thumbs-up, so that the issue shows how many have the problem.
     */
    Result file(String title, String body, String id, String version, boolean playerWrote)
            throws IOException, JSONException, SignInNeeded {
        String issues = "/repos/" + repository + "/issues";
        JSONObject known = find(id, 0);
        if (known == null) {
            JSONObject mine = new JSONObject(request("POST", issues,
                new JSONObject().put("title", title).put("body", body)));
            // Someone with the same problem may have been as quick.
            JSONObject first = find(id, mine.getInt("number"));
            if (first == null) {
                return Result.NEW;
            }
            request("PATCH", issues + "/" + mine.getInt("number"),
                new JSONObject().put("state", "closed").put("state_reason", "not_planned"));
            known = first;
        }
        String issue = issues + "/" + known.getInt("number");
        if (playerWrote || !mentions(issue, known, "version: " + version)) {
            request("POST", issue + "/comments", new JSONObject().put("body", body));
            return Result.COMMENT;
        }
        request("POST", issue + "/reactions", new JSONObject().put("content", "+1"));
        return Result.REACTION;
    }

    /** The page for this problem, or null. Also without signing in. */
    String findPage(String id) {
        try {
            JSONObject known = find(id, 0);
            return known == null ? null : site + "/" + repository + "/issues/" + known.getInt("number");
        } catch (IOException | JSONException | SignInNeeded e) {
            return null;
        }
    }

    String newPage(String title, String body) {
        return site + "/" + repository + "/issues/new?title=" + Uri.encode(title) + "&body=" + Uri.encode(body);
    }

    /** The oldest issue about a problem; only those before an issue unless that is 0. */
    private JSONObject find(String id, int before) throws IOException, JSONException, SignInNeeded {
        if (id.isEmpty()) {
            return null;
        }
        // The search knows all issues, but new ones only after a while; the list knows those.
        JSONObject found = oldest(new JSONArray(request("GET", "/repos/" + repository
            + "/issues?state=all&sort=created&direction=desc&per_page=100", null)), id, before, null);
        String search;
        try {
            search = request("GET", "/search/issues?per_page=100&q="
                + Uri.encode("repo:" + repository + " is:issue in:body \"" + id + "\""), null);
        } catch (IOException e) {
            return found; // it has limits of its own; the list has to do
        }
        return oldest(new JSONObject(search).getJSONArray("items"), id, before, found);
    }

    private static JSONObject oldest(JSONArray issues, String id, int before, JSONObject found) throws JSONException {
        for (int i = 0; i < issues.length(); i++) {
            JSONObject issue = issues.getJSONObject(i);
            int number = issue.getInt("number");
            if (!issue.has("pull_request") && issue.optString("body").contains(CrashReports.ID + id)
                && (before == 0 || number < before) && (found == null || number < found.getInt("number"))) {
                found = issue;
            }
        }
        return found;
    }

    private boolean mentions(String issue, JSONObject known, String text) throws IOException, JSONException, SignInNeeded {
        if (known.optString("body").contains(text + "\n")) {
            return true;
        }
        JSONArray comments = new JSONArray(request("GET", issue + "/comments?per_page=100", null));
        for (int i = 0; i < comments.length(); i++) {
            if (comments.getJSONObject(i).optString("body").contains(text + "\n")) {
                return true;
            }
        }
        return comments.length() >= 100; // enough said
    }

    // ---- HTTP -----------------------------------------------------------------

    private String request(String method, String path, JSONObject body) throws IOException, SignInNeeded {
        for (boolean renewed = false; ; renewed = true) {
            String token = CrashReports.load(context, TOKEN);
            if (token.isEmpty() && !method.equals("GET")) {
                throw new SignInNeeded();
            }
            HttpURLConnection connection = open(api + path, method);
            connection.setRequestProperty("Accept", "application/vnd.github+json");
            connection.setRequestProperty("X-GitHub-Api-Version", "2022-11-28");
            if (!token.isEmpty()) {
                connection.setRequestProperty("Authorization", "Bearer " + token);
            }
            try {
                if (body != null) {
                    write(connection, "application/json", body.toString());
                }
                int status = connection.getResponseCode();
                if (status == 401 && !token.isEmpty()) {
                    if (renewed || !renew()) {
                        signOut();
                        throw new SignInNeeded();
                    }
                    continue;
                }
                if (!method.equals("GET") && (status == 403 || status == 404)) {
                    throw new Refused(status);
                }
                if (status / 100 != 2) {
                    throw new IOException("GitHub: " + status);
                }
                return read(connection.getInputStream());
            } finally {
                connection.disconnect();
            }
        }
    }

    private String form(String path, String... fields) throws IOException {
        StringBuilder body = new StringBuilder();
        for (int i = 0; i < fields.length; i += 2) {
            body.append(i == 0 ? "" : "&").append(fields[i]).append('=').append(Uri.encode(fields[i + 1]));
        }
        HttpURLConnection connection = open(site + path, "POST");
        connection.setRequestProperty("Accept", "application/json");
        try {
            write(connection, "application/x-www-form-urlencoded", body.toString());
            if (connection.getResponseCode() / 100 != 2) {
                throw new IOException("GitHub: " + connection.getResponseCode());
            }
            return read(connection.getInputStream());
        } finally {
            connection.disconnect();
        }
    }

    private static HttpURLConnection open(String address, String method) throws IOException {
        HttpURLConnection connection = (HttpURLConnection) new URL(address).openConnection();
        connection.setConnectTimeout(15_000);
        connection.setReadTimeout(30_000);
        connection.setInstanceFollowRedirects(false); // the token stays with GitHub
        connection.setRequestProperty("User-Agent", "shandalar");
        connection.setRequestMethod(method);
        return connection;
    }

    private static void write(HttpURLConnection connection, String type, String text) throws IOException {
        byte[] bytes = text.getBytes(StandardCharsets.UTF_8);
        connection.setRequestProperty("Content-Type", type);
        connection.setDoOutput(true);
        connection.setFixedLengthStreamingMode(bytes.length);
        try (OutputStream out = connection.getOutputStream()) {
            out.write(bytes);
        }
    }

    private static String read(InputStream in) throws IOException {
        ByteArrayOutputStream bytes = new ByteArrayOutputStream();
        byte[] buffer = new byte[8192];
        int count;
        while ((count = in.read(buffer)) > 0) {
            bytes.write(buffer, 0, count);
        }
        return new String(bytes.toByteArray(), StandardCharsets.UTF_8);
    }
}
