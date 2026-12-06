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
#include <stdarg.h>

#include "updater.h"
#include "version.h"
#include "asset_pack.h"   // inflate_zlib, used by the zip reader below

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

// The app's own trace of an update attempt, separate from the helper's log.
//
// The helper writes royal-update.log, but if the helper never starts there is no
// log at all and the app has already quit -- which is indistinguishable from the
// app simply crashing on exit. This file is written by the app before it commits
// to quitting and updated by the next launch, so there is always a record.
static void trace(const char *dir, const char *fmt, ...) {
    char path[MAX_PATH];
    snprintf(path, sizeof(path), "%s\\royal-trace.txt", dir);
    FILE *f = fopen(path, "ab");
    if (!f) return;
    SYSTEMTIME st;
    GetLocalTime(&st);
    fprintf(f, "%04d-%02d-%02d %02d:%02d:%02d  ", st.wYear, st.wMonth, st.wDay,
            st.wHour, st.wMinute, st.wSecond);
    va_list ap;
    va_start(ap, fmt);
    vfprintf(f, fmt, ap);
    va_end(ap);
    fprintf(f, "\r\n");
    fclose(f);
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
// Minimal ZIP reader.
//
// The update asset is a zip containing Royal.exe. v0.3.7 shelled out to
// `tar -xf` for this and the helper script then moved *the zip* into place as
// Royal.exe -- the extracted binary was never used, so the swap "succeeded",
// the relaunch failed, and the safety net rolled back. Every launch reoffered
// the same update. Extracting here removes both the tar dependency (absent on
// older Windows, and a different tar on BSD/macOS) and the script's chance to
// mix up which file is the payload.
//
// Supports the two cases a GitHub release asset can be: a single stored or
// deflated entry. Walks local file headers rather than the central directory so
// a streamed/truncated download fails loudly instead of silently.
// ---------------------------------------------------------------------------

#define ZIP_MAX_ENTRY (64u * 1024u * 1024u)   // a ~1 MB exe; this is a sanity cap

static u32 rd16(const u8 *p) { return (u32)p[0] | ((u32)p[1] << 8); }
static u32 rd32(const u8 *p) {
    return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24);
}

// Inflate a *raw* deflate stream (zip's format) by borrowing inflate_zlib: that
// routine expects the zlib framing, and the zip payload is missing exactly its
// two-byte header. Prepending a valid one is cheaper and far less risky than
// forking a second inflater.
static bool inflate_raw(const u8 *src, size_t srclen, u8 *dst, size_t *dstlen) {
    u8 *wrap = (u8 *)malloc(srclen + 6);
    if (!wrap) return false;
    wrap[0] = 0x78;                 // deflate, 32K window
    u32 flg = 0;
    while ((((u32)wrap[0] << 8) | flg) % 31u) flg++;   // FCHECK
    wrap[1] = (u8)flg;
    memcpy(wrap + 2, src, srclen);
    memset(wrap + 2 + srclen, 0, 4);                    // adler: skipped when 0
    unsigned long out = (unsigned long)*dstlen;
    int rc = inflate_zlib(wrap, (unsigned long)(srclen + 6), dst, &out);
    free(wrap);
    if (rc != 0) return false;
    *dstlen = (size_t)out;
    return true;
}

// Extracts the first entry that looks like an executable into `out_path`.
// Returns false with `why` set so the UI can say something true.
static bool zip_extract_exe(const char *zip_path, const char *out_path, char *why, size_t why_cap) {
    FILE *f = fopen(zip_path, "rb");
    if (!f) { snprintf(why, why_cap, "the download could not be opened"); return false; }
    fseek(f, 0, SEEK_END);
    long fsz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (fsz < 30) { fclose(f); snprintf(why, why_cap, "the download is empty"); return false; }

    u8 *zip = (u8 *)malloc((size_t)fsz);
    if (!zip) { fclose(f); snprintf(why, why_cap, "out of memory"); return false; }
    size_t got = fread(zip, 1, (size_t)fsz, f);
    fclose(f);
    if (got != (size_t)fsz) { free(zip); snprintf(why, why_cap, "the download was truncated"); return false; }

    // A bare exe is a legitimate payload too: accept it directly so a release
    // that ships Royal.exe on its own keeps working.
    if (is_pe(zip, (size_t)fsz)) {
        FILE *o = fopen(out_path, "wb");
        bool ok = o && fwrite(zip, 1, (size_t)fsz, o) == (size_t)fsz;
        if (o) fclose(o);
        free(zip);
        if (!ok) snprintf(why, why_cap, "could not write the new build");
        return ok;
    }

    size_t pos = 0;
    while (pos + 30 <= (size_t)fsz) {
        const u8 *h = zip + pos;
        if (rd32(h) != 0x04034b50u) break;         // not a local file header: stop
        u32 method  = rd16(h + 8);
        u32 csize   = rd32(h + 18);
        u32 usize   = rd32(h + 22);
        u32 nlen    = rd16(h + 26);
        u32 elen    = rd16(h + 28);
        size_t data = pos + 30 + nlen + elen;
        const char *name = (const char *)(h + 30);

        // Data descriptor (bit 3): sizes are zero here and follow the payload.
        // GitHub's assets are produced by zip with sizes filled in, but if this
        // ever appears, refuse rather than guess.
        if ((rd16(h + 6) & 0x0008u) && csize == 0) {
            snprintf(why, why_cap, "the archive uses an unsupported layout");
            free(zip);
            return false;
        }
        if (data + csize > (size_t)fsz || usize > ZIP_MAX_ENTRY) {
            snprintf(why, why_cap, "the archive is corrupt");
            free(zip);
            return false;
        }

        bool name_is_exe = nlen >= 4 &&
            name[nlen - 4] == '.' &&
            tolower((unsigned char)name[nlen - 3]) == 'e' &&
            tolower((unsigned char)name[nlen - 2]) == 'x' &&
            tolower((unsigned char)name[nlen - 1]) == 'e';
        bool is_dir = nlen > 0 && name[nlen - 1] == '/';

        if (name_is_exe && !is_dir) {
            u8 *out = (u8 *)malloc(usize ? usize : 1);
            if (!out) { snprintf(why, why_cap, "out of memory"); free(zip); return false; }

            bool ok = false;
            if (method == 0) {                          // stored
                if (usize == csize) { memcpy(out, zip + data, usize); ok = true; }
            } else if (method == 8) {                   // deflated
                size_t outlen = usize;
                ok = inflate_raw(zip + data, csize, out, &outlen) && outlen == usize;
            }

            if (ok && !is_pe(out, usize)) ok = false;
            if (ok) {
                FILE *o = fopen(out_path, "wb");
                ok = o && fwrite(out, 1, usize, o) == usize;
                if (o) fclose(o);
                if (!ok) snprintf(why, why_cap, "could not write the new build");
            } else {
                snprintf(why, why_cap, "the exe inside the archive is not usable");
            }
            free(out);
            free(zip);
            return ok;
        }

        pos = data + csize;
    }

    free(zip);
    snprintf(why, why_cap, "no exe found inside the download");
    return false;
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
            // Save the raw download, then unpack and verify it *here* rather
            // than at restart. Doing this on the worker means a bad download
            // fails while the user is still looking at the screen, with a
            // message they can act on -- instead of closing the app and
            // discovering the problem on the next launch.
            char raw[MAX_PATH], stage[MAX_PATH];
            snprintf(raw, sizeof(raw), "%s.download", g_stage_exe);
            snprintf(stage, sizeof(stage), "%s", g_stage_exe);

            bool wrote = false;
            FILE *f = fopen(raw, "wb");
            if (f) {
                wrote = fwrite(blob, 1, blen, f) == blen;
                fclose(f);
            }
            free(blob);

            if (!wrote) {
                DeleteFileA(raw);
                lstrcpynA(g_job.err, "Could not save the download", (int)sizeof(g_job.err));
                g_job.done = true;
                g_job.ok = false;
                break;
            }

            // Produce a verified exe at the staging path. `.download` is only
            // the transport; `stage` is what the swap script consumes.
            DeleteFileA(stage);
            char why[96] = "the download could not be verified";
            if (zip_extract_exe(raw, stage, why, sizeof(why))) {
                lstrcpynA(g_job.file, stage, (int)sizeof(g_job.file));
                g_job.done = true;
                g_job.ok = true;
            } else {
                DeleteFileA(stage);
                lstrcpynA(g_job.err, why, (int)sizeof(g_job.err));
                g_job.done = true;
                g_job.ok = false;
            }
            DeleteFileA(raw);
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

    // Clean up after an interrupted or failed swap. The old helper unpacked the
    // archive straight into the install folder -- on top of the live Royal.exe --
    // so a failed swap could leave a truncated binary, a half-written .next and a
    // stale script behind.
    //
    // `Royal.exe.next` is deliberately NOT deleted here. It is a fully verified
    // exe by the time it exists (the worker extracts and checks it before
    // reporting READY), and this cleanup runs before preferences are loaded, so
    // it used to destroy a staged update on the very next launch -- which is one
    // of the ways "restart" appeared to do nothing. A stale .next is harmless:
    // it is only ever consumed when an update is READY.
    {
        char junk[MAX_PATH];
        // A helper script must never survive to run again on its own.
        snprintf(junk, sizeof(junk), "%s\\royal-update.cmd", dir);
        DeleteFileA(junk);
        // Transport file: only meaningful during a download in this process.
        snprintf(junk, sizeof(junk), "%s\\Royal.exe.next.download", dir);
        DeleteFileA(junk);
        snprintf(junk, sizeof(junk), "%s\\Royal.exe.bad", dir);
        DeleteFileA(junk);
    }

    // Read what the helper did last time. An update that fails *after* Royal
    // closes is otherwise invisible: the window is gone, so the log file was
    // the only record and nobody reads it. Surfacing it here is the difference
    // between "it just closed" and "it closed and here is why".
    g_updater.last_result[0] = 0;
    {
        char logp[MAX_PATH];
        snprintf(logp, sizeof(logp), "%s\\royal-update.log", dir);
        FILE *lf = fopen(logp, "rb");
        if (lf) {
            char buf[512];
            size_t n = fread(buf, 1, sizeof(buf) - 1, lf);
            fclose(lf);
            buf[n] = 0;
            if (strstr(buf, "UPDATE OK")) {
                lstrcpynA(g_updater.last_result, "The last update installed successfully.",
                          (int)sizeof(g_updater.last_result));
            } else if (strstr(buf, "ROLLBACK")) {
                lstrcpynA(g_updater.last_result,
                          "The last update could not start, so the previous build was restored.",
                          (int)sizeof(g_updater.last_result));
            } else if (strstr(buf, "FAILED")) {
                lstrcpynA(g_updater.last_result,
                          "The last update could not be installed. Try checking again.",
                          (int)sizeof(g_updater.last_result));
            }
            // Consume the log by renaming it rather than deleting it. Deleting
            // destroyed the only record of what a failed helper did; leaving it
            // in place reports the same failure on every launch forever. A
            // rename does both: reported once, still on disk to inspect.
            char prevlog[MAX_PATH];
            snprintf(prevlog, sizeof(prevlog), "%s\\royal-update.prev.log", dir);
            DeleteFileA(prevlog);
            MoveFileA(logp, prevlog);
        }
    }

    {
        // Record what this launch found, after the previous attempt's outcome has
        // been read -- so a failure that happened while no window was open is
        // still visible here.
        char mp[MAX_PATH];
        snprintf(mp, sizeof(mp), "%s\\Royal.exe", dir);
        trace(dir, "startup: version=%s running_managed=%d installed=%d staged=%s prev=%s",
              ROYAL_VERSION, (int)g_updater.running_managed, (int)g_updater.installed,
              path_exists(g_stage_exe) ? "yes" : "no",
              g_updater.last_result[0] ? g_updater.last_result : "none");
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
        // Running from Downloads/Desktop. Hand over to the managed copy.
        //
        // If a managed copy already exists, it is authoritative -- launch it and
        // let IT decide whether it needs updating. Do not copy over it.
        //
        // The bug this replaces: the handover ran on every press regardless of
        // whether one had already happened, so pressing "check for updates" in a
        // stale Downloads build copied that stale build over the managed install,
        // relaunched it, and quit. The window closed, the same old version came
        // back, and nothing was ever downloaded -- the exact "closes but doesn't
        // open the new one, still the old version" report. Bumping the version
        // could not help while this was true.
        //
        // Not comparing timestamps or sizes here on purpose: a freshly downloaded
        // file has a newer mtime than the managed copy no matter which build it
        // is, so an age check would just reproduce the overwrite. The managed
        // copy is the only one the helper can swap, so it is the only one worth
        // running; a stale managed build will find the new release and update
        // itself through the normal verified path.
        if (path_exists(managed)) {
            trace(dir, "handover: managed copy exists, relaunching it instead of overwriting");
            HINSTANCE r2 = ShellExecuteA(NULL, "open", managed, NULL, NULL, SW_SHOWNORMAL);
            if ((INT_PTR)r2 > 32) {
                g_updater.state = UPDATE_UP_TO_DATE;
                set_status("Restarting from the update folder\u2026");
                PostQuitMessage(0);
                return true;
            }
            trace(dir, "handover: could not relaunch managed copy, falling back to copy");
        }

        // Copy ourselves to the managed location and hand over to that copy.
        // The old version copied, told the user to go find the other exe, and
        // left the window open on a build that could never update -- which is
        // exactly the dead end the screenshot showed. Launching the managed copy
        // is the one action that actually resolves it, so do that.
        CreateDirectoryA(dir, NULL);
        // bFailIfExists=FALSE means "overwrite if it is already there", which is
        // what we want: the managed file is very likely an older build, and
        // leaving it in place meant relaunching the version the user was trying
        // to get rid of. If the copy fails the managed file is most likely
        // locked -- i.e. already running -- so do not hand over to a build we
        // could not refresh, and do not claim success.
        if (!CopyFileA(self, managed, FALSE)) {
            g_updater.state = UPDATE_FAILED;
            set_status("Could not replace the copy in %LOCALAPPDATA%\\Royal. "
                       "Close any other Royal window, then press again.");
            return false;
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

    char staged_exe[MAX_PATH];
    snprintf(staged_exe, sizeof(staged_exe), "%s\\Royal.exe.next", dir);

    // The payload must already be a verified exe: the worker extracted it from
    // the release archive and checked the PE header before reporting READY.
    // Never re-derive that here, and never treat a download as installable.
    if (!path_exists(staged_exe)) {
        set_status("The downloaded update is missing. Press check again.");
        g_updater.state = UPDATE_FAILED;
        return;
    }
    {
        WIN32_FILE_ATTRIBUTE_DATA fad;
        if (!GetFileAttributesExA(staged_exe, GetFileExInfoStandard, &fad) ||
            fad.nFileSizeLow < 100000u) {
            DeleteFileA(staged_exe);
            set_status("The downloaded update was not a usable build. Press check again.");
            g_updater.state = UPDATE_FAILED;
            return;
        }
        // A staged file now survives restarts, so it could belong to an older
        // attempt. `.next` is written only by a successful download in this
        // process, and every download deletes the previous one first, so a
        // stale file can only exist if an install failed -- in which case the
        // update is still the right one to install. Do NOT try to reason about
        // which build is newer from timestamps: a backwards system clock or a
        // future mtime would refuse a perfectly good update, which is exactly
        // the kind of dead end this release exists to remove.
    }

    // The helper exists solely because Windows will not let a running exe
    // replace itself: something has to outlive this process. Keep it that
    // small. Everything it acts on is already verified, so it does one of two
    // things and logs which.
    //
    // Previous versions had it shell out to `tar -xf` to unpack the zip. When
    // that failed, the following size check was still satisfied by the *old*
    // Royal.exe already sitting at that path, so the swap reported success
    // having installed nothing -- and the rollback then restored the build the
    // user was trying to leave. That is the "restart closes and nothing
    // happens" loop.
    FILE *f = fopen(script, "wb");
    if (!f) {
        set_status("Could not write the update helper");
        g_updater.state = UPDATE_FAILED;
        return;
    }

    DWORD pid = GetCurrentProcessId();

    fprintf(f, "@echo off\r\n");
    fprintf(f, "setlocal\r\n");
    fprintf(f, "cd /d \"%s\"\r\n", dir);
    fprintf(f, "set LOG=\"%s\\royal-update.log\"\r\n", dir);
    fprintf(f, "echo Royal update helper starting > %%LOG%%\r\n");

    // 1+2+3. Wait for the lock to clear, back up, swap -- by RETRYING THE MOVE.
    //
    // Every previous version of this helper tried to detect "has the old process
    // exited?" and then act. That proxy was wrong in three different ways:
    //
    //   * `tasklist | find "<pid>"` is a substring match, so PID 4568 matched
    //     14568 and unrelated columns; the loop could wait on a process that was
    //     long gone, so nothing was ever swapped or relaunched.
    //   * matching tasklist's "No tasks are running" text depends on the Windows
    //     UI language, so it never matched on a non-English install.
    //   * redirecting tasklist to a file does not help either -- it writes that
    //     same INFO line to stdout, so the file is never empty.
    //
    // All three answered a question we do not care about. The only thing that
    // matters is "can the live exe be replaced yet?", and the filesystem answers
    // it directly: moving a running exe fails with a sharing violation. So
    // attempt the move and retry while it fails. No tasklist, no PID parsing,
    // no localisation, no guessing how long a startup takes.
    fprintf(f, "if not exist \"%s\" (\r\n", staged_exe);
    fprintf(f, "  echo FAILED: staged build is gone >> %%LOG%%\r\n");
    fprintf(f, "  goto launch\r\n");
    fprintf(f, ")\r\n");
    fprintf(f, "for %%%%A in (\"%s\") do if %%%%~zA LSS 100000 (\r\n", staged_exe);
    fprintf(f, "  echo FAILED: staged build is too small >> %%LOG%%\r\n");
    fprintf(f, "  goto launch\r\n");
    fprintf(f, ")\r\n");
    fprintf(f, "set TRIES=0\r\n");
    fprintf(f, ":swap\r\n");
    fprintf(f, "if exist \"%s.old\" del /f /q \"%s.old\" >nul 2>&1\r\n", self, self);
    fprintf(f, "move /y \"%s\" \"%s.old\" >nul 2>&1\r\n", self, self);
    fprintf(f, "if exist \"%s.old\" goto have_lock\r\n", self);
    fprintf(f, "set /a TRIES+=1\r\n");
    fprintf(f, "if %%TRIES%% GEQ 60 (\r\n");
    fprintf(f, "  echo FAILED: old process never released the exe >> %%LOG%%\r\n");
    fprintf(f, "  goto launch\r\n");
    fprintf(f, ")\r\n");
    fprintf(f, "timeout /t 1 /nobreak >nul\r\n");
    fprintf(f, "goto swap\r\n");
    fprintf(f, ":have_lock\r\n");
    fprintf(f, "echo Old build released, backup created >> %%LOG%%\r\n");
    fprintf(f, "move /y \"%s\" \"%s\" >nul 2>&1\r\n", staged_exe, self);
    fprintf(f, "if not exist \"%s\" (\r\n", self);
    fprintf(f, "  echo FAILED: could not move the staged build into place >> %%LOG%%\r\n");
    fprintf(f, "  goto failed\r\n");
    fprintf(f, ")\r\n");
    fprintf(f, "for %%%%A in (\"%s\") do if %%%%~zA LSS 100000 (\r\n", self);
    fprintf(f, "  echo FAILED: installed build is too small >> %%LOG%%\r\n");
    fprintf(f, "  goto failed\r\n");
    fprintf(f, ")\r\n");
    fprintf(f, "echo UPDATE OK >> %%LOG%%\r\n");
    fprintf(f, "goto launch\r\n");
    // Any failure after the backup exists must restore it.
    fprintf(f, ":failed\r\n");
    fprintf(f, "echo UPDATE FAILED >> %%LOG%%\r\n");
    fprintf(f, "if not exist \"%s\" (\r\n", self);
    fprintf(f, "  if exist \"%s.old\" move /y \"%s.old\" \"%s\" >nul 2>&1\r\n", self, self, self);
    fprintf(f, ")\r\n");
    fprintf(f, "goto launch\r\n");

    // 4. relaunch. The new build starts; if it dies immediately the old one is
    //    put back so the user is never left with an app that will not open.
    fprintf(f, ":launch\r\n");
    fprintf(f, "start \"\" \"%s\"\r\n", self);
    if (relaunch) {
        // Give the new build time to come up. It used to be 4s, which is shorter
        // than a cold start on a slow disk or an antivirus first-run scan, so a
        // good update could be rolled back for no reason.
        //
        // Liveness is tested the same way the swap is: by what the filesystem
        // says. Holding the exe open is what a running Royal.exe does, so trying
        // to rename it is a reliable probe -- and unlike tasklist it does not
        // depend on output format or UI language.
        fprintf(f, "timeout /t 10 /nobreak >nul\r\n");
        fprintf(f, "set ALIVE=\r\n");
        fprintf(f, "move /y \"%s\" \"%s.probe\" >nul 2>&1\r\n", self, self);
        fprintf(f, "if exist \"%s.probe\" (\r\n", self);
        fprintf(f, "  move /y \"%s.probe\" \"%s\" >nul 2>&1\r\n", self, self);
        fprintf(f, "  set ALIVE=1\r\n");
        fprintf(f, ")\r\n");
        fprintf(f, "if not defined ALIVE (\r\n");
        fprintf(f, "  echo ROLLBACK: replacement is not running after 10s >> %%LOG%%\r\n");
        fprintf(f, "  if exist \"%s.old\" (\r\n", self);
        fprintf(f, "    move /y \"%s\" \"%s.bad\" >nul 2>&1\r\n", self, self);
        fprintf(f, "    move /y \"%s.old\" \"%s\" >nul 2>&1\r\n", self, self);
        fprintf(f, "    start \"\" \"%s\"\r\n", self);
        fprintf(f, "  )\r\n");
        fprintf(f, ")\r\n");
    }
    fprintf(f, "del /f /q \"%%~f0\" >nul 2>&1\r\n");
    fprintf(f, "exit /b 0\r\n");

    fclose(f);

    // "/c" then the path, wrapped in quotes. A second pair of quotes would be
    // wrong (cmd treats a doubled quote as an empty string), so the argument
    // string is exactly: /c "<path>"
    char script_args[MAX_PATH + 8];
    snprintf(script_args, sizeof(script_args), "/c \"%s\"", script);

    SHELLEXECUTEINFOA se;
    memset(&se, 0, sizeof(se));
    se.cbSize = sizeof(se);
    se.fMask = SEE_MASK_FLAG_NO_UI;
    se.lpFile = "cmd.exe";
    // QUOTE THE SCRIPT PATH. This is not cosmetic: %LOCALAPPDATA% is
    // C:\Users\<name>\AppData\Local and a great many Windows account names
    // contain a space. An unquoted path is split by cmd.exe at the space, so it
    // tried to run "C:\Users\John" with "Smith\AppData\..." as arguments,
    // failed immediately, and wrote no log. The app had already quit by then,
    // because ShellExecuteEx had succeeded -- it only started cmd.exe.
    //
    // That is the "closes and never opens again, still the old version" loop:
    // the helper never ran, so nothing was ever swapped or relaunched.
    se.lpParameters = script_args;
    se.lpVerb = "open";
    se.nShow = SW_HIDE;
    trace(dir, "handover: launching helper, script=\"%s\"", script);
    trace(dir, "handover: args=\"%s\"", script_args);

    if (!ShellExecuteExA(&se)) {
        DWORD err = GetLastError();
        trace(dir, "handover: ShellExecuteEx FAILED err=%lu -- staying open", (unsigned long)err);
        snprintf(g_updater.status, sizeof(g_updater.status),
                 "Could not start the update helper (error %lu). Nothing was changed.",
                 (unsigned long)err);
        g_updater.state = UPDATE_FAILED;
        return;
    }

    trace(dir, "handover: ShellExecuteEx ok, waiting for the helper to prove it runs");

    // Do not quit on faith.
    //
    // The helper proves itself by writing its first line to the log. If it does
    // not appear within a couple of seconds, the swap is not going to happen and
    // quitting would leave the user with a closed window, an unchanged app, and
    // no explanation -- exactly the loop this release is fixing.
    char logp[MAX_PATH];
    snprintf(logp, sizeof(logp), "%s\\royal-update.log", dir);
    DeleteFileA(logp);

    // The helper's very first act is to create this file, so its existence is a
    // positive signal that cmd.exe parsed the path and started the script.
    bool started = false;
    for (int i = 0; i < 40; i++) {           // ~2s, 50ms steps
        if (path_exists(logp)) { started = true; break; }
        Sleep(50);
    }
    if (started) trace(dir, "handshake: helper log appeared");

    if (!started) {
        trace(dir, "handover: helper never wrote its log -- staying open");
        snprintf(g_updater.status, sizeof(g_updater.status),
                 "The update helper did not start, so nothing was changed. "
                 "Try again, or install manually from the release page.");
        g_updater.state = UPDATE_FAILED;
        return;
    }

    trace(dir, "handover: helper is running, quitting to let it swap");
    set_status(relaunch ? "Restarting to finish the update…" : "Update will apply on exit");
    if (relaunch) PostQuitMessage(0);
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
