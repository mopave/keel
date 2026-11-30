#pragma once

#include<condition_variable>
#include<cstddef>
#include<deque>
#include<functional>
#include<mutex>
#include<thread>
#include<vector>
#include<future>
#include<memory>
#include<stdexcept>
#include<type_traits>
#include<utility>

namespace keel {

class thread_pool {
public:
	explicit thread_pool(std::size_t worker_count = 2);

	~thread_pool();

	thread_pool(const thread_pool&) = delete;
	thread_pool& operator=(const thread_pool&) = delete;

	template<typename F>
	auto submit(F&& f) -> std::future<std::invoke_result_t<F>> {
		using result_type = std::invoke_result_t<F>;

		auto task = std::make_shared<std::packaged_task<result_type()>>(
			std::forward<F>(f));

		std::future<result_type> fut = task->get_future();

		{
			std::lock_guard<std::mutex> lock(mutex_);
			if (stopping_) {
				throw std::runtime_error("thread_pool: submit on stopped pool");
			}
			tasks_.emplace_back([task] {(*task)(); });
		}

		cv_.notify_one();
		return fut;
	}

	std::size_t pending() const;
	
	void shutdown();

private:
	void worker_loop();

	std::vector<std::thread> workers_;
	mutable std::mutex mutex_;
	std::condition_variable cv_;
	std::deque<std::function<void()>> tasks_;
	bool stopping_ = false;

};


} //namespace keel