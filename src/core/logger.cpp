#include "core/logger.h"
#include "core/sink.h"

#include <chrono>
#include <cstdio>
#include <ctime>
#include <functional>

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

logger::logger() {
    sinks_.push_back(std::make_unique<console_sink>());
    backend_ = std::thread(&logger::backend_loop, this);
}

logger::~logger() {
    shutdown();
}

void logger::set_level(log_level lv) {
    level_.store(lv, std::memory_order_relaxed);
}

bool logger::enabled(log_level lv) const {
    return lv >= level_.load(std::memory_order_relaxed);
}

void logger::add_sink(std::unique_ptr<sink> s) {
    sinks_.push_back(std::move(s));
}

void logger::emit(log_level lv, const char* file, int line, std::string_view msg) {
    char time_text[32]{};
    long long ms_part = 0;
    make_time_text(time_text, sizeof(time_text), ms_part);

    const std::size_t tid = std::hash<std::thread::id>{}(std::this_thread::get_id());

    const std::string text = std::format("{}.{:03} [{}] [tid={}] {}:{}  {}\n",
        time_text, ms_part, level_name(lv), tid, file_basename(file), line, msg);

    {
        std::lock_guard<std::mutex> lock(queue_mutex_);
        if (queue_.size() >= max_queue_size) {
            dropped_.fetch_add(1, std::memory_order_relaxed);
            return;
        }
        queue_.push_back(std::move(text));
    }
    queue_cv_.notify_one();
}

void logger::backend_loop() {
    std::deque<std::string> batch;
    std::string buffer;

    for (;;) {
        {
            std::unique_lock<std::mutex> lock(queue_mutex_);
            queue_cv_.wait(lock, [this] {
                return stopping_.load(std::memory_order_relaxed) || !queue_.empty(); 
            });
            if (queue_.empty()) {
                break;
            }
            batch.swap(queue_);
        }

        buffer.clear();
        for (const auto& line : batch) {
            buffer += line;
        }
        batch.clear();

        if (buffer.empty()) {
            continue;
        }

        for (auto& s : sinks_) {
            s->write(buffer);
            s->flush();
        }
    }
}

// 禁止在后台线程(backend_)里调用;join自己会抛resource_deadlock_would_occur
void logger::shutdown() {
    bool expected = false;
    if (!stopping_.compare_exchange_strong(expected, true)) {
        return;
    }
    queue_cv_.notify_all();
    if (backend_.joinable()) {
        backend_.join();
    }
}

std::uint64_t logger::dropped() const {
    return dropped_.load(std::memory_order_relaxed);
}

} // namespace keel