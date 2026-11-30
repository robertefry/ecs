
#ifndef ECS_TYPE_SET_HH
#define ECS_TYPE_SET_HH

#include "ecs/type_id.hh"

#include <flat_set>

namespace ecs {

    using type_set = std::flat_set<type_id>;

} // namespace ecs

template <>
struct std::hash<ecs::type_set> {
    [[nodiscard]] auto operator()(ecs::type_set types) const noexcept -> size_t {
        size_t value = types.size();
        for (ecs::type_id type : types) {
            value ^= std::hash<ecs::type_id>{}(type) + 0x9e3779b97f4a7c15;
            value *= 0xbf58476d1ce4e5b9;
            value ^= value >> 31;
        }
        return value;
    }
};

#endif /* ECS_TYPE_SET_HH */
