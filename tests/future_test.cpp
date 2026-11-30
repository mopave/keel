#include<atomic>
#include<chrono>
#include<cstdio>
#include<stdexcept>
#include<string>
#include<thread>
#include<vector>

#include"core/thread_pool.h"

namespace {

int g_failed = 0;

void check(bool ok, const char* name) {
	std::printf("[%s] %s\n", ok ? "PASS" : "FALL", name);
	if (!ok) {
		++g_failed;
	}
}

}

int main() {
	keel::thread_pool pool(4);

	//1.取返回值
	{
		auto fut = pool.submit([] {return 42; });
		const int v = fut.get();
		check(v == 42, "1. return value");
	}

	//2.get() 阻塞直到完成
	{
		const auto t0 = std::chrono::steady_clock::now();
		auto fut = pool.submit([] {
			std::this_thread::sleep_for(std::chrono::milliseconds(200));
			return 1;
		});
		fut.get();
		const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
		std::printf("    waited %lld ms (expect >= 190)\n", static_cast<long long>(ms));
		check(ms >= 190, "2. get() blocks until done");
	}

	//3.异常跨线程传播
	{
		auto fut = pool.submit([]() -> int {throw std::runtime_error("boom"); });

		bool caught = false;
		std::string msg;
		try {
			(void)fut.get();
		}
		catch (const std::runtime_error& e) {
			caught = true;
			msg = e.what();
		}
		std::printf("    caught: \"%s\"\n", msg.c_str());
		check(caught && msg == "boom", "3. exception propagates via future");
	}

	//4.void 任务
	{
		std::atomic<bool> ran{ false };
		auto fut = pool.submit([&ran] {ran.store(true); });
		fut.get();
		check(ran.load(), "4. void task");
	}

	//5.批量任务
	{
		std::vector<std::future<int>> futs;
		futs.reserve(100);
		for (int i = 0; i < 100; ++i) {
			futs.push_back(pool.submit([i] {return i * i; }));
		}

		long long sum = 0;
		for (auto& f : futs) {
			sum += f.get();
		}
		check(sum == 328350, "5. 100 tasks, sum of squares");
	}

	//6.关闭后 submit
	{
		pool.shutdown();

		bool threw = false;
		try {
			auto fut = pool.submit([] {return 1; });
			(void)fut;
		}
		catch (const std::runtime_error& e) {
			threw = true;
			std::printf("    threw: \"%s\"\n", e.what());
		}
		check(threw, "6. submit after shutdown throws");
	}

	std::printf("\n%s (%d failed)\n", g_failed == 0 ? "ALL PASSED" : "SOME FAILED", g_failed);
	return g_failed == 0 ? 0 : 1;
}