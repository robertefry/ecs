
#ifndef ECS_PARAMS_HH
#define ECS_PARAMS_HH

#include "ecs/query_spec.hh"

namespace ecs {

    template <typename C> struct with {};
    template <typename C> struct param_traits<ecs::with<C>>
    {
        static consteval auto param_id() noexcept -> type_id {
            return idof<std::remove_cvref_t<C>>();
        }
        static constexpr void apply(query_spec& spec) {
            spec.included.insert(idof<C>());
        }
        static constexpr auto fetch(archetype&) {
            return [](size_t){ return ecs::with<C>{}; };
        }
    };

    template <typename C> struct without {};
    template <typename C> struct param_traits<ecs::without<C>>
    {
        static consteval auto param_id() noexcept -> type_id {
            return idof<std::remove_cvref_t<C>>();
        }
        static constexpr void apply(query_spec& spec) {
            spec.excluded.insert(idof<C>());
        }
        static constexpr auto fetch(archetype&) {
            return [](size_t){ return ecs::without<C>{}; };
        }
    };

    template <typename C> struct param_traits<C*>
    {
        static consteval auto param_id() noexcept -> type_id {
            return idof<std::remove_cvref_t<C>>();
        }
        static constexpr void apply(query_spec& spec) {
        }
        static constexpr auto fetch(archetype& arch) {
            using D = std::remove_cvref_t<C>;
            auto data = not arch.has<D>() ? nullptr : arch.span<D>().data();
            return [data](size_t index) -> C* {
                return (not data) ? nullptr : &data[index];
            };
        }
    };

} // namespace ecs

#endif /* ECS_PARAMS_HH */
