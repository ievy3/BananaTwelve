#pragma once
#include "jobs.h"
#include "update.h"
#include <atomic>
#include <functional>
#include <memory>
#include <string>

namespace app
{
	// Looks a while after the start and fetches what's new, by itself or when it's asked to. All of it on the main thread.
	class Updater
	{
	public:
		enum State { Off, Idle, Looking, Latest, None, Found, Loading, Ready, Failed };
		void start(const std::string& programDir, Jobs* jobs, std::function<void(const std::string&, int)> tell, std::function<void()> changed);
		void tick(int64_t now, bool automatic, bool quiet, bool online);	// quiet: nobody is at a game. Else a download rests, too
		void press();	// what its button does now (Ready: the app restarts, which isn't done here)
		State state() const { return now; }
		int loaded() const { return *percent; }
		Release release;	// Found, Loading
		std::string problem;	// Failed

	private:
		void look(bool asked);
		void load(bool asked);
		void later(const std::string& why);	// when to look again by itself
		Jobs* jobs = nullptr;
		State now = Off;
		std::string folder;
		int64_t at = 0;	// when it does something by itself; 0: not
		int shown = 0, fails = 0;
		std::string ready;	// the version that has come, until it can be said
		const std::shared_ptr<std::atomic<bool>> hold = std::make_shared<std::atomic<bool>>(false);
		const std::shared_ptr<std::atomic<int>> percent = std::make_shared<std::atomic<int>>(0);
		std::function<void(const std::string&, int)> tell;
		std::function<void()> changed;
	};
}
