# Updates

Royal manages its own versions. Download it once; after that it replaces itself.

## For users

1. Download `Royal-windows-x64.zip` from the newest **versioned** release
   (`v0.3.0`, `v0.4.0`, …), unzip it, run `Royal.exe`.
2. Open **About** and press **Install**. Royal copies itself to
   `%LOCALAPPDATA%\Royal\Royal.exe`, relaunches from there, and turns on update
   checks. That copy is the one it will keep up to date.
3. Turn on **Auto-update** (the toggle next to *Install for updates*).
4. Done. Royal now checks every 6 hours, downloads any newer build in the
   background, and installs it when you close the window — the next launch is the
   new version. It never interrupts you mid-session and never swaps a binary while
   a recording is open. The previous build is kept as `Royal.exe.old`.

Nothing runs elevated. Nothing installs a service. No registry keys.

## How it works

| Step | What happens |
| --- | --- |
| Check | `GET https://api.github.com/repos/fixedlook/royal/releases?per_page=5` |
| Pick | First release whose tag looks like `vX.Y.Z` **and** carries a `.zip` or `.exe` asset. The rolling `preview` tag is skipped by design. |
| Compare | `ROYAL_VERSION` (from `VERSION`) vs the tag. Only strictly newer builds download. |
| Download | The asset is written to `%LOCALAPPDATA%\Royal\Royal.exe.next` — next to the running exe, never over it. |
| Swap | A generated `royal-update.cmd` waits for the current PID to exit, replaces the binary, and relaunches. It deletes itself afterwards. |
| Auto-apply | With the toggle on, a staged update installs on quit (no relaunch needed) or immediately after download, whichever comes first. With it off, Royal flags the update and waits for you. |

### The three states you can be in

| Auto-update | Behaviour |
| --- | --- |
| **Off** (default) | Nothing is downloaded unless you press a button. |
| **On** | Checks every 6 h, downloads quietly, installs on exit. |
| Not installed yet | Royal has not copied itself to `%LOCALAPPDATA%`, so it cannot replace its own exe. Press *Install for updates* once. |

Settings persist in `%LOCALAPPDATA%\Royal\update.txt` as `installed / auto / interval`.
Files written by 0.3.0 (a single `on` line) still load correctly.

Network access is WinHTTP. No third-party libraries, no installer framework.

## For maintainers

**The version lives in one file: `VERSION`.** Everything else derives from it.

```sh
echo 0.4.0 > VERSION
python3 tools/gen_version.py     # rewrites src/version.h and src/royal.rc
```

`tools/gen_version.py` is also run by CI before compiling, so a pushed `VERSION`
bump is enough to publish `v0.4.0` with correctly stamped exe metadata.

### Why the tag must carry the version

The updater ranks releases by the tag, and ignores tags that are not `X.Y.Z`.
Publishing a build without bumping `VERSION` re-uploads the *same* tag, so
existing installs correctly see nothing new. To ship an update, bump the number.

### Failure modes you can expect

- **Repo offline / API rate limited** → `Update check failed`, app keeps running.
- **Asset missing from a release** → that release is skipped, not offered.
- **Interrupted download** → the `.next` file is incomplete; it is only ever
  swapped in after a successful fetch, so the running exe is never damaged.
- **Bad build shipped** → `Royal.exe.old` sits beside the exe; rename it back.

## Not built yet

- Delta updates (currently the whole ~780 KB exe is fetched).
- Signature verification. Downloads come over HTTPS from the GitHub release API,
  but there is no separate code-signing step yet. If Royal is ever distributed
  beyond this repo, add Authenticode signing and verify the signer before swap.
- Rollback UI. Reverting is manual (`Royal.exe.old`) for now.
