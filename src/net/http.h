#pragma once
#include <atomic>
#include <functional>
#include <string>
#include <vector>

typedef void CURL;

namespace app
{
	struct HttpResult
	{
		long status = 0;	// 0: no answer (error says why)
		std::string body, error;
		bool ok() const { return status >= 200 && status < 300; }
	};

	// One connection's worth of HTTPS over BananaOS's own libcurl, for the app's updates: nothing else here needs a network.
	// Blocking, so only for a worker thread, one Http per thread (a handle isn't shared). Certificates are always checked.
	class Http
	{
	public:
		explicit Http(const std::atomic<bool>* abort = nullptr) : abort(abort) {}
		~Http();
		Http(const Http&) = delete;
		Http& operator=(const Http&) = delete;

		HttpResult get(const std::string& url, const std::vector<std::string>& headers);	// (never redirected: from there or not at all)
		// A file, from that byte on: redirects are followed (to https alone). take: false ends it
		HttpResult download(const std::string& url, long long from, const std::function<bool(const char*, size_t)>& take);
		bool stopped() const { return abort && *abort; }

	private:
		bool prepare(const std::string& url, char* err);
		HttpResult perform(const char* err);
		CURL* h = nullptr;
		const std::atomic<bool>* abort;	// set: the transfer ends within a second
	};

	void httpInit();	// once, before any thread
	// "https://api.github.com" as it is. Only in a build for this computer's tests (never the handheld's), APP_TEST_API puts a
	// stand-in server in its place
	std::string server(const char* real);
}
