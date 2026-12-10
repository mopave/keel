#include "core/block_pool.h"

#include <chrono>
#include <cstdio>
#include <vector>

using clk = std::chrono::steady_clock;

static double per_op(clk::time_point t0, long long n) {
	const auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(clk::now() - t0).count();
	return double(ns) / double(n);
}

static double bench_new_immediate(long long n) {
	long long acc = 0;
	const auto t0 = clk::now();
	for (long long i = 0; i < n; ++i) {
		char* p = new char[64];
		p[0] = static_cast<char>(i);
		acc += p[0];
		delete[] p;
	}
	const double r = per_op(t0, n * 2);
	if (acc == 123456789) std::printf("");
	return r;
}

static double bench_pool_immediate(keel::block_pool& pool, long long n) {
	long long acc = 0;
	const auto t0 = clk::now();
	for (long long i = 0; i < n; ++i) {
		char* p = static_cast<char*>(pool.allocate());
		p[0] = static_cast<char>(i);
		acc += p[0];
		pool.deallocate(p);
	}
	const double r = per_op(t0, n * 2);
	if (acc == 123456789) std::printf("");
	return r;
}

// 同时持有 k 块，再全部释放，循环 rounds 轮——模拟"缓冲区工作集"
static double bench_new_churn(int k, int rounds) {
	std::vector<char*> v(static_cast<std::size_t>(k));
	long long acc = 0;
	const auto t0 = clk::now();
	for (int r = 0; r < rounds; ++r) {
		for (int i = 0; i < k; ++i) {
			v[i] = new char[64];
			v[i][0] = static_cast<char>(i);
		}
		for (int i = 0; i < k; ++i) {
			acc += v[i][0];
			delete[] v[i];
		}
	}
	const double per = per_op(t0, static_cast<long long>(k) * rounds * 2);
	if (acc == 123456789) std::printf("");
	return per;
}

static double bench_pool_churn(keel::block_pool& pool, int k, int rounds) {
	std::vector<char*> v(static_cast<std::size_t>(k));
	long long acc = 0;
	const auto t0 = clk::now();
	for (int r = 0; r < rounds; ++r) {
		for (int i = 0; i < k; ++i) {
			v[i] = static_cast<char*>(pool.allocate());
			v[i][0] = static_cast<char>(i);
		}
		for (int i = 0; i < k; ++i) {
			acc += v[i][0];
			pool.deallocate(v[i]);
		}
	}
	const double per = per_op(t0, static_cast<long long>(k) * rounds * 2);
	if (acc == 123456789) std::printf("");
	return per;
}

int main() {
	keel::block_pool pool(64);

	// 预热：先借满 1024 块再全还，保证测量时不会触发 grow()
	for (int i = 0; i < 4096; ++i) {
		pool.deallocate(pool.allocate());
	}

	std::printf("block_size=%zu block_count=%zu free=%zu\n",
		pool.block_size(), pool.block_count(), pool.free_count());

	const long long n = 1000000;
	std::printf("A new/delete immediate   : %7.2f ns/op\n", bench_new_immediate(n));
	std::printf("B pool immediate         : %7.2f ns/op\n", bench_pool_immediate(pool, n));
	std::printf("C new/delete churn k=256 : %7.2f ns/op\n", bench_new_churn(256, 2000));
	std::printf("D pool churn     k=256   : %7.2f ns/op\n", bench_pool_churn(pool, 256, 2000));
	std::printf("A again                  : %7.2f ns/op\n", bench_new_immediate(n));

	// 正确性：一次借 1000 块，检查没有重复地址
	std::vector<void*> ps(1000);
	for (auto& p : ps) p = pool.allocate();
	bool distinct = true;
	for (std::size_t i = 0; i < ps.size() && distinct; ++i) {
		for (std::size_t j = i + 1; j < ps.size(); ++j) {
			if (ps[i] == ps[j]) { distinct = false; break; }
		}
	}
	std::printf("sanity distinct=%d block_count=%zu free=%zu\n",
		distinct ? 1 : 0, pool.block_count(), pool.free_count());

	for (auto* p : ps) pool.deallocate(p);
	std::printf("after release free=%zu\n", pool.free_count());
	return 0;
}