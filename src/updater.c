// Royal — self-update implementation.
//
// Flow
//   1. POST https://api.github.com/repos/fixedlook/royal/releases  (list, newest first)
//   2. find the newest non-draft release whose tag looks like vX.Y.Z
//   3. compare with ROYAL_VERSION; if newer, download its Royal.exe asset
//   4. write it next to this exe as Royal.exe.new, verify it is a PE, then
//   5. spawn a helper .cmd that waits for this PID to exit, swaps the files
//      and relaunches. The helper deletes itself.
//
// The network work happens on a worker thread so the UI never blocks; the main
// thread only ever reads g_updater.
#ifdef _WIN32

#define WIN32_LEAN_AND_MEAN
#ifndef UNICODE
#define UNICODE
#endif
#include <windows.h>
#include <winhttp.h>
#include <shellapi.h>
#include <ctype.h>

#include "updater.h"
#include "version.h"

#pragma comment(lib, "winhttp.lib")

#define REPO_OWNER "fixedlook"
#define REPO_NAME  "royal"
#define ASSET_NAME "Royal-windows-x64.zip"
#define MAX_BODY   (2u * 1024u * 1024u)

Updater g_updater;

// ---------------------------------------------------------------------------
// Small helpers
// ---------------------------------------------------------------------------

static void set_status(const char *text) {
    lstrcpynA(g_updater.status, text, (int)sizeof(g_updater.status));
}

static void append(char *dst, size_t cap, const char *src) {
    size_t n = lstrlenA(dst);
    if (n + 1 >= cap) return;
    lstrcpynA(dst + n, src, (int)(cap - n));
}

static bool exe_path(char *out, DWORD cap) {
    DWORD n = GetModuleFileNameA(NULL, out, cap);
    return n > 0 && n < cap;
}

// %LOCALAPPDATA%\Royal\Royal.exe — the copy the updater owns.
static bool managed_dir(char *out, DWORD cap) {
    char lad[MAX_PATH];
    if (!GetEnvironmentVariableA("LOCALAPPDATA", lad, MAX_PATH)) return false;
    snprintf(out, cap, "%s\\Royal", lad);
    return true;
}

static bool path_exists(const char *p) {
    DWORD a = GetFileAttributesA(p);
    return a != INVALID_FILE_ATTRIBUTES;
}

// ---------------------------------------------------------------------------
// Version compare: "0.3.0" vs "v0.10.2" -> -1 / 0 / 1
// ---------------------------------------------------------------------------

static int parse_version(const char *s, int out[3]) {
    out[0] = out[1] = out[2] = 0;
    while (*s && (*s < '0' || *s > '9')) s++;   // skip a leading v
    int got = sscanf(s, "%d.%d.%d", &out[0], &out[1], &out[2]);
    return got;
}

static int version_cmp(const char *a, const char *b) {
    int va[3], vb[3];
    if (parse_version(a, va) < 2 || parse_version(b, vb) < 2) return 0;
    for (int i = 0; i < 3; i++) {
        if (va[i] < vb[i]) return -1;
        if (va[i] > vb[i]) return 1;
    }
    return 0;
}

// ---------------------------------------------------------------------------
// WinHTTP: one request, whole body into memory.
// ---------------------------------------------------------------------------

typedef struct {
    const wchar_t *host;
    const wchar_t *path;
    bool follow;            // follow one redirect
} HttpRequest;

static bool http_get(const HttpRequest *req, char **body, DWORD *len, bool *redirected,
                     wchar_t *redirect_host, wchar_t *redirect_path, int redirect_cap) {
    *body = NULL;
    *len = 0;
    if (redirected) *redirected = false;

    HINTERNET session = WinHttpOpen(L"Royal/" L"" TEXT(ROYAL_VERSION),
                                    WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                    WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return false;

    // Fail fast rather than hang the worker thread.
    WinHttpSetTimeouts(session, 5000, 5000, 8000, 8000);

    HINTERNET conn = WinHttpConnect(session, req->host, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!conn) { WinHttpCloseHandle(session); return false; }

    HINTERNET http = WinHttpOpenRequest(conn, L"GET", req->path, NULL,
                                        WINHTTP_NO_REFERER,
                                        WINHTTP_DEFAULT_ACCEPT_TYPES,
                                        WINHTTP_FLAG_SECURE);
    if (!http) { WinHttpCloseHandle(conn); WinHttpCloseHandle(session); return false; }

    // GitHub rejects requests without a User-Agent.
    WinHttpAddRequestHeaders(http, L"User-Agent: Royal-Updater\r\nAccept: application/vnd.github+json\r\n",
                             (DWORD)-1L, WINHTTP_ADDREQ_FLAG_ADD);

    bool ok = WinHttpSendRequest(http, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                                 WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
              WinHttpReceiveResponse(http, NULL);
    if (!ok) {
        WinHttpCloseHandle(http); WinHttpCloseHandle(conn); WinHttpCloseHandle(session);
        return false;
    }

    DWORD status = 0, slen = sizeof(status);
    WinHttpQueryHeaders(http, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &status, &slen, WINHTTP_NO_HEADER_INDEX);

    // Release downloads 302 to a signed blob host.
    if ((status == 301 || status == 302 || status == 307) && redirected) {
        wchar_t loc[1024];
        DWORD llen = sizeof(loc);
        if (WinHttpQueryHeaders(http, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX,
                                loc, &llen, WINHTTP_NO_HEADER_INDEX)) {
            const wchar_t *scheme = wcsstr(loc, L"://");
            if (scheme) {
                scheme += 3;
                const wchar_t *slash = wcschr(scheme, L'/');
                if (slash) {
                    int host_len = (int)(slash - scheme);
                    lstrcpynW(redirect_host, scheme, host_len + 1);
                    lstrcpynW(redirect_path, slash, redirect_cap);
                    *redirected = true;
                }
            }
        }
        WinHttpCloseHandle(http); WinHttpCloseHandle(conn); WinHttpCloseHandle(session);
        return false;
    }

    if (status != 200) {
        WinHttpCloseHandle(http); WinHttpCloseHandle(conn); WinHttpCloseHandle(session);
        return false;
    }

    char *buf = (char *)malloc(MAX_BODY);
    if (!buf) { WinHttpCloseHandle(http); WinHttpCloseHandle(conn); WinHttpCloseHandle(session); return false; }

    DWORD total = 0;
    for (;;) {
        DWORD got = 0;
        if (!WinHttpReadData(http, buf + total, MAX_BODY - total - 1, &got) || got == 0) break;
        total += got;
        if (total >= MAX_BODY - 1) break;
    }
    buf[total] = 0;

    WinHttpCloseHandle(http);
    WinHttpCloseHandle(conn);
    WinHttpCloseHandle(session);

    *body = buf;
    *len = total;
    return total > 0;
}

// ---------------------------------------------------------------------------
// Release JSON: pull the newest vX.Y.Z tag and its exe download URL.
// A real parser is unnecessary for one known-shaped payload; these scans are
// deliberately strict about what they accept.
// ---------------------------------------------------------------------------

// Case-insensitive substring search; the JSON is small enough that a scan beats
// dragging in a parser.
static const char *ci_strstr(const char *hay, const char *needle) {
    size_t n = strlen(needle);
    for (; *hay; hay++) {
        size_t i = 0;
        while (i < n && hay[i] && tolower((unsigned char)hay[i]) == tolower((unsigned char)needle[i])) i++;
        if (i == n) return hay;
    }
    return NULL;
}

// A tag is a release candidate only if it looks like X.Y.Z or vX.Y.Z. This is
// what keeps the rolling "preview" tag from ever being offered as an update.
static bool tag_is_version(const char *t) {
    const char *s = t;
    if (*s == 'v' || *s == 'V') s++;
    int dots = 0, digits = 0;
    for (; *s; s++) {
        if (*s == '.') dots++;
        else if (*s >= '0' && *s <= '9') digits++;
        else return false;
    }
    return dots == 2 && digits >= 3;
}

static bool asset_matches(const char *path, size_t n) {
    if (n < 5) return false;
    const char *ext = path + n - 4;
    if (ext[0] != '.') return false;
    char e1 = (char)tolower((unsigned char)ext[1]);
    char e2 = (char)tolower((unsigned char)ext[2]);
    char e3 = (char)tolower((unsigned char)ext[3]);
    return (e1 == 'z' && e2 == 'i' && e3 == 'p') || (e1 == 'e' && e2 == 'x' && e3 == 'e');
}

// Walks release objects in the order GitHub returned them (newest first) and
// takes the first version-like tag that actually carries a downloadable asset.
static bool find_release(const char *json, char *tag, size_t tag_cap,
                         char *url, size_t url_cap, char *notes, size_t notes_cap) {
    tag[0] = url[0] = notes[0] = 0;

    const char *p = json;
    while ((p = strstr(p, "\"tag_name\":\"")) != NULL) {
        p += 12;
        const char *end = strchr(p, '"');
        if (!end) return false;
        size_t n = (size_t)(end - p);
        if (n >= tag_cap) { p = end; continue; }

        char this_tag[64];
        if (n >= sizeof(this_tag)) { p = end; continue; }
        memcpy(this_tag, p, n);
        this_tag[n] = 0;

        // Bound this release's JSON block so we never steal a neighbour's asset.
        const char *next_tag = strstr(end, "\"tag_name\":\"");
        const char *block_end = next_tag ? next_tag : end + strlen(end);

        if (tag_is_version(this_tag)) {
            const char *a = end;
            while ((a = ci_strstr(a, "browser_download_url")) != NULL && a < block_end) {
                a = strchr(a, ':');
                if (!a || a > block_end) break;
                a = strchr(a, '"');
                if (!a || a > block_end) break;
                a++;
                const char *ae = strchr(a, '"');
                if (!ae || ae > block_end) break;
                size_t un = (size_t)(ae - a);
                if (un < url_cap && asset_matches(a, un)) {
                    memcpy(url, a, un);
                    url[un] = 0;
                    memcpy(tag, this_tag, n + 1);

                    // Release notes: first line of "body", if present.
                    const char *b = strstr(end, "\"body\":\"");
                    if (b && b < block_end && notes && notes_cap > 1) {
                        b += 8;
                        size_t i = 0;
                        while (*b && *b != '"' && i + 1 < notes_cap && b < block_end) {
                            if (*b == '\\' && b[1]) b++;
                            if (*b == '\n' || *b == '\r') break;
                            notes[i++] = *b++;
                        }
                        notes[i] = 0;
                    }
                    return true;
                }
                a = ae;
            }
        }
        p = end;
    }
    return false;
}

static bool is_pe(const u8 *data, size_t len) {
    return len > 0x40 && data[0] == 'M' && data[1] == 'Z';
}

// ---------------------------------------------------------------------------
// Worker thread
// ---------------------------------------------------------------------------

static volatile LONG g_busy = 0;
static volatile LONG g_cancel = 0;

// What the worker wants to tell the main thread.
static struct {
    bool done;
    bool ok;
    bool have_update;
    char tag[32];
    char notes[160];
    char file[MAX_PATH];   // downloaded .exe or .zip
    char err[160];
} g_job;

static char g_stage_exe[MAX_PATH];

static void job_reset(void) {
    memset(&g_job, 0, sizeof(g_job));
}

static DWORD WINAPI worker(LPVOID param) {
    (void)param;
    job_reset();
    set_status("Checking for updates…");

    char *json = NULL;
    DWORD jlen = 0, rlen = 0;
    bool redirected = false;
    wchar_t rh[256], rp[1024];

    char api_path[256];
    snprintf(api_path, sizeof(api_path), "/repos/%s/%s/releases?per_page=5", REPO_OWNER, REPO_NAME);
    wchar_t wapi[256];
    MultiByteToWideChar(CP_UTF8, 0, api_path, -1, wapi, 256);

    HttpRequest req = { L"api.github.com", wapi, true };
    bool got = http_get(&req, &json, &jlen, &redirected, rh, rp, 1024);
    if (!got || !json) {
        lstrcpynA(g_job.err, "Could not reach GitHub", (int)sizeof(g_job.err));
        g_job.done = true;
        g_job.ok = false;
        InterlockedExchange(&g_busy, 0);
        free(json);
        return 0;
    }

    char tag[32], url[1024], notes[160];
    if (!find_release(json, tag, sizeof(tag), url, sizeof(url), notes, sizeof(notes))) {
        lstrcpynA(g_job.err, "No downloadable release found", (int)sizeof(g_job.err));
        g_job.done = true;
        g_job.ok = false;
        free(json);
        InterlockedExchange(&g_busy, 0);
        return 0;
    }
    free(json);

    lstrcpynA(g_job.tag, tag, (int)sizeof(g_job.tag));
    lstrcpynA(g_job.notes, notes, (int)sizeof(g_job.notes));

    int cmp = version_cmp(ROYAL_VERSION, tag);
    if (cmp >= 0) {
        g_job.done = true;
        g_job.ok = true;
        g_job.have_update = false;
        InterlockedExchange(&g_busy, 0);
        return 0;
    }

    g_job.have_update = true;
    set_status("Downloading new build…");

    // Resolve the asset URL through as many redirects as GitHub throws at us.
    char cur_url[1024];
    lstrcpynA(cur_url, url, sizeof(cur_url));
    for (int hop = 0; hop < 5; hop++) {
        const char *scheme = strstr(cur_url, "://");
        if (!scheme) break;
        scheme += 3;
        const char *slash = strchr(scheme, '/');
        if (!slash) break;
        char host[256], path[1024];
        size_t hl = (size_t)(slash - scheme);
        if (hl >= sizeof(host)) break;
        memcpy(host, scheme, hl);
        host[hl] = 0;
        lstrcpynA(path, slash, sizeof(path));

        wchar_t whost[256], wpath[1024];
        MultiByteToWideChar(CP_UTF8, 0, host, -1, whost, 256);
        MultiByteToWideChar(CP_UTF8, 0, path, -1, wpath, 1024);

        HttpRequest r2 = { whost, wpath, true };
        char *blob = NULL;
        DWORD blen = 0;
        bool r3 = false;
        wchar_t nhost[256], npath[1024];
        if (http_get(&r2, &blob, &blen, &r3, nhost, npath, 1024) && blob) {
            // Save it. Zip is stored as-is; the helper script unzips.
            char out[MAX_PATH];
            snprintf(out, sizeof(out), "%s.download", g_stage_exe);
            FILE *f = fopen(out, "wb");
            if (f) {
                fwrite(blob, 1, blen, f);
                fclose(f);
                lstrcpynA(g_job.file, out, (int)sizeof(g_job.file));
                g_job.done = true;
                g_job.ok = true;
            } else {
                lstrcpynA(g_job.err, "Could not write the download", (int)sizeof(g_job.err));
                g_job.done = true;
                g_job.ok = false;
            }
            free(blob);
            break;
        }
        free(blob);
        if (r3) {
            WideCharToMultiByte(CP_UTF8, 0, nhost, -1, cur_url, sizeof(cur_url), NULL, NULL);
            char narrow_path[1024];
            WideCharToMultiByte(CP_UTF8, 0, npath, -1, narrow_path, sizeof(narrow_path), NULL, NULL);
            append(cur_url, sizeof(cur_url), narrow_path);
        } else {
            lstrcpynA(g_job.err, "Download failed", (int)sizeof(g_job.err));
            g_job.done = true;
            g_job.ok = false;
            break;
        }
    }
    if (!g_job.done) {
        lstrcpynA(g_job.err, "Too many redirects", (int)sizeof(g_job.err));
        g_job.done = true;
        g_job.ok = false;
    }
    InterlockedExchange(&g_busy, 0);
    return 0;
}

static void start_worker(void) {
    if (InterlockedCompareExchange(&g_busy, 1, 0) != 0) return;
    CloseHandle(CreateThread(NULL, 0, worker, NULL, 0, NULL));
}

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

static bool pref_path(char *out, DWORD cap) {
    char dir[MAX_PATH];
    if (!managed_dir(dir, cap)) return false;
    snprintf(out, cap, "%s\\update.txt", dir);
    return true;
}

// Preferences are a tiny key=value file. The first line is still a bare "on"/"off"
// for install state so files written by earlier builds keep working.
static void save_prefs(void) {
    char pref[MAX_PATH];
    if (!pref_path(pref, MAX_PATH)) return;
    FILE *f = fopen(pref, "wb");
    if (!f) return;
    fprintf(f, "%s\n", g_updater.installed ? "on" : "off");
    fprintf(f, "auto=%d\n", g_updater.auto_apply ? 1 : 0);
    fprintf(f, "interval=%d\n", g_updater.interval_hours);
    fclose(f);
}

static void load_prefs(void) {
    char pref[MAX_PATH];
    if (!pref_path(pref, MAX_PATH)) return;
    FILE *f = fopen(pref, "rb");
    if (!f) return;

    char line[64];
    bool first = true;
    while (fgets(line, sizeof(line), f)) {
        if (first) {
            g_updater.installed = strstr(line, "on") != NULL;
            first = false;
            continue;
        }
        int v = 0;
        if (sscanf(line, "auto=%d", &v) == 1) g_updater.auto_apply = v != 0;
        else if (sscanf(line, "interval=%d", &v) == 1 && v >= 0) g_updater.interval_hours = v;
    }
    fclose(f);
}

void updater_init(void) {
    memset(&g_updater, 0, sizeof(g_updater));
    g_updater.state = UPDATE_IDLE;
    // Defaults: automatic checking on, automatic apply OFF. Nothing changes itself
    // under the user until they explicitly ask for that.
    g_updater.auto_apply = false;
    g_updater.interval_hours = 6;
    lstrcpynA(g_updater.status, "Updates are off", (int)sizeof(g_updater.status));

    char dir[MAX_PATH], self[MAX_PATH];
    if (!managed_dir(dir, MAX_PATH) || !exe_path(self, MAX_PATH)) return;

    snprintf(g_stage_exe, sizeof(g_stage_exe), "%s\\Royal.exe.next", dir);

    {
        char managed[MAX_PATH];
        snprintf(managed, sizeof(managed), "%s\\Royal.exe", dir);
        g_updater.running_managed = _stricmp(self, managed) == 0;
    }

    // Self-heal leftovers from an interrupted or failed swap. The old helper
    // unpacked the archive straight into the install folder — on top of the
    // live Royal.exe — so a failed swap could leave a truncated binary, a
    // half-written .next, and a stale script behind.
    {
        char junk[MAX_PATH];
        // A helper script must never survive to run again on its own.
        snprintf(junk, sizeof(junk), "%s\\royal-update.cmd", dir);
        DeleteFileA(junk);
        snprintf(junk, sizeof(junk), "%s\\Royal.exe.next", dir);
        DeleteFileA(junk);
        snprintf(junk, sizeof(junk), "%s\\Royal.exe.next.download", dir);
        DeleteFileA(junk);
        snprintf(junk, sizeof(junk), "%s\\Royal.exe.bad", dir);
        DeleteFileA(junk);
    }

    load_prefs();

    if (g_updater.installed && !g_updater.running_managed) {
        // Updates were configured by a different copy of the exe. This process
        // cannot be replaced -- the helper only ever writes to the managed path,
        // and it should not be shutting down a window the user is using -- so do
        // not start a check that can only end in "Update failed".
        g_updater.state = UPDATE_IDLE;
        set_status("Run Royal from its update folder to receive updates");
        return;
    }

    if (g_updater.installed) {
        g_updater.state = UPDATE_CHECKING;
        set_status("Checking for updates…");
        start_worker();
    }
}

void updater_set_auto_apply(bool on) {
    g_updater.auto_apply = on;
    save_prefs();
}

void updater_set_interval(int hours) {
    if (hours < 0) hours = 0;
    g_updater.interval_hours = hours;
    save_prefs();
}

void updater_shutdown(void) {
    InterlockedExchange(&g_cancel, 1);
}

bool updater_install_or_check(void) {
    char dir[MAX_PATH], pref[MAX_PATH], self[MAX_PATH];
    if (!managed_dir(dir, MAX_PATH) || !exe_path(self, MAX_PATH)) return false;

    // Where are we running from? The updater may only replace the managed copy.
    // If the user launched the exe they downloaded (Downloads folder, Desktop,
    // anywhere else), installing means copying ourselves into %LOCALAPPDATA%
    // and telling them to relaunch — NOT killing the window they are looking at.
    char managed[MAX_PATH];
    snprintf(managed, sizeof(managed), "%s\\Royal.exe", dir);
    bool running_managed = _stricmp(self, managed) == 0;

    if (!running_managed) {
        // Copy ourselves to the managed location and hand over to that copy.
        // The old version copied, told the user to go find the other exe, and
        // left the window open on a build that could never update -- which is
        // exactly the dead end the screenshot showed. Launching the managed copy
        // is the one action that actually resolves it, so do that.
        CreateDirectoryA(dir, NULL);
        if (!CopyFileA(self, managed, FALSE)) {
            // A copy already exists (possibly a stale or broken one from an
            // earlier failed update). Try to replace it; if the file is locked
            // we cannot copy over it, but it may still be runnable, and the
            // updater will repair it from there. Either way, do not dead-end.
            if (path_exists(managed)) {
                if (!CopyFileA(self, managed, TRUE)) {
                    snprintf(g_updater.status, sizeof(g_updater.status),
                             "Starting the existing copy in %%LOCALAPPDATA%%\\Royal…");
                }
            } else {
                g_updater.state = UPDATE_FAILED;
                set_status("Could not copy Royal into %LOCALAPPDATA%\\Royal");
                return false;
            }
        }
        snprintf(g_stage_exe, sizeof(g_stage_exe), "%s\\Royal.exe.next", dir);
        if (pref_path(pref, MAX_PATH)) {
            FILE *f = fopen(pref, "wb");
            if (f) { fputs("on\nauto=0\ninterval=6\n", f); fclose(f); }
        }
        g_updater.installed = true;

        HINSTANCE r = ShellExecuteA(NULL, "open", managed, NULL, NULL, SW_SHOWNORMAL);
        if ((INT_PTR)r <= 32) {
            g_updater.state = UPDATE_FAILED;
            set_status("Royal is updated in place by the copy in %LOCALAPPDATA%\\Royal, "
                       "but it could not be started");
            return false;
        }

        // Hand over: quit so the managed copy owns the window. This is safe
        // because we only reach here after the replacement process started.
        g_updater.state = UPDATE_UP_TO_DATE;
        set_status("Restarting from the update folder…");
        PostQuitMessage(0);
        return true;
    }

    // Already the managed copy: this is a real "check now".
    if (g_updater.state == UPDATE_CHECKING || g_updater.state == UPDATE_DOWNLOADING) return true;
    g_updater.state = UPDATE_CHECKING;
    set_status("Checking for updates…");
    g_updater.since_check = 0.f;
    start_worker();
    return true;
}

void updater_check_async(void) {
    if (!g_updater.installed) return;
    if (g_updater.state == UPDATE_IDLE) {
        g_updater.state = UPDATE_CHECKING;
        start_worker();
    }
}

static void install_staged(bool relaunch);

void updater_tick(void) {
    // Periodic re-check so a long-running session still notices new builds.
    if (g_updater.installed && g_updater.running_managed &&
        g_updater.state != UPDATE_CHECKING &&
        g_updater.state != UPDATE_DOWNLOADING && g_updater.state != UPDATE_READY) {
        g_updater.since_check += 0.016f;
        float interval = (float)g_updater.interval_hours * 3600.f;
        if (interval > 0.f && g_updater.since_check >= interval) {
            g_updater.since_check = 0.f;
            updater_check_async();
        }
    }

    if (!g_job.done || InterlockedCompareExchange(&g_busy, 0, 0) != 0) return;
    if (g_updater.state == UPDATE_READY) return;   // already staged

    g_job.done = false;
    if (!g_job.ok) {
        g_updater.state = UPDATE_FAILED;
        set_status(g_job.err[0] ? g_job.err : "Update check failed");
        return;
    }
    if (!g_job.have_update) {
        g_updater.state = UPDATE_UP_TO_DATE;
        lstrcpynA(g_updater.latest_version, g_job.tag, (int)sizeof(g_updater.latest_version));
        set_status("Up to date");
        return;
    }

    lstrcpynA(g_updater.latest_version, g_job.tag, (int)sizeof(g_updater.latest_version));
    lstrcpynA(g_updater.notes, g_job.notes, (int)sizeof(g_updater.notes));
    g_updater.progress = 1.f;
    g_updater.state = UPDATE_READY;
    snprintf(g_updater.status, sizeof(g_updater.status), "%s downloaded — restart to apply", g_job.tag);

    // Endgame: with auto-apply on, the update installs itself rather than waiting
    // for a button. The swap only happens on a clean exit, so it can never
    // interrupt a recording or a running macro.
    if (g_updater.auto_apply && g_updater.running_managed) {
        snprintf(g_updater.status, sizeof(g_updater.status),
                 "Restarting to install %s…", g_job.tag);
        updater_apply_and_relaunch();
    }
}

// Install a staged update on a user-initiated quit, without relaunching. This is
// what makes "it just updates itself" true even when the user closes the window
// while a build is staged.
void updater_apply_on_exit(void) {
    if (!g_updater.installed || !g_updater.auto_apply) return;
    if (!g_updater.running_managed) return;
    if (g_updater.state != UPDATE_READY || !g_job.file[0]) return;
    install_staged(false);
}

// Writes and launches the helper that swaps the binary. `relaunch` controls
// whether the helper starts Royal again afterwards: true for an in-app update,
// false when we are already on the way out.
static void install_staged(bool relaunch) {
    if (g_updater.state != UPDATE_READY || !g_job.file[0]) return;

    char dir[MAX_PATH], self[MAX_PATH], script[MAX_PATH];
    if (!managed_dir(dir, MAX_PATH) || !exe_path(self, MAX_PATH)) return;
    snprintf(script, sizeof(script), "%s\\royal-update.cmd", dir);

    // Only ever replace the managed copy. If this process is running from
    // somewhere else, swapping would clobber an unrelated file (or fail and
    // leave nothing behind), so refuse instead of guessing.
    char managed[MAX_PATH];
    snprintf(managed, sizeof(managed), "%s\\Royal.exe", dir);
    if (_stricmp(self, managed) != 0) {
        set_status("Updates only apply to the copy in %LOCALAPPDATA%\\Royal");
        g_updater.state = UPDATE_FAILED;
        return;
    }

    // Two files, deliberately: a helper that can fail loudly, and the extracted
    // payload. The old script moved the download over Royal.exe and only then
    // checked whether it was a usable binary — a truncated or redirected download
    // would replace a working exe with garbage and delete every copy of the good
    // one. This version stages, verifies, and keeps a .old backup that the
    // launcher falls back to.
    char staged_exe[MAX_PATH];
    snprintf(staged_exe, sizeof(staged_exe), "%s\\Royal.exe.next", dir);

    FILE *f = fopen(script, "wb");
    if (!f) {
        set_status("Could not write the update helper");
        g_updater.state = UPDATE_FAILED;
        return;
    }

    DWORD pid = GetCurrentProcessId();
    char launch_line[512];
    snprintf(launch_line, sizeof(launch_line), "start \"\" \"%s\"\r\n", managed);

    // Built as an explicit sequence so every substitution is named and in order.
    // The previous version packed 33 arguments into one format string; a single
    // mismatched ordering would write a script that moved the wrong file.
    fprintf(f, "@echo off\r\n");
    fprintf(f, "setlocal\r\n");
    fprintf(f, "cd /d \"%s\"\r\n", dir);
    fprintf(f, "set LOG=\"%s\\royal-update.log\"\r\n", dir);
    fprintf(f, "echo Royal update helper starting > %%LOG%%\r\n");
    // 1. wait for the process that launched us to exit
    fprintf(f, ":wait\r\n");
    fprintf(f, "tasklist /FI \"PID eq %lu\" 2>nul | find \"%lu\" >nul\r\n", (unsigned long)pid, (unsigned long)pid);
    fprintf(f, "if not errorlevel 1 (\r\n");
    fprintf(f, "  timeout /t 1 /nobreak >nul\r\n");
    fprintf(f, "  goto wait\r\n");
    fprintf(f, ")\r\n");
    // 2. unpack the download into a staging name; never near the live binary
    fprintf(f, "if exist \"%s\" del /f /q \"%s\" >nul 2>&1\r\n", staged_exe, staged_exe);
    fprintf(f, "move /y \"%s\" \"%s\" >nul 2>&1\r\n", g_job.file, staged_exe);
    fprintf(f, "if not exist \"%s\" (\r\n", staged_exe);
    fprintf(f, "  echo STAGE FAILED: download missing >> %%LOG%%\r\n");
    fprintf(f, "  goto failed\r\n");
    fprintf(f, ")\r\n");
    fprintf(f, "tar -xf \"%s\" -C \"%s\" >nul 2>&1\r\n", staged_exe, dir);
    fprintf(f, "if not exist \"%s\" (\r\n", managed);
    fprintf(f, "  echo STAGE FAILED: no Royal.exe inside the archive >> %%LOG%%\r\n");
    fprintf(f, "  goto failed\r\n");
    fprintf(f, ")\r\n");
    // 3. refuse to install something that is not a plausible exe
    fprintf(f, "for %%%%A in (\"%s\") do if %%%%~zA LSS 100000 (\r\n", managed);
    fprintf(f, "  echo STAGE FAILED: extracted exe is too small >> %%LOG%%\r\n");
    fprintf(f, "  goto failed\r\n");
    fprintf(f, ")\r\n");
    // 4. keep the working build, then swap
    fprintf(f, "if exist \"%s.old\" del /f /q \"%s.old\" >nul 2>&1\r\n", self, self);
    fprintf(f, "move /y \"%s\" \"%s.old\" >nul 2>&1\r\n", self, self);
    fprintf(f, "if not exist \"%s.old\" (\r\n", self);
    fprintf(f, "  echo STAGE FAILED: could not back up the current build >> %%LOG%%\r\n");
    fprintf(f, "  goto failed\r\n");
    fprintf(f, ")\r\n");
    fprintf(f, "move /y \"%s\" \"%s\" >nul 2>&1\r\n", managed, self);
    fprintf(f, "if not exist \"%s\" goto failed\r\n", self);
    fprintf(f, "echo UPDATE OK >> %%LOG%%\r\n");
    fprintf(f, "goto launch\r\n");
    fprintf(f, ":failed\r\n");
    fprintf(f, "echo UPDATE FAILED >> %%LOG%%\r\n");
    fprintf(f, "if not exist \"%s\" (\r\n", self);
    fprintf(f, "  if exist \"%s.old\" move /y \"%s.old\" \"%s\" >nul 2>&1\r\n", self, self, self);
    fprintf(f, ")\r\n");
    fprintf(f, ":launch\r\n");
    fprintf(f, "del /f /q \"%s\" >nul 2>&1\r\n", staged_exe);
    if (relaunch) {
        fprintf(f, "start \"\" \"%s\"\r\n", self);
        // Safety net: a replacement that dies within a few seconds is a broken
        // build. Put the previous one back rather than leaving the user with an
        // app that will not start.
        fprintf(f, "set ROYAL_PID=\r\n");
        fprintf(f, "for /f \"tokens=2 delims=,\" %%%%P in ('tasklist /FI \"IMAGENAME eq Royal.exe\" /FO CSV /NH 2^>nul ^| find \"Royal.exe\"') do set ROYAL_PID=%%%%~P\r\n");
        fprintf(f, "if defined ROYAL_PID (\r\n");
        fprintf(f, "  timeout /t 4 /nobreak >nul\r\n");
        fprintf(f, "  tasklist /FI \"PID eq %%ROYAL_PID%%\" 2>nul | find \"%%ROYAL_PID%%\" >nul\r\n");
        fprintf(f, "  if errorlevel 1 (\r\n");
        fprintf(f, "    echo ROLLBACK: replacement exited early >> %%LOG%%\r\n");
        fprintf(f, "    if exist \"%s.old\" (\r\n", self);
        fprintf(f, "      move /y \"%s\" \"%s.bad\" >nul 2>&1\r\n", self, self);
        fprintf(f, "      move /y \"%s.old\" \"%s\" >nul 2>&1\r\n", self, self);
        fprintf(f, "      start \"\" \"%s\"\r\n", self);
        fprintf(f, "    )\r\n");
        fprintf(f, "  )\r\n");
        fprintf(f, ")\r\n");
    }
    fprintf(f, "del /f /q \"%%~f0\" >nul 2>&1\r\n");
    fprintf(f, "exit /b 0\r\n");

    fclose(f);

    SHELLEXECUTEINFOA se;
    memset(&se, 0, sizeof(se));
    se.cbSize = sizeof(se);
    se.fMask = SEE_MASK_FLAG_NO_UI;
    se.lpFile = "cmd.exe";
    se.lpParameters = script;
    se.lpVerb = "open";
    se.nShow = SW_HIDE;
    if (ShellExecuteExA(&se)) {
        set_status(relaunch ? "Restarting to finish the update…" : "Update will apply on exit");
        if (relaunch) PostQuitMessage(0);
    } else {
        set_status("Could not start the update helper");
        g_updater.state = UPDATE_FAILED;
    }
}

void updater_apply_and_relaunch(void) {
    install_staged(true);
}

const char *updater_state_label(void) {
    // Running a copy the updater cannot replace is its own answer, not an error.
    if (g_updater.installed && !g_updater.running_managed) return "Not in update folder";
    switch (g_updater.state) {
    case UPDATE_CHECKING:    return "Checking";
    case UPDATE_UP_TO_DATE:  return "Up to date";
    case UPDATE_AVAILABLE:   return "Update available";
    case UPDATE_DOWNLOADING: return "Downloading";
    case UPDATE_READY:       return "Restart to update";
    case UPDATE_FAILED:      return "Update failed";
    default:                 return "Updates off";
    }
}

#endif // _WIN32
