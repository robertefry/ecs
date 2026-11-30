
#ifndef ECS_TYPE_ID_HH
#define ECS_TYPE_ID_HH

#include <functional>

namespace ecs {

    class type_id {
        void const* tag;
        consteval type_id(void const* tag) : tag{tag} {}
        [[nodiscard]] friend constexpr auto operator<=>(type_id, type_id) = default;
        template <typename T> friend consteval auto idof() noexcept -> type_id;
        friend struct std::hash<type_id>;
    };

    template <typename T>
    [[nodiscard]] consteval auto idof() noexcept -> type_id {
        static constexpr char tag {};
        return type_id {&tag};
    }

} // namespace ecs

template <>
struct std::hash<ecs::type_id> {
    [[nodiscard]] auto operator()(ecs::type_id id) const noexcept -> size_t {
        return std::hash<decltype(id.tag)>{}(id.tag);
    }
};

#endif /* ECS_TYPE_ID_HH */
