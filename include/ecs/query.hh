
#ifndef ECS_QUERY_HH
#define ECS_QUERY_HH

#include "ecs/type_set.hh"
#include "ecs/archetype.hh"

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

        type_set                types_;
        std::vector<archetype*> matches_;
        size_t                  scanned_;

    public:

        explicit query(type_set types)
            : types_{std::move(types)}
            , scanned_{0}
        {}

        template <typename F>
        void for_each(F&& func) {
            for_each_as(
                std::forward<F>(func), std::type_identity<decltype(std::function{func})>{}
            );
        }

    private:

        template <typename F, typename... Cs>
        void for_each_as(
            F&& func, std::type_identity<std::function<void(entity_t, Cs...)>>
        ) {
            static_assert(
                ((std::is_reference_v<Cs> or std::is_copy_constructible_v<Cs>) and ...),
                "take components by reference or by (copyable) value"
            );
            static_assert(
                ecs::is_distinct_pack_v<std::remove_cvref_t<Cs>...>,
                "a component type may only appear once in a query"
            );
            for (auto& arch : matches_) {
                assert((arch->has<std::remove_cvref_t<Cs>>() and ...) && "invalid query match");

                [&](std::span<std::remove_cvref_t<Cs>>... data) {
                    for (size_t index = 0; index < arch->size(); ++index) {
                        func(arch->entity_at(index), static_cast<Cs>(data[index])...);
                    }
                }(arch->span<std::remove_cvref_t<Cs>>()...);
            }
        }

        void continue_scan(std::span<archetype* const> created)
        {
            assert(scanned_ <= created.size() && "shrunk creation order");

            for (; scanned_ < created.size(); ++scanned_)
            {
                auto const includes = std::ranges::includes(
                    created[scanned_]->types(), types_
                );
                if (includes) {
                    matches_.push_back(created[scanned_]);
                }
            }
        }

    };

} // namespace ecs

#endif /* ECS_QUERY_HH */
