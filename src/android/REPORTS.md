# Problem reports on GitHub

When a game crashes or freezes, or the player chooses "Report a problem..." (in a
menu, or on Android by holding the app's icon), the app offers to file an issue. The
player signs in to GitHub for it and the issue is in their name. The same goes for
the iPhone and iPad app (`src/shandalar/src/ios_report.m`), except that iOS cannot
show anything while the game is frozen: it writes the report down and offers it at
the next start.

## Setting it up

1. **The repository** needs issues turned on. Forks have them off: *Settings >
   General > Features > Issues*.
2. **A GitHub App** lets players sign in from the game. On GitHub: *Settings >
   Developer settings > GitHub Apps > New GitHub App*.
   - Name and homepage: anything; players see them when they sign in.
   - Tick *Enable Device Flow*. Untick *Webhook > Active*.
   - *Repository permissions > Issues: Read and write*, and nothing else.
   - *Where can this GitHub App be installed?* Only on this account.

   Then *Install App*, on your account, for *only* this repository. Copy the
   **client ID** (starts with `Iv`). It is not a secret. The app needs no client
   secret or private key; do not make or share any.
3. **Build** with both:

       SHANDALAR_REPORT_REPO=owner/name SHANDALAR_REPORT_CLIENT_ID=Iv... ./build-android.sh

   and the same before `./build-ios.sh`.

Without the client ID, each player can paste a personal access token of their own
and the app files the issue with it: a fine-grained token with *Issues: Read and
write* for the owner of the repository, a classic `public_repo` token for anyone
else. It is kept in the keychain on iOS, and in the app's private files, outside
backups, on Android. Opening GitHub's page for a new issue in the browser, filled
in, remains as a choice. Without the repository, players can only share the text.
Sharing the text stays available next to filing a ticket.

## One issue for one problem

Each report has a *Problem ID*, made from what went wrong and where, not from the
app's version. If the repository has an issue with that ID, open or closed, the
report goes there:

- a comment, if the player wrote something or the app's version is new there
- otherwise a thumbs-up, so that the count shows how many it happened to

Reports the player starts from the menu have no ID and get an issue each.

## What is in a report

The kind of problem, the app's version, the device's model, Android or iOS version and
screen, the functions the game was in, and the state of the duel: turn, phase, life
and the cards in play. No names, saves or files. The player can read it before
anything is sent, and nothing is sent unasked unless they tick that.

`tools/read_report.py` adds source lines, for the last few builds made here.

`SHANDALAR_REPORT_TEST_SERVER=http://localhost:PORT` sends everything to a stand-in
for GitHub instead, over `adb reverse tcp:PORT tcp:PORT`; on iOS, only the Simulator
reaches the Mac's localhost.
