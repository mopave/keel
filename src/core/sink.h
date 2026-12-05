#pragma once

#include <cstddef>
#include <cstdio>
#include <string>
#include <string_view>

namespace keel {

class sink {
public:
	virtual ~sink() = default;

	virtual void write(std::string_view data) = 0;
	virtual void flush() = 0;
};

class console_sink final : public sink {
public:
	void write(std::string_view data) override;
	void flush() override;
};

class file_sink final : public sink {
public:
	file_sink(std::string path, std::size_t max_bytes, int max_files);
	~file_sink() override;

	file_sink(const file_sink&) = delete;
	file_sink& operator=(const file_sink&) = delete;

	void write(std::string_view data) override;
	void flush() override;

private:
	bool open();
	void rotate();

	std::string path_;         //当前日志文件路径
	std::size_t max_bytes_;    //超过这个大小就滚
	int max_files_;            //保留几个历史文件
	std::FILE* file_ = nullptr;
	std::size_t written_ = 0;  //当前文件已经写了多少字节
};

} // namespace keel