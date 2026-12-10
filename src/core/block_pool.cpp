#include "core/block_pool.h"

namespace keel {

block_pool::block_pool(std::size_t block_size, std::size_t blocks_per_chunk)
	:blocks_per_chunk_(blocks_per_chunk == 0 ? 1 : blocks_per_chunk) {
	const std::size_t align = alignof(std::max_align_t);
	const std::size_t need = sizeof(node) > align ? sizeof(node) : align;

	std::size_t s = block_size < need ? need : block_size;
	s = (s + align - 1) / align * align;
	block_size_ = s;
}

block_pool::~block_pool() {
	for (void* chunk : chunks_) {
		delete[] static_cast<char*>(chunk);
	}
}

void* block_pool::allocate() {
	if (free_list_ == nullptr) {
		grow();
	}
	node* n = free_list_;
	free_list_ = n->next;
	--free_count_;
	return n;
}

void block_pool::deallocate(void* p) {
	if (p == nullptr) {
		return;
	}
	auto* n = static_cast<node*>(p);
	n->next = free_list_;
	free_list_ = n;
	++free_count_;
}

void block_pool::grow() {
	char* chunk = new char[block_size_ * blocks_per_chunk_];
	chunks_.push_back(chunk);

	for (std::size_t i = 0; i < blocks_per_chunk_; ++i) {
		auto* n = reinterpret_cast<node*>(chunk + i * block_size_);
		n->next = free_list_;
		free_list_ = n;
	}

	block_count_ += blocks_per_chunk_;
	free_count_ += blocks_per_chunk_;
}

} // namespace keel