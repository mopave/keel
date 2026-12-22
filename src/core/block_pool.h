#pragma once

#include <cstddef>
#include <vector>
#include <mutex>

namespace keel {

class block_pool {
public:
	explicit block_pool(std::size_t block_size, std::size_t blocks_per_chunk = 1024);
	~block_pool();

	block_pool(const block_pool&) = delete;
	block_pool& operator=(const block_pool&) = delete;

	void* allocate();

	void deallocate(void* p);

	std::size_t block_size() const noexcept { return block_size_; }
	std::size_t block_count() const noexcept { return block_count_; }
	std::size_t free_count() const noexcept { return free_count_; }

private:
	struct node {
		node* next;
	};

	void grow();

	std::size_t block_size_;        // 每块多少字节（已对齐、已放大到装得下 node）
	std::size_t blocks_per_chunk_;  // 每次扩容切多少块
	std::size_t block_count_ = 0;   // 累计造了多少块
	std::size_t free_count_ = 0;    // 空闲链表里有多少块
	node* free_list_ = nullptr;     // 空闲链表头
	std::vector<void*> chunks_;     // 所有大块，析构时整块释放
};

class locked_block_pool {
public:
	explicit locked_block_pool(std::size_t block_size, std::size_t blocks_per_chunk = 1024)
		: pool_(block_size, blocks_per_chunk) {
	}

	void* allocate() {
		std::lock_guard<std::mutex> lock(mutex_);
		return pool_.allocate();
	}

	void deallocate(void* p) {
		std::lock_guard<std::mutex> lock(mutex_);
		pool_.deallocate(p);
	}

	std::size_t block_count() const noexcept { return pool_.block_count(); }
	std::size_t free_count() const noexcept { return pool_.free_count(); }

private:
	std::mutex mutex_;
	block_pool pool_;
};

} // namespace keel