#include "errands.h"

namespace app
{
	void Errands::run(std::function<void()> f)
	{
		std::lock_guard<std::mutex> g(m);
		queue.push_back(std::move(f));
		if (!worker.joinable()) worker = std::thread([this] { work(); });
		cv.notify_one();
	}

	void Errands::work()
	{
		std::unique_lock<std::mutex> g(m);
		for (;;)
		{
			cv.wait(g, [this] { return ending || !queue.empty(); });
			if (queue.empty()) return;
			const auto f = std::move(queue.front());
			queue.pop_front();
			g.unlock();
			f();
			g.lock();
		}
	}

	void Errands::finish()
	{
		{
			std::lock_guard<std::mutex> g(m);
			ending = true;
		}
		cv.notify_one();
		if (worker.joinable()) worker.join();
		ending = false;
	}
}
