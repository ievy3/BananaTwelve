#pragma once
#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>

namespace app
{
	// Small work that mustn't hold up what's drawn, like a file that goes to a slow card: one after another, in the order it
	// was given, on a thread of its own. Nothing on screen may be touched from it.
	class Errands
	{
	public:
		~Errands() { finish(); }
		void run(std::function<void()> f);
		void finish();	// waits till all of it is done

	private:
		void work();
		std::mutex m;
		std::condition_variable cv;
		std::deque<std::function<void()>> queue;
		std::thread worker;	// (none before there's something to do)
		bool ending = false;
	};
}
