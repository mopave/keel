#include<atomic>
#include<chrono>
#include<cstdio>
#include<thread>
#include<vector>

#include"core/thread_pool.h"

namespace {

constexpr int kTasks = 10000;

volatile long long sink = 0;

void work(int i) {
	long long s = 0;
	for (int k = 0; k < 200; ++k) {
		s += (i * k) % 7;
	}
	sink += s;
}

double ms_since(std::chrono::steady_clock::time_point t0) {
	return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

} //namespace

int main() {
	std::printf("task = %d, hardware threads = %u\n\n",
		kTasks, std::thread::hardware_concurrency());

	// 每个任务开一条线程
	{
		auto t0 = std::chrono::steady_clock::now();

		std::vector<std::thread> ts;
		ts.reserve(kTasks);
		for (int i = 0; i < kTasks; ++i) {
			ts.emplace_back(work, i);
		}
		for (auto& t : ts) t.join();

		std::printf("A one-thread-per-task : %8.1f ms\n", ms_since(t0));
	}

	// 线程池
	{
		std::atomic<int> done{ 0 };
		auto t0 = std::chrono::steady_clock::now();

		{
			keel::thread_pool pool(std::thread::hardware_concurrency());
			for (int i = 0; i < kTasks; ++i) {
				pool.submit([i, &done] {
					work(i);
					done.fetch_add(1, std::memory_order_relaxed);
				});
			}

			while (done.load(std::memory_order_relaxed) < kTasks) {
				std::this_thread::yield();
			}
		}

		std::printf("B thread pool         : %8.1f ms\n", ms_since(t0));
	}

	return 0;
}