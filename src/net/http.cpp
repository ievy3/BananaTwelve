#include "net/http.h"
#include "version.h"
#include <cstdlib>
#include <curl/curl.h>
#include <unistd.h>

namespace app
{
	void httpInit() { curl_global_init(CURL_GLOBAL_DEFAULT); }

	// the system's certificates, nullptr: libcurl's own default
	static const char* caBundle()
	{
		static const char* const path = []() -> const char* {
			for (const char* p : {"/etc/ssl/certs/ca-certificates.crt", "/etc/ssl/cert.pem"})
				if (access(p, R_OK) == 0) return p;
			return nullptr;
		}();
		return path;
	}

	std::string server(const char* real)
	{
#ifdef APP_TEST_HOOKS
		if (const char* e = getenv("APP_TEST_API")) return e;
#endif
		return real;
	}

	static size_t onBody(char* p, size_t sz, size_t n, void* u)
	{
		constexpr size_t MOST = 4u << 20;	// of an answer: far more than any of these is
		std::string& out = *(std::string*)u;
		if (out.size() + sz * n > MOST) return 0;
		out.append(p, sz * n);
		return sz * n;
	}
	static size_t onPiece(char* p, size_t sz, size_t n, void* u) { return (*(const std::function<bool(const char*, size_t)>*)u)(p, sz * n) ? sz * n : 0; }
	static int onProgress(void* u, curl_off_t, curl_off_t, curl_off_t, curl_off_t) { return ((const Http*)u)->stopped(); }

	Http::~Http() { if (h) curl_easy_cleanup(h); }

	bool Http::prepare(const std::string& url, char* err)
	{
		if (!h) h = curl_easy_init();
		if (!h) return false;
		curl_easy_reset(h);	// (the connection is kept)
		static const std::string agent = std::string(APP) + "/" + VERSION + (*REPOSITORY ? std::string(" (+https://github.com/") + REPOSITORY + ")" : "");
		curl_easy_setopt(h, CURLOPT_URL, url.c_str());
		curl_easy_setopt(h, CURLOPT_USERAGENT, agent.c_str());
		curl_easy_setopt(h, CURLOPT_PROTOCOLS_STR, "https");
#ifdef APP_TEST_HOOKS
		if (getenv("APP_TEST_API")) curl_easy_setopt(h, CURLOPT_PROTOCOLS_STR, "https,http");
#endif
		curl_easy_setopt(h, CURLOPT_FOLLOWLOCATION, 0L);
		curl_easy_setopt(h, CURLOPT_NOSIGNAL, 1L);
		curl_easy_setopt(h, CURLOPT_CONNECTTIMEOUT, 8L);
		curl_easy_setopt(h, CURLOPT_ERRORBUFFER, err);
		if (caBundle()) curl_easy_setopt(h, CURLOPT_CAINFO, caBundle());
		curl_easy_setopt(h, CURLOPT_NOPROGRESS, 0L);
		curl_easy_setopt(h, CURLOPT_XFERINFOFUNCTION, onProgress);
		curl_easy_setopt(h, CURLOPT_XFERINFODATA, this);
		return true;
	}

	HttpResult Http::perform(const char* err)
	{
		HttpResult r;
		const CURLcode c = curl_easy_perform(h);
		if (c == CURLE_OK) curl_easy_getinfo(h, CURLINFO_RESPONSE_CODE, &r.status);
		else r.error = *err ? err : curl_easy_strerror(c);
		curl_easy_reset(h);	// (what it was given for this is about to go)
		return r;
	}

	HttpResult Http::get(const std::string& url, const std::vector<std::string>& headers)
	{
		char err[CURL_ERROR_SIZE] = "";
		if (!prepare(url, err)) return {0, "", "curl"};
		curl_slist* list = nullptr;
		for (auto& s : headers) list = curl_slist_append(list, s.c_str());
		std::string body;
		curl_easy_setopt(h, CURLOPT_HTTPHEADER, list);
		curl_easy_setopt(h, CURLOPT_ACCEPT_ENCODING, "");
		curl_easy_setopt(h, CURLOPT_TIMEOUT_MS, 10000L);
		curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, onBody);
		curl_easy_setopt(h, CURLOPT_WRITEDATA, &body);
		HttpResult r = perform(err);
		r.body = std::move(body);
		curl_slist_free_all(list);
		return r;
	}

	HttpResult Http::download(const std::string& url, long long from, const std::function<bool(const char*, size_t)>& take)
	{
		char err[CURL_ERROR_SIZE] = "";
		if (!prepare(url, err)) return {0, "", "curl"};
		curl_easy_setopt(h, CURLOPT_FOLLOWLOCATION, 1L);
		curl_easy_setopt(h, CURLOPT_REDIR_PROTOCOLS_STR, "https");
		curl_easy_setopt(h, CURLOPT_MAXREDIRS, 4L);
		curl_easy_setopt(h, CURLOPT_FAILONERROR, 1L);
		curl_easy_setopt(h, CURLOPT_RESUME_FROM_LARGE, (curl_off_t)from);
		curl_easy_setopt(h, CURLOPT_LOW_SPEED_LIMIT, 500L);
		curl_easy_setopt(h, CURLOPT_LOW_SPEED_TIME, 10L);
		curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, onPiece);
		curl_easy_setopt(h, CURLOPT_WRITEDATA, (void*)&take);
		return perform(err);
	}
}
