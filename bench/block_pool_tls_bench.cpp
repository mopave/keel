#include "core/block_pool.h"
#include "core/sharded_block_pool.h"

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

template <class Alloc, class Free>
static double bench(int threads, long long per_thread, Alloc alloc, Free free_fn) {
	std::atomic<long long> acc{ 0 };
	std::latch ready(threads);
	std::latch go(1);
	std::vector<std::thread> ts;

	for (int t = 0; t < threads; ++t) {
		ts.emplace_back([&acc, &ready, &go, &alloc, &free_fn, per_thread] {
			ready.count_down();
			go.wait();
			long long local = 0;
			for (long long i = 0; i < per_thread; ++i) {
				char* p = static_cast<char*>(alloc());
				p[0] = static_cast<char>(i);
				local += p[0];
				free_fn(p);
			}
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
		std::printf("=== threads=%d ===\n", threads);

		std::printf("new/delete       : %6.2f ns/op\n",
			bench(threads, per_thread,
				[] { return static_cast<void*>(new char[64]); },
				[](void* p) { delete[] static_cast<char*>(p); }));

		keel::locked_block_pool locked(64);
		std::printf("locked pool      : %6.2f ns/op\n",
			bench(threads, per_thread,
				[&locked] { return locked.allocate(); },
				[&locked](void* p) { locked.deallocate(p); }));

		keel::sharded_block_pool sharded(64);
		std::printf("sharded pool     : %6.2f ns/op\n",
			bench(threads, per_thread,
				[&sharded] { return sharded.allocate(); },
				[&sharded](void* p) { sharded.deallocate(p); }));
	}

	// 正确性 1：4 线程各拿 4096 块，全局查重
	{
		keel::sharded_block_pool pool(64);
		const std::size_t per = 4096;
		std::vector<std::vector<void*>> parts(4);
		std::vector<std::thread> ts;
		for (int t = 0; t < 4; ++t) {
			ts.emplace_back([&pool, &parts, t, per] {
				parts[t].resize(per);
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
		std::printf("sanity distinct=%d blocks=%zu\n", distinct ? 1 : 0, pool.block_count());

		// 跨线程释放：线程 t 释放线程 (t+1)%4 拿到的块
		ts.clear();
		for (int t = 0; t < 4; ++t) {
			ts.emplace_back([&pool, &parts, t] {
				auto& other = parts[(t + 1) % 4];
				for (void* p : other) pool.deallocate(p);
				});
		}
		for (auto& th : ts) th.join();

		const std::size_t before = pool.block_count();
		std::vector<void*> again;
		for (std::size_t i = 0; i < per * 4; ++i) again.push_back(pool.allocate());
		std::unordered_set<void*> seen2;
		bool distinct2 = true;
		for (void* p : again) {
			if (!seen2.insert(p).second) distinct2 = false;
		}
		std::printf("after cross free: distinct=%d blocks_before=%zu blocks_after=%zu\n",
			distinct2 ? 1 : 0, before, pool.block_count());
		for (void* p : again) pool.deallocate(p);
	}

	// 正确性 2：线程退出时缓存里的块应归还给共享 arena
	{
		keel::sharded_block_pool p(64);
		std::thread([&p] {
			for (int i = 0; i < 100; ++i) (void)p.allocate();
			}).join();
		const std::size_t before = p.block_count();
		std::vector<void*> v;
		for (int i = 0; i < 100; ++i) v.push_back(p.allocate());
		std::printf("thread exit reuse: before=%zu after=%zu\n", before, p.block_count());
		for (void* x : v) p.deallocate(x);
	}

	return 0;
}