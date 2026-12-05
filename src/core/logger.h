#pragma once

#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <queue>
#include <format>
#include <memory>
#include <mutex>
#include <thread>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace keel {

class sink;

enum class log_level { trace, debug, info, warn, error, fatal };

class logger {
public:
	static logger& instance();

	void set_level(log_level lv);
	bool enabled(log_level lv) const;

	void add_sink(std::unique_ptr<sink> s);

	template <typename... Args>
	void log(log_level lv, const char* file, int line,
		std::format_string<Args...> fmt, Args&&... args) {
		if (!enabled(lv)) return;
		emit(lv, file, line, std::format(fmt, std::forward<Args>(args)...));
	}

	void shutdown();
	std::uint64_t dropped() const;

private:
	logger();
	~logger();

	logger(const logger&) = delete;
	logger& operator=(const logger&) = delete;

	void emit(log_level lv, const char* file, int line, std::string_view msg);
	void backend_loop();

	static constexpr std::size_t max_queue_size = 65536;

	std::atomic<log_level> level_{ log_level::info };
	std::mutex queue_mutex_;
	std::condition_variable queue_cv_;
	std::deque<std::string> queue_;
	std::atomic<bool> stopping_{ false };
	std::atomic<std::uint64_t> dropped_{ 0 };
	std::vector<std::unique_ptr<sink>> sinks_;
	std::thread backend_;   //必须最后声明
};

} //namespace keel


#define KEEL_LOG(lv, ...)                                                        \
    do {                                                                         \
        /* 这一层只为“拦截参数求值”；log() 内部还会再检查一次，不能删 */       \
        if (::keel::logger::instance().enabled(lv))                              \
            ::keel::logger::instance().log((lv), __FILE__, __LINE__, __VA_ARGS__); \
    } while (0)

#define KEEL_TRACE(...) KEEL_LOG(::keel::log_level::trace, __VA_ARGS__)
#define KEEL_DEBUG(...) KEEL_LOG(::keel::log_level::debug, __VA_ARGS__)
#define KEEL_INFO(...)  KEEL_LOG(::keel::log_level::info,  __VA_ARGS__)
#define KEEL_WARN(...)  KEEL_LOG(::keel::log_level::warn,  __VA_ARGS__)
#define KEEL_ERROR(...) KEEL_LOG(::keel::log_level::error, __VA_ARGS__)
#define KEEL_FATAL(...) KEEL_LOG(::keel::log_level::fatal, __VA_ARGS__)