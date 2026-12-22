#include "core/block_pool.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <latch>
#include <thread>
#include <unordered_set>
#include <vector>

using clk = std::chrono::steady_clock;

static double per_op(clk::time_point t0, long long ops) {
	const auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(clk::now() - t0).count();
	return double(ns) / double(ops);
}

// 1线程：直接 new/delete
static double bench_new(int threads, long long per_thread) {
	std::atomic<long long> acc{ 0 };
	std::latch ready(threads);
	std::latch go(1);
	std::vector<std::thread> ts;

	for (int t = 0; t < threads; ++t) {
		ts.emplace_back([&acc, &ready, &go, per_thread] {
			ready.count_down();
			go.wait();
			long long local = 0;
			for (long long i = 0; i < per_thread; ++i) {
				char* p = new char[64];
				p[0] = static_cast<char>(i);
				local += p[0];
				delete[] p;
			}
			acc += local;
		});
	}

	ready.wait();
	const auto t0 = clk::now();
	go.count_down();
	for (auto& th : ts) th.join();

	const double r = per_op(t0, per_thread * threads * 2);
	if (acc.load() == 123456789) std::printf("");
	return r;
}

// N线程：抢同一把锁的池
static double bench_pool(keel::locked_block_pool& pool, int threads, long long per_thread) {
	std::atomic<long long> acc{ 0 };
	std::latch ready(threads);
	std::latch go(1);
	std::vector<std::thread> ts;

	for (int t = 0; t < threads; ++t) {
		ts.emplace_back([&acc, &pool, &ready, &go, per_thread] {
			ready.count_down();
			go.wait();
			long long local = 0;
			for (long long i = 0; i < per_thread; ++i) {
				char* p = static_cast<char*>(pool.allocate());
				p[0] = static_cast<char>(i);
				local += p[0];
				pool.deallocate(p);
			}
			acc += local;
		});
	}

	ready.wait();
	const auto t0 = clk::now();
	go.count_down();
	for (auto& th : ts) th.join();

	const double r = per_op(t0, per_thread * threads * 2);
	if (acc.load() == 123456789) std::printf("");
	return r;
}

int main() {
	const long long per_thread = 250000;

	for (int threads : { 1, 4 }) {
		keel::locked_block_pool pool(64);
		std::printf("=== threads=%d ===\n", threads);
		std::printf("new/delete  : %6.2f ns/op\n", bench_new(threads, per_thread));
		std::printf("locked pool : %6.2f ns/op\n", bench_pool(pool, threads, per_thread));
	}

	// 正确性：4 个线程各拿 4096 块，全局查重
	{
		keel::locked_block_pool pool(64);
		std::vector<std::vector<void*>> parts(4);
		std::vector<std::thread> ts;
		for (int t = 0; t < 4; ++t) {
			ts.emplace_back([&pool, &parts, t] {
				parts[t].resize(4096);
				for (auto& p : parts[t]) p = pool.allocate();
				});
		}
		for (auto& th : ts) th.join();

		std::unordered_set<void*> seen;
		bool distinct = true;
		for (auto& part : parts) {
			for (void* p : part) {
				if (!seen.insert(p).second) distinct = false;
			}
		}
		std::printf("sanity distinct=%d blocks=%zu free=%zu\n",
			distinct ? 1 : 0, pool.block_count(), pool.free_count());

		for (auto& part : parts) {
			for (void* p : part) pool.deallocate(p);
		}
		std::printf("after release free=%zu\n", pool.free_count());
	}
	return 0;
}
