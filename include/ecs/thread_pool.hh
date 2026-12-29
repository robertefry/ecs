
#ifndef ECS_THREAD_POOL_HH
#define ECS_THREAD_POOL_HH

#include <cstddef>
#include <cassert>
#include <utility>
#include <ranges>
#include <type_traits>
#include <functional>
#include <vector>
#include <deque>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <future>
#include <stop_token>
#include <stdexcept>

namespace ecs {

    class thread_pool {

        std::deque<std::packaged_task<void()>> task_queue_;
        size_t pending_ = 0;

        std::mutex mutable mutex_;
        std::condition_variable_any task_cv_;
        std::condition_variable mutable idle_cv_;

        std::vector<std::jthread> workers_;

    public:

        explicit thread_pool(size_t num_workers)
        {
            if (num_workers == 0) throw std::invalid_argument{"no workers"};
            workers_.reserve(num_workers);

            for ([[maybe_unused]] auto i : std::views::iota(0uz,num_workers)) {
                workers_.emplace_back([this](std::stop_token st){ this->worker(st); });
            }
        }

        template <typename F, typename... Args>
        auto enqueue(F&& func, Args&&... args)
        {
            using R = std::invoke_result_t<std::decay_t<F>&, std::decay_t<Args>...>;

            auto task = std::packaged_task<R(std::decay_t<Args>...)>{std::forward<F>(func)};
            auto future = task.get_future();

            auto lock = std::unique_lock{mutex_};

            task_queue_.emplace_back([
                task = std::move(task), ...args = std::forward<Args>(args)
            ] mutable {
                task(std::move(args)...);
            });

            pending_ += 1;

            // NB: Unlock now so the worker, when notified, doesn't immediately block on the mutex.
            lock.unlock();
            task_cv_.notify_one();

            return future;
        }

        [[nodiscard]] auto num_workers() const -> size_t {
            return workers_.size();
        }

        [[nodiscard]] bool is_idle() const {
            auto const lock = std::unique_lock{mutex_};
            return pending_ == 0;
        }

        void wait() const {
            auto lock = std::unique_lock{mutex_};
            idle_cv_.wait(lock, [&]{ return pending_ == 0; });
        }

        template <typename Duration>
        auto wait_for(Duration const& duration) const {
            auto lock = std::unique_lock{mutex_};
            return idle_cv_.wait_for(lock, duration, [&]{ return pending_ == 0; });
        }

        template <typename TimePoint>
        auto wait_until(TimePoint const& time) const {
            auto lock = std::unique_lock{mutex_};
            return idle_cv_.wait_until(lock, time, [&]{ return pending_ == 0; });
        }

    private:

        void worker(std::stop_token st)
        {
            while (true)
            {
                auto lock = std::unique_lock{mutex_};
                task_cv_.wait(lock, st, [&]{ return not task_queue_.empty(); });

                if (st.stop_requested()) {
                    break;
                }

                // NB: This check isn't needed, it's here for documentation.
                assert(not task_queue_.empty() && "worker spurious wake not guarded");

                auto task = std::move(task_queue_.front());
                task_queue_.pop_front();

                // NB: We don't hold the mutex while running the task.
                lock.unlock();

                task();

                // NB: Destroy the task and its captured arguments after execution.
                task = {};

                lock.lock();
                if (--pending_ == 0) {
                    idle_cv_.notify_all();
                }
            }
        }

    };

} // namespace ecs

#endif /* ECS_THREAD_POOL_HH */
