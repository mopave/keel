#include "core/sink.h"

#include <filesystem>
#include <system_error>
#include <utility>

namespace keel {

void console_sink::write(std::string_view data) {
	std::fwrite(data.data(), 1, data.size(), stdout);
}

void console_sink::flush() {
	std::fflush(stdout);
}

file_sink::file_sink(std::string path, std::size_t max_bytes, int max_files)
	:path_(std::move(path))
	, max_bytes_(max_bytes)
	, max_files_(max_files) {
	open();
}

file_sink::~file_sink() {
	if (file_ != nullptr) {
		std::fclose(file_);
		file_ = nullptr;
	}
}

void file_sink::write(std::string_view data) {
	if (max_bytes_ == 0) {
		if (file_ != nullptr) {
			written_ += std::fwrite(data.data(), 1, data.size(), file_);
		}
		return;
	}

	while (!data.empty() && file_ != nullptr) {
		if (written_ >= max_bytes_) {
			rotate();
			continue;
		}

		const std::size_t room = max_bytes_ - written_;
		const std::size_t chunk = (data.size() < room) ? data.size() : room;

		const std::size_t n = std::fwrite(data.data(), 1, chunk, file_);
		written_ += n;
		data.remove_prefix(n);

		if (n < chunk) {
			return;
		}
	}
}

void file_sink::flush() {
	if (file_ != nullptr) {
		std::fflush(file_);
	}
}

bool file_sink::open() {
	std::error_code ec;
	const std::filesystem::path p(path_);
	if (p.has_parent_path()) {
		std::filesystem::create_directories(p.parent_path(), ec);
	}

	file_ = std::fopen(path_.c_str(), "ab");
	if (file_ == nullptr) {
		std::fprintf(stderr, "[file_sink] cannot open %s\n", path_.c_str());
		return false;
	}

	//如果文件本来就有内容（程序重启后追加），要把已有大小算进来，否则滚动会算错
	const auto size = std::filesystem::file_size(path_, ec);
	written_ = ec ? 0 : static_cast<std::size_t>(size);
	return true;
}

void file_sink::rotate() {
	// Windows上不能命名一个打开着的文件，必须先关掉
	if (file_ != nullptr) {
		std::fclose(file_);
		file_ = nullptr;
	}

	std::error_code ec;

	for (int i = max_files_ - 1; i >= 1; --i) {
		const std::string from = path_ + "." + std::to_string(i);
		const std::string to = path_ + "." + std::to_string(i + 1);
		std::filesystem::rename(from, to, ec);
	}

	std::filesystem::rename(path_, path_ + ".1", ec);

	open();
}

} // namespace keel