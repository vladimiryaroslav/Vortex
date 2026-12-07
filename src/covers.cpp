#include "covers.h"
#include "config.h"
#include <winhttp.h>
#include <cstdio>

namespace {

struct Task {
    ws id;
    ws url;
    ws alt;
};

std::mutex g_mu;
std::condition_variable g_cv;
std::deque<Task> g_q;
int g_pending = 0;
bool g_started = false;
bool g_stop = false;

bool HttpGetFile(const ws& url, const ws& outPath) {
    URL_COMPONENTS uc{};
    uc.dwStructSize = sizeof(uc);
    wchar_t host[256]{};
    wchar_t path[4096]{};
    uc.lpszHostName = host;
    uc.dwHostNameLength = 256;
    uc.lpszUrlPath = path;
    uc.dwUrlPathLength = 4096;
    if (!WinHttpCrackUrl(url.c_str(), (DWORD)url.size(), 0, &uc)) return false;

    HINTERNET ses = WinHttpOpen(L"Vortex/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!ses) return false;
    WinHttpSetTimeouts(ses, 8000, 8000, 10000, 20000);

    bool ok = false;
    HINTERNET con = WinHttpConnect(ses, host, uc.nPort, 0);
    if (con) {
        DWORD flags = (uc.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0;
        HINTERNET req = WinHttpOpenRequest(con, L"GET", path, nullptr, WINHTTP_NO_REFERER,
                                           WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
        if (req) {
            if (WinHttpSendRequest(req, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                                   WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
                WinHttpReceiveResponse(req, nullptr)) {
                DWORD status = 0, len = sizeof(status);
                WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                    WINHTTP_HEADER_NAME_BY_INDEX, &status, &len,
                                    WINHTTP_NO_HEADER_INDEX);
                if (status == 200) {
                    std::string data;
                    data.reserve(256 * 1024);
                    for (;;) {
                        DWORD avail = 0;
                        if (!WinHttpQueryDataAvailable(req, &avail) || avail == 0) break;
                        size_t off = data.size();
                        data.resize(off + avail);
                        DWORD got = 0;
                        if (!WinHttpReadData(req, &data[off], avail, &got)) {
                            data.resize(off);
                            break;
                        }
                        data.resize(off + got);
                        if (data.size() > 16 * 1024 * 1024) { data.clear(); break; }
                    }
                    if (data.size() > 1024) {
                        ok = WriteFileBytes(outPath, data);
                    }
                }
            }
            WinHttpCloseHandle(req);
        }
        WinHttpCloseHandle(con);
    }
    WinHttpCloseHandle(ses);
    return ok;
}

void Worker() {
    for (;;) {
        Task t;
        {
            std::unique_lock<std::mutex> lk(g_mu);
            g_cv.wait(lk, [] { return g_stop || !g_q.empty(); });
            if (g_stop && g_q.empty()) return;
            t = g_q.front();
            g_q.pop_front();
        }
        ws out = CoversDir() + L"\\" + t.id + L".jpg";
        bool ok = HttpGetFile(t.url, out);
        if (!ok && !t.alt.empty()) ok = HttpGetFile(t.alt, out);
        if (!ok) {
            std::error_code ec;
            fs::remove(out, ec);
            WriteFileBytes(out + L".missing", "x");
        }
        {
            std::lock_guard<std::mutex> lk(g_mu);
            if (g_pending > 0) --g_pending;
        }
    }
}

} // namespace

void CoversInit() {
    if (g_started) return;
    g_started = true;
    for (int i = 0; i < 2; ++i) std::thread(Worker).detach();
}

void CoversQueue(const ws& id, const ws& url, const ws& altUrl) {
    if (id.empty() || url.empty()) return;
    EnsureDirs();
    ws base = CoversDir() + L"\\" + id;
    std::error_code ec;
    if (fs::exists(base + L".jpg", ec) || fs::exists(base + L".png", ec) ||
        fs::exists(base + L".jpg.missing", ec))
        return;

    std::lock_guard<std::mutex> lk(g_mu);
    for (auto& t : g_q)
        if (t.id == id) return;
    g_q.push_back({id, url, altUrl});
    ++g_pending;
    g_cv.notify_one();
}

int CoversPending() {
    std::lock_guard<std::mutex> lk(g_mu);
    return g_pending;
}

void CoversClear() {
    EnsureDirs();
    std::error_code ec;
    fs::directory_iterator it(CoversDir(), ec);
    if (ec) return;
    for (auto end = fs::directory_iterator(); it != end; it.increment(ec)) {
        if (ec) { ec.clear(); continue; }
        std::error_code e2;
        if (it->is_regular_file(e2)) fs::remove(it->path(), e2);
    }
}
