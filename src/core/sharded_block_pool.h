#pragma once

#include <cstddef>
#include <memory>

namespace keel {

class sharded_block_pool {
public:
	explicit sharded_block_pool(std::size_t block_size, std::size_t blocks_Per_chunk = 1024);
	~sharded_block_pool();

	sharded_block_pool(const sharded_block_pool&) = delete;
	sharded_block_pool& operator=(const sharded_block_pool&) = delete;

	void* allocate();
	void deallocate(void* p);

	std::size_t block_size() const noexcept;
	std::size_t block_count() const noexcept;

private:
	struct state;
	struct cache;

	cache& my_cache();
	void refill(cache& c);

	std::shared_ptr<state> state_;
};

} // namespace keel