#pragma once

#include <atomic>
#include <format>
#include <string>
#include <string_view>
#include <utility>

namespace keel {

enum class log_level { trace, debug, info, warn, error, fatal };

class logger {
public:
	static logger& instance();

	void set_level(log_level lv);
	bool enabled(log_level lv) const;

	template <typename... Args>
	void log(log_level lv, const char* file, int line,
		std::format_string<Args...> fmt, Args&&... args) {
		if (!enabled(lv)) return;
		emit(lv, file, line, std::format(fmt, std::forward<Args>(args)...));
	}

private:
	logger() = default;
	logger(const logger&) = delete;
	logger& operator=(const logger&) = delete;

	void emit(log_level lv, const char* file, int line, std::string_view msg);

	std::atomic<log_level> level_{ log_level::info };
};

} //namespace keel


#define KEEL_LOG(lv, ...)                                                        \
    do {                                                                         \
        if (::keel::logger::instance().enabled(lv))                              \
            ::keel::logger::instance().log((lv), __FILE__, __LINE__, __VA_ARGS__); \
    } while (0)

#define KEEL_TRACE(...) KEEL_LOG(::keel::log_level::trace, __VA_ARGS__)
#define KEEL_DEBUG(...) KEEL_LOG(::keel::log_level::debug, __VA_ARGS__)
#define KEEL_INFO(...)  KEEL_LOG(::keel::log_level::info,  __VA_ARGS__)
#define KEEL_WARN(...)  KEEL_LOG(::keel::log_level::warn,  __VA_ARGS__)
#define KEEL_ERROR(...) KEEL_LOG(::keel::log_level::error, __VA_ARGS__)
#define KEEL_FATAL(...) KEEL_LOG(::keel::log_level::fatal, __VA_ARGS__)