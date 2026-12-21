
#ifndef ECS_QUERY_HH
#define ECS_QUERY_HH

#include "ecs/type_set.hh"
#include "ecs/archetype.hh"
#include "ecs/query_spec.hh"
#include "ecs/params.hh"

#include <cassert>
#include <cstddef>
#include <functional>
#include <utility>
#include <algorithm>
#include <type_traits>
#include <span>
#include <vector>

namespace ecs {

    class query {
        friend class world;

        query_spec spec_;

        std::vector<archetype*> matches_{};
        size_t scanned_ = 0;

    public:

        explicit query(query_spec spec)
            : spec_{std::move(spec)}
        {}

        template <typename F>
        void for_each(ecs::world& world, F&& func) {
            for_each_as(
                world, std::forward<F>(func), std::type_identity<decltype(std::function{func})>{}
            );
        }

    private:

        template <typename F, typename... Args>
        void for_each_as(
            ecs::world& world, F&& func, std::type_identity<std::function<void(Args...)>>
        ) {
            static_assert(
                ((std::is_lvalue_reference_v<Args> or std::is_copy_constructible_v<Args>) and ...),
                "take components by lvalue reference or by copyable value"
            );
            static_assert(
                ecs::is_distinct_type_set(idof<typename param_traits<Args>::value_type>()...),
                "each component type may only appear once"
            );

            for (auto& arch : matches_) {
                auto const ctx = query_context {
                    .world = world,
                    .arch = *arch,
                };
                [&](auto... fetchers) {
                    for (size_t index = 0; index < arch->size(); ++index) {
                        func(fetchers(index)...);
                    }
                }(param_traits<Args>::fetcher(ctx)...);
            }
        }

        void continue_scan(std::span<archetype* const> creation_order)
        {
            assert(scanned_ <= creation_order.size() && "shrunk creation order");

            for (; scanned_ < creation_order.size(); ++scanned_)
            {
                if (not std::ranges::all_of(spec_.match_conjoin, [&](type_id id){
                    return creation_order[scanned_]->has(id);
                })) {
                    continue;
                }

                if (not std::ranges::none_of(spec_.match_disjoin, [&](type_id id){
                    return creation_order[scanned_]->has(id);
                })) {
                    continue;
                }

                matches_.push_back(creation_order[scanned_]);
            }
        }

    };

} // namespace ecs

#endif /* ECS_QUERY_HH */
