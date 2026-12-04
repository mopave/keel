#include "core/logger.h"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <format>
#include <functional>
#include <string>
#include <thread>

namespace {

using namespace std::chrono;

constexpr int kLines = 50000;

void make_stamp(char* out, std::size_t n, long long& ms_part) {
	const auto now = system_clock::now();
	const std::time_t secs = system_clock::to_time_t(now);

	ms_part = static_cast<long long>(duration_cast<milliseconds>(now.time_since_epoch()).count() % 1000);

	std::tm tm_buf{};
	localtime_s(&tm_buf, &secs);
	std::strftime(out, n, "%Y-%m-%d %H-%M-%S", &tm_buf);
}

// A组：改造前的同步日志（每条一行，写完立刻刷盘）
double run_sync(int n) {
	const auto t0 = steady_clock::now();

	for (int i = 0; i < n; ++i) {
		char stamp[32]{};
		long long ms_part = 0;
		make_stamp(stamp, sizeof(stamp), ms_part);

		const std::size_t tid = std::hash<std::thread::id>{}(std::this_thread::get_id());

		std::string line = std::format("{}.{:03} [INFO] [tid={}] logger_bench.cpp:1 sync msg {}\n",
			stamp, ms_part, tid, i);

		std::fwrite(line.data(), 1, line.size(), stdout);
		std::fflush(stdout);
	}

	const auto t1 = steady_clock::now();
	return duration<double, std::micro>(t1 - t0).count() / n;
}

struct async_result {
	double enqueue_us_per_line;
	double drain_us_per_line;
	std::uint64_t dropped;
};

// B组：异步日志
async_result run_async(int n) {
	auto& lg = keel::logger::instance();
	lg.set_level(keel::log_level::info);

	const auto t0 = steady_clock::now();
	for (int i = 0; i < n; ++i) {
		KEEL_INFO("async msg {}", i);
	}
	const auto t1 = steady_clock::now();

	lg.shutdown();
	const auto t2 = steady_clock::now();

	return {
		duration<double, std::micro>(t1 - t0).count() / n,
		duration<double, std::micro>(t2 - t1).count() / n,
		lg.dropped() };
}

} // namespace

int main() {
	std::fprintf(stderr, "=== logger_bench: %d lines/round, stdout -> file ===\n", kLines);

	// A组跑3轮，看波动
	for (int round = 1; round <= 3; ++round) {
		const double a = run_sync(kLines);
		std::fprintf(stderr, "round %d  A sync    %7.2f us/line\n", round, a);
	}

	// B组只能跑一次：shutdown（）之后logger就关死了，不能重启
	const async_result b = run_async(kLines);
	std::fprintf(stderr, "         B enqueue  %7.2f us/line\n", b.enqueue_us_per_line);
	std::fprintf(stderr, "         B drain    %7.2f us/line\n", b.drain_us_per_line);
	std::fprintf(stderr, "         B dropped  %llu\n", static_cast<unsigned long long>(b.dropped));

	return 0;
}