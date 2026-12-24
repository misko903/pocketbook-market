// Small HTTPS client on top of libcurl.
#pragma once
#include <atomic>
#include <cstdio>
#include <string>
#include <vector>

namespace kn {

struct HttpResponse {
    long code = 0;
    std::string body, contentType, contentDisposition;
    std::string location;  // Location header of the last answer (redirects not followed)
};

class Http {
public:
    // Call once from the main thread before any Http is used (curl_global_init is not thread-safe).
    static void globalInit();
    Http();
    ~Http();
    // While *cancel is true every transfer stops with err "cancelled".
    void setCancel(const std::atomic<bool>* cancel) { progress_.cancel = cancel; }
    // Bytes received / expected (0 when unknown) of the running transfer are stored here.
    void setProgress(std::atomic<long long>* now, std::atomic<long long>* total) {
        progress_.now = now;
        progress_.total = total;
    }
    struct Progress {
        const std::atomic<bool>* cancel = nullptr;
        std::atomic<long long>* now = nullptr;
        std::atomic<long long>* total = nullptr;
    };
    // Keeps cookies between this object's requests (off by default).
    void enableCookies();
    // Adds a cookie for host (without scheme, e.g. "katalog.tsk.sk"); needs enableCookies().
    void setCookie(const std::string& host, const std::string& name, const std::string& value);
    // false: redirects are returned (code 3xx + location) instead of followed. Default true.
    void setFollowRedirects(bool follow) { follow_ = follow; }
    // curl's verbose output goes to this file (diagnostics); nullptr switches it off.
    // Never on an object that sends passwords or cookies: verbose output prints the headers.
    void setDebugFile(FILE* f) { debug_ = f; }
    Http(const Http&) = delete;
    Http& operator=(const Http&) = delete;

    // method "GET" or "POST"; body is sent for POST. Follows redirects.
    bool request(const std::string& method, const std::string& url, const std::vector<std::string>& headers,
                 const std::string& body, long timeoutSec, HttpResponse& out, std::string& err);
    // Downloads url into finalPathNoExt + ".part", then renames it to finalPathNoExt + ext
    // (ext from the answer's headers). On failure the .part file is removed.
    bool download(const std::string& url, const std::string& finalPathNoExt, long timeoutSec, std::string& ext,
                  std::string& err);

    // Downloads url into path (via path + ".part", removed on failure).
    bool fetchFile(const std::string& url, const std::string& path, long timeoutSec, std::string& err);

private:
    bool fetchPart(const std::string& url, const std::string& part, long timeoutSec, HttpResponse& r,
                   std::string& err);
    bool finishPart(const std::string& part, const std::string& final, std::string& err);
    // Runs the prepared handle; retries with a bundled CA file when the system one fails.
    int perform(void* curl, std::string& err);
    std::string caFile_;  // empty: system default
    bool caResolved_ = false;
    FILE* debug_ = nullptr;
    void* share_ = nullptr;  // CURLSH* holding the cookies, nullptr = no cookies
    bool follow_ = true;
    Progress progress_;
};

}  // namespace kn
