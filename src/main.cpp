#include "core/logger.h"

int main() {
    auto& lg = keel::logger::instance();

    lg.set_level(keel::log_level::debug);

    KEEL_TRACE("should NOT appear (trace < debug)");
    KEEL_DEBUG("debug msg, x={}, y={:.2f}", 42, 3.14159);
    KEEL_INFO("info msg, name={}", "keel");
    KEEL_WARN("warn msg, ratio={:.1f}%", 75.6);
    KEEL_ERROR("error code={}", 500);

    lg.set_level(keel::log_level::error);

    KEEL_INFO("should NOT appear either (info < error)");
    KEEL_ERROR("only error and above now");

    lg.shutdown();
    return 0;
}