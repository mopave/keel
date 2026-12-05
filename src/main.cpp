#include "core/logger.h"
#include "core/sink.h"

#include <memory>

int main() {
	auto& lg = keel::logger::instance();

	// logger 自带的控制台输出已经在构造函数里加好了，这里再加一个文件输出：
	// 每 64KB 滚一次，保留 3 个历史文件
	lg.add_sink(std::make_unique<keel::file_sink>("logs/keel.log", 64 * 1024, 3));

	lg.set_level(keel::log_level::info);

	for (int i = 0; i < 2000; ++i) {
		KEEL_INFO("line {} padding to make each line longer .....................", i);
	}

	lg.shutdown();
	return 0;
}