
#ifndef ECS_SCHEDULER_HH
#define ECS_SCHEDULER_HH

#include "ecs/query.hh"
#include "ecs/query_spec.hh"
#include "ecs/world.hh"

#include <cstddef>
#include <functional>
#include <type_traits>
#include <vector>
#include <mutex>
#include <condition_variable>
#include <algorithm>
#include <thread>

namespace ecs {

    class scheduler {

        struct system_entry {
            query_spec spec;
            std::function<void(query&)> runner;
            std::vector<size_t> dependents = {};
            size_t dependency_count = 0;
        };

        std::vector<system_entry> systems_;

    public:

        template <typename F>
        void add_system(F&& func)
        {
            auto system = system_entry {
                .spec = query_spec_of(std::type_identity<decltype(std::function{func})>{}),
                .runner = [f = std::forward<F>(func)](query& q) mutable { q.for_each(f); },
            };

            for (auto& scheduled : systems_) {
                if (system.spec.conflicts_with(scheduled.spec)) {
                    scheduled.dependents.push_back(systems_.size());
                    system.dependency_count += 1;
                }
            }
            systems_.push_back(std::move(system));
        }

        void run(ecs::world& world) const
        {
            struct system_state {
                ecs::query* query;
                size_t unfinished_dependencies;
            };
            auto states = std::vector<system_state>{};
            states.reserve(systems_.size());

            auto ready = std::vector<size_t>{};

            for (size_t i = 0; i < systems_.size(); ++i) {
                states.push_back(system_state {
                    .query = &world.query_for(systems_[i].spec),
                    .unfinished_dependencies = systems_[i].dependency_count,
                });
                if (states.back().unfinished_dependencies == 0) {
                    ready.push_back(i);
                }
            }

            std::mutex mutex;
            std::condition_variable cv;
            size_t unfinished = systems_.size();

            auto const worker = [&]{
                auto lock = std::unique_lock{mutex};
                while (true) {
                    cv.wait(lock, [&]{ return not ready.empty() or unfinished == 0; });
                    if (ready.empty()) { return; }

                    auto const index = ready.back();
                    ready.pop_back();

                    lock.unlock();
                    systems_[index].runner(*states[index].query);
                    lock.lock();

                    for (size_t next : systems_[index].dependents) {
                        bool const is_ready = --states[next].unfinished_dependencies == 0;
                        if (is_ready) { ready.push_back(next); }
                    }
                    unfinished -= 1;
                    cv.notify_all();
                }
            };

            auto workers = std::vector<std::jthread>{};
            for (unsigned int i = 0; i < std::max(1u, std::thread::hardware_concurrency()); ++i) {
                workers.emplace_back(worker);
            }
        }

    };

} // namespace

#endif /* ECS_SCHEDULER_HH */
