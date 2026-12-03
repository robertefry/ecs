
#ifndef ECS_ENTITY_HH
#define ECS_ENTITY_HH

#include "ecs/pool.hh"

#include <compare>
#include <cstddef>
#include <functional>

namespace ecs {

    class entity {
        friend class world;
        friend class pool_impl<entity>;
        friend struct std::hash<entity>;

        size_t id_;

        constexpr entity(size_t id) : id_{id} {}

        constexpr entity& operator=(entity const&) noexcept = default;
        constexpr entity& operator=(entity&&) noexcept = default;

    public:
        constexpr entity(entity const&) noexcept = default;
        constexpr entity(entity&&) noexcept = default;

        [[nodiscard]] constexpr operator size_t() const { return id_; }
        [[nodiscard]] friend constexpr auto operator<=>(entity, entity) = default;

    };

} // namespace ecs

template <>
struct std::hash<ecs::entity> {
    [[nodiscard]] constexpr auto operator()(ecs::entity eid) const noexcept -> size_t {
        return std::hash<decltype(eid.id_)>{}(eid.id_);
    }
};

#endif /* ECS_ENTITY_HH */
