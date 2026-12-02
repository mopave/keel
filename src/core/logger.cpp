#include "core/logger.h"

#include <chrono>
#include <cstdio>
#include <ctime>
#include <thread>

namespace keel {

namespace {

const char* level_name(log_level lv) {
	switch (lv) {
        case log_level::trace: return "TRACE";
        case log_level::debug: return "DEBUG";
        case log_level::info:  return "INFO ";
        case log_level::warn:  return "WARN ";
        case log_level::error: return "ERROR";
        case log_level::fatal: return "FATAL";
	}
    return "?????";
}

const char* file_basename(const char* path) {
    const char* base = path;
    for (const char* p = path; *p != '\0'; ++p) {
        if (*p == '\\' || *p == '/') {
            base = p + 1;
        }
    }
    return base;
}

void make_time_text(char* out, std::size_t n, long long& ms_part) {
    using namespace std::chrono;

    const auto now = system_clock::now();
    ms_part = static_cast<long long>(duration_cast<milliseconds>(now.time_since_epoch()).count() % 1000);

    const std::time_t t = system_clock::to_time_t(now);
    std::tm tm_buf{};
    localtime_s(&tm_buf, &t);
    std::strftime(out, n, "%Y-%m-%d %H-%M-%S", &tm_buf);
}

} // namespace

logger& logger::instance() {
    static logger inst;
    return inst;
}

void logger::set_level(log_level lv) {
    level_.store(lv, std::memory_order_relaxed);
}

bool logger::enabled(log_level lv) const {
    return lv >= level_.load(std::memory_order_relaxed);
}

void logger::emit(log_level lv, const char* file, int line, std::string_view msg) {
    char time_text[32]{};
    long long ms_part = 0;
    make_time_text(time_text, sizeof(time_text), ms_part);

    const std::size_t tid = std::hash<std::thread::id>{}(std::this_thread::get_id());

    const std::string text = std::format("{}.{:03} [{}] [tid={}] {}:{}  {}\n",
        time_text, ms_part,
        level_name(lv), tid,
        file_basename(file), line, msg);

    std::fwrite(text.data(), 1, text.size(), stdout);
    std::fflush(stdout);
}

} // namespace keel