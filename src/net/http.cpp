#include "http.h"

#include <curl/curl.h>
#include <sys/stat.h>

#include <cerrno>
#include <cstdio>
#include <cstring>

#include "util.h"

namespace kn {

namespace {

const char* const USER_AGENT = "Knihovnicek-PocketBook (+https://github.com/misko903/knihovnicek)";

// CA bundles tried when the system default does not verify the server.
const char* const CA_CANDIDATES[] = {
    "/mnt/ext1/applications/knihovnicek/cacert.pem",
    "/etc/ssl/certs/ca-certificates.crt",
    "/etc/ssl/cert.pem",
    "/ebrmain/config/ssl/cacert.pem",
    nullptr,
};

bool isCaError(int rc) {
    return rc == CURLE_SSL_CACERT_BADFILE || rc == 60 /* CURLE_SSL_CACERT / PEER_FAILED_VERIFICATION */ ||
           rc == CURLE_SSL_CERTPROBLEM;
}

bool fileExists(const char* path) {
    struct stat st;
    return stat(path, &st) == 0 && S_ISREG(st.st_mode);
}

size_t writeString(char* ptr, size_t size, size_t n, void* user) {
    static_cast<std::string*>(user)->append(ptr, size * n);
    return size * n;
}

size_t writeFile(char* ptr, size_t size, size_t n, void* user) {
    return std::fwrite(ptr, size, n, static_cast<FILE*>(user)) * size;
}

size_t writeHeader(char* ptr, size_t size, size_t n, void* user) {
    auto* r = static_cast<HttpResponse*>(user);
    std::string line(ptr, size * n);
    size_t colon = line.find(':');
    if (line.compare(0, 5, "HTTP/") == 0) {  // a new answer (after a redirect)
        r->contentType.clear();
        r->contentDisposition.clear();
        r->location.clear();
    } else if (colon != std::string::npos) {
        std::string name = toLower(line.substr(0, colon));
        std::string value = trim(line.substr(colon + 1));
        if (name == "content-type") r->contentType = value;
        else if (name == "content-disposition") r->contentDisposition = value;
        else if (name == "location") r->location = value;
    }
    return size * n;
}

const long STALLED_S = 30;

struct Headers {
    curl_slist* list = nullptr;
    ~Headers() { curl_slist_free_all(list); }
};

void common(CURL* c, long timeoutSec, bool follow, void* share) {
    curl_easy_setopt(c, CURLOPT_USERAGENT, USER_AGENT);
    curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, follow ? 1L : 0L);
    if (share) {
        curl_easy_setopt(c, CURLOPT_SHARE, static_cast<CURLSH*>(share));
        curl_easy_setopt(c, CURLOPT_COOKIEFILE, "");  // switches the cookie engine on
    }
    curl_easy_setopt(c, CURLOPT_MAXREDIRS, 10L);
    curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 30L);
    curl_easy_setopt(c, CURLOPT_TIMEOUT, timeoutSec);
    curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(c, CURLOPT_ACCEPT_ENCODING, "");
}

// Reports the received bytes and aborts the transfer once the cancel flag is set (curl calls it
// about once a second also while connecting).
int progress(void* user, curl_off_t dltotal, curl_off_t dlnow, curl_off_t, curl_off_t) {
    const auto* p = static_cast<const Http::Progress*>(user);
    if (p->now) p->now->store(static_cast<long long>(dlnow));
    if (p->total) p->total->store(static_cast<long long>(dltotal));
    return p->cancel && p->cancel->load() ? 1 : 0;
}

}  // namespace

void Http::globalInit() { curl_global_init(CURL_GLOBAL_DEFAULT); }
Http::Http() {}
Http::~Http() {
    if (share_) curl_share_cleanup(static_cast<CURLSH*>(share_));
}

void Http::enableCookies() {
    if (share_) return;
    CURLSH* sh = curl_share_init();
    if (!sh) return;
    curl_share_setopt(sh, CURLSHOPT_SHARE, CURL_LOCK_DATA_COOKIE);
    share_ = sh;
}

void Http::setCookie(const std::string& host, const std::string& name, const std::string& value) {
    if (!share_) return;
    CURL* c = curl_easy_init();
    if (!c) return;
    curl_easy_setopt(c, CURLOPT_SHARE, static_cast<CURLSH*>(share_));
    curl_easy_setopt(c, CURLOPT_COOKIEFILE, "");
    // Netscape cookie file line: domain, include subdomains, path, secure, expiry, name, value
    std::string line = host + "\tFALSE\t/\tFALSE\t0\t" + name + "\t" + value;
    curl_easy_setopt(c, CURLOPT_COOKIELIST, line.c_str());
    curl_easy_cleanup(c);
}

int Http::perform(void* handle, std::string& err) {
    CURL* c = static_cast<CURL*>(handle);
    if (progress_.cancel || progress_.now || progress_.total) {
        curl_easy_setopt(c, CURLOPT_NOPROGRESS, 0L);
        curl_easy_setopt(c, CURLOPT_XFERINFOFUNCTION, progress);
        curl_easy_setopt(c, CURLOPT_XFERINFODATA, &progress_);
        if (progress_.cancel && progress_.cancel->load()) {
            err = "cancelled";
            return CURLE_ABORTED_BY_CALLBACK;
        }
    }
    if (debug_) {
        curl_easy_setopt(c, CURLOPT_VERBOSE, 1L);
        curl_easy_setopt(c, CURLOPT_STDERR, debug_);
    }
    if (!caFile_.empty()) curl_easy_setopt(c, CURLOPT_CAINFO, caFile_.c_str());
    int rc = curl_easy_perform(c);
    if (isCaError(rc) && !caResolved_) {
        for (const char* const* p = CA_CANDIDATES; *p; ++p) {
            if (!fileExists(*p)) continue;
            curl_easy_setopt(c, CURLOPT_CAINFO, *p);
            rc = curl_easy_perform(c);
            if (!isCaError(rc)) {
                caFile_ = *p;
                break;
            }
        }
    }
    if (!isCaError(rc)) caResolved_ = true;
    if (rc == CURLE_ABORTED_BY_CALLBACK) {
        err = "cancelled";
    } else if (rc != CURLE_OK) {
        char buf[64];
        std::snprintf(buf, sizeof buf, "curl %d: ", rc);
        err = std::string(buf) + curl_easy_strerror(static_cast<CURLcode>(rc));
        if (isCaError(rc)) err += " (CA: " + (caFile_.empty() ? std::string("system") : caFile_) + ")";
    }
    return rc;
}

bool Http::request(const std::string& method, const std::string& url, const std::vector<std::string>& headers,
                   const std::string& body, long timeoutSec, HttpResponse& out, std::string& err) {
    CURL* c = curl_easy_init();
    if (!c) {
        err = "curl_easy_init failed";
        return false;
    }
    out = HttpResponse();
    Headers h;
    for (const auto& line : headers) h.list = curl_slist_append(h.list, line.c_str());
    common(c, timeoutSec, follow_, share_);
    curl_easy_setopt(c, CURLOPT_URL, url.c_str());
    curl_easy_setopt(c, CURLOPT_HTTPHEADER, h.list);
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, writeString);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, &out.body);
    curl_easy_setopt(c, CURLOPT_HEADERFUNCTION, writeHeader);
    curl_easy_setopt(c, CURLOPT_HEADERDATA, &out);
    if (method == "POST") {
        curl_easy_setopt(c, CURLOPT_POST, 1L);
        curl_easy_setopt(c, CURLOPT_POSTFIELDS, body.c_str());
        curl_easy_setopt(c, CURLOPT_POSTFIELDSIZE, static_cast<long>(body.size()));
    }
    // A CA retry inside perform() is safe: a failed TLS handshake writes no body.
    int rc = perform(c, err);
    curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &out.code);
    curl_easy_cleanup(c);
    return rc == CURLE_OK;
}

bool Http::download(const std::string& url, const std::string& finalPathNoExt, long timeoutSec, std::string& ext,
                    std::string& err) {
    std::string part = finalPathNoExt + ".part";
    HttpResponse r;
    if (!fetchPart(url, part, timeoutSec, r, err)) return false;
    ext = extensionFor(r.contentType, r.contentDisposition);
    return finishPart(part, finalPathNoExt + ext, err);
}

bool Http::fetchFile(const std::string& url, const std::string& path, long timeoutSec, std::string& err) {
    HttpResponse r;
    return fetchPart(url, path + ".part", timeoutSec, r, err) && finishPart(path + ".part", path, err);
}

bool Http::finishPart(const std::string& part, const std::string& final, std::string& err) {
    std::remove(final.c_str());
    if (std::rename(part.c_str(), final.c_str()) != 0) {
        err = "rename failed: " + std::string(std::strerror(errno));
        std::remove(part.c_str());
        return false;
    }
    return true;
}

bool Http::fetchPart(const std::string& url, const std::string& part, long timeoutSec, HttpResponse& r,
                     std::string& err) {
    FILE* f = std::fopen(part.c_str(), "wb");
    if (!f) {
        err = "cannot write " + part + ": " + std::strerror(errno);
        return false;
    }
    CURL* c = curl_easy_init();
    if (!c) {
        std::fclose(f);
        std::remove(part.c_str());
        err = "curl_easy_init failed";
        return false;
    }
    r = HttpResponse();
    common(c, timeoutSec, follow_, share_);
    curl_easy_setopt(c, CURLOPT_URL, url.c_str());
    // without Wi-Fi no error comes by itself: half a minute without data ends the transfer (curl 28)
    curl_easy_setopt(c, CURLOPT_LOW_SPEED_LIMIT, 1L);
    curl_easy_setopt(c, CURLOPT_LOW_SPEED_TIME, STALLED_S);
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, writeFile);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, f);
    curl_easy_setopt(c, CURLOPT_HEADERFUNCTION, writeHeader);
    curl_easy_setopt(c, CURLOPT_HEADERDATA, &r);
    int rc = perform(c, err);
    curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &r.code);
    curl_easy_cleanup(c);
    bool closed = std::fclose(f) == 0;
    if (rc != CURLE_OK || r.code >= 300 || !closed) {
        std::remove(part.c_str());
        if (rc == CURLE_OK) err = r.code >= 300 ? "HTTP " + std::to_string(r.code) : "write failed";
        return false;
    }
    return true;
}

}  // namespace kn
