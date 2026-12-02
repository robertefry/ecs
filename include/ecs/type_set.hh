
#ifndef ECS_TYPE_SET_HH
#define ECS_TYPE_SET_HH

#include "ecs/type_id.hh"
#include "ecs/hash.hh"

#include <flat_set>
#include <type_traits>

namespace ecs {

    template <typename... Ts>
    [[nodiscard]] consteval auto is_distinct_type_ids(Ts... ids) -> bool {
        static_assert((std::is_same_v<Ts,type_id> and ...));
        if constexpr (sizeof...(Ts) < 2) {
            return true;
        } else {
            return []<typename First, typename... Others>(
                First first, Others... others
            ) consteval {
                return ((first != others) and ...) and is_distinct_type_ids(others...);
            }(ids...);
        }
    }

    using type_set = std::flat_set<type_id>;

} // namespace ecs

template <>
struct std::hash<ecs::type_set> {
    [[nodiscard]] constexpr auto operator()(ecs::type_set const& types) const noexcept -> size_t {
        auto hasher = ecs::hasher{};
        for (ecs::type_id type : types) { hasher.combine(type); }
        return hasher.value();
    }
};

#endif /* ECS_TYPE_SET_HH */
