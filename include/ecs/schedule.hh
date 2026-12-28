
#ifndef ECS_SCHEDULE_HH
#define ECS_SCHEDULE_HH

#include "ecs/thread_pool.hh"
#include "ecs/query.hh"
#include "ecs/query_spec.hh"
#include "ecs/world.hh"

#include <cstddef>
#include <utility>
#include <algorithm>
#include <ranges>
#include <functional>
#include <vector>
#include <thread>
#include <latch>
#include <atomic>

namespace ecs {

    class schedule {
        friend class scheduler;

        struct system_entry {
            query_spec spec;
            std::function<void(world&,query&)> runner;
        };

        struct graph_node {
            std::vector<size_t> dependents = {};
            size_t dependency_count = 0;
        };

        std::vector<system_entry> systems_;
        std::vector<graph_node> graph_;
        size_t width_;

        explicit schedule(std::vector<system_entry> systems, std::vector<graph_node> graph, size_t width)
            : systems_{std::move(systems)}, graph_{std::move(graph)}, width_{width}
        {}

    public:

        [[nodiscard]] auto width() const -> size_t {
            return width_;
        }

        void run(ecs::thread_pool& pool, ecs::world& world) const
        {
            struct system_state {
                ecs::query* query;
                std::atomic_size_t unfinished_dependencies;
            };

            auto states = std::vector<system_state>(systems_.size());

            for (size_t i = 0; i < systems_.size(); ++i) {
                states[i].query = &world.query_for(systems_[i].spec);
                states[i].unfinished_dependencies = graph_[i].dependency_count;
            };

            auto latch = std::latch{static_cast<ptrdiff_t>(systems_.size())};

            auto const run_system = [&](auto const& self, size_t index) -> void
            {
                pool.enqueue([&,index] {
                    try {
                        systems_[index].runner(world, *states[index].query);
                    }
                    catch (...) {
                        // TODO: We should handle exceptions better;
                        //  1. Collect exceptions and rethrow when the schedule finishes.
                        //  2. Inject an exception handler which is invoked here.
                        //  3. Supply an exception policy object to determine behaviour.
                        //  4. Just terminate - IF system throwing indicates total failure.
                        std::terminate();
                    }

                    for (size_t next : graph_[index].dependents)
                    {
                        auto const waiting = states[next].unfinished_dependencies
                            .fetch_sub(1, std::memory_order_acq_rel);

                        if (waiting == 1) {
                            // NB: This system just became ready, so queue it.
                            self(self, next);
                        }
                    }

                    // NB: Notify the main thread that one system has finished.
                    latch.count_down();
                });
            };

            for (size_t i = 0; i < systems_.size(); ++i) {
                if (graph_[i].dependency_count == 0) { run_system(run_system, i); }
            }

            latch.wait();
        }

        void run(ecs::world& world) const
        {
            auto const concurrency = std::max(1uz, std::min({
                this->width(),
                static_cast<size_t>(std::thread::hardware_concurrency()),
            }));
            auto pool = ecs::thread_pool{concurrency};
            run(pool, world);
        }

    };

} // namespace ecs

#endif /* ECS_SCHEDULE_HH */
