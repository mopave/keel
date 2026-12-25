#include "core/sharded_block_pool.h"

#include <algorithm>
#include <atomic>
#include <mutex>
#include <vector>

namespace keel {

struct sharded_block_pool::state {
	struct node { node* next; };

	std::mutex mutex;
	node* global_head = nullptr;
	std::vector<char*> chunks;

	std::size_t block_size = 0;
	std::size_t blocks_per_chunk = 0;
	std::atomic<std::size_t> block_count{ 0 };

	~state() {
		for (char* c : chunks) delete[] c;
	}
};

struct sharded_block_pool::cache {
	std::shared_ptr<state> st;
	state::node* head = nullptr;

	~cache() {
		if (!st || head == nullptr) return;
		std::lock_guard<std::mutex> locj(st->mutex);
		state::node* tail = head;
		while (tail->next) tail = tail->next;
		tail->next = st->global_head;
		st->global_head = head;
		head = nullptr;
	}
};

sharded_block_pool::sharded_block_pool(std::size_t block_size, std::size_t blocks_per_chunk)
	:state_(std::make_shared<state>()) {
	const std::size_t align = alignof(std::max_align_t);
	const std::size_t need = sizeof(state::node) > align ? sizeof(state::node) : align;

	std::size_t s = block_size < need ? need : block_size;
	s = (s + align - 1) / align * align;

	state_->block_size = s;
	state_->blocks_per_chunk = blocks_per_chunk == 0 ? 1 : blocks_per_chunk;
}

sharded_block_pool::~sharded_block_pool() = default;

std::size_t sharded_block_pool::block_size() const noexcept {
	return state_->block_size;
}

std::size_t sharded_block_pool::block_count() const noexcept {
	return state_->block_count.load(std::memory_order_relaxed);
}

sharded_block_pool::cache& sharded_block_pool::my_cache() {
	thread_local std::vector<std::unique_ptr<cache>> caches;
	for (auto& c : caches) {
		if (c->st.get() == state_.get()) return *c;
	}
	caches.push_back(std::make_unique<cache>());
	caches.back()->st = state_;
	return *caches.back();
}

void* sharded_block_pool::allocate() {
	cache& c = my_cache();
	if (c.head == nullptr) {
		refill(c);
	}
	state::node* n = c.head;
	c.head = n->next;
	return n;
}

void sharded_block_pool::deallocate(void* p) {
	if (p == nullptr) return;
	cache& c = my_cache();
	auto* n = static_cast<state::node*>(p);
	n->next = c.head;
	c.head = n;
}

void sharded_block_pool::refill(cache& c) {
	std::lock_guard<std::mutex> lock(state_->mutex);
	const std::size_t batch = std::min<std::size_t>(state_->blocks_per_chunk, 64);
	for (std::size_t i = 0; i < batch; ++i) {
		if (state_->global_head == nullptr) {
			char* chunk = new char[state_->block_size * state_->blocks_per_chunk];
			state_->chunks.push_back(chunk);
			for (std::size_t j = 0; j < state_->blocks_per_chunk; ++j) {
				auto* n = reinterpret_cast<state::node*>(chunk + j * state_->block_size);
				n->next = state_->global_head;
				state_->global_head = n;
			}
			state_->block_count.fetch_add(state_->blocks_per_chunk, std::memory_order_relaxed);
		}
		state::node* n = state_->global_head;
		state_->global_head = n->next;
		n->next = c.head;
		c.head = n;
	}
}

} // namespace keel