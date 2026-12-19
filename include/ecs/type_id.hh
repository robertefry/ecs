
#ifndef ECS_TYPE_ID_HH
#define ECS_TYPE_ID_HH

#include "ecs/hash.hh"

#include <cstddef>
#include <type_traits>
#include <functional>

namespace ecs {

    class type_id {
        void const* tag_;
        consteval type_id(void const* tag) noexcept : tag_{tag} {}
        [[nodiscard]] friend constexpr auto operator<=>(type_id, type_id) noexcept = default;
        template <typename T> friend consteval auto idof() noexcept -> type_id;
        friend struct std::hash<type_id>;
    };

    template <typename T>
    [[nodiscard]] consteval auto idof() noexcept -> type_id {
        static_assert(std::is_same_v<T,std::remove_cvref_t<T>>);
        static constexpr char tag {};
        return type_id {&tag};
    }

} // namespace ecs

template <>
struct std::hash<ecs::type_id> {
    [[nodiscard]] constexpr auto operator()(ecs::type_id id) const noexcept -> size_t {
        return ecs::hasher{}.combine(id.tag_).value();
    }
};

#endif /* ECS_TYPE_ID_HH */
