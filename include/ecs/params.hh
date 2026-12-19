
#ifndef ECS_PARAMS_HH
#define ECS_PARAMS_HH

#include "ecs/query_spec.hh"

#include <type_traits>

namespace ecs {

    template <typename C> struct with {};
    template <typename C> struct param_traits<ecs::with<C>>
    {
        using value_type = std::remove_cvref_t<C>;
        static constexpr auto match_mode = ecs::match_modes::conjoin;
        static constexpr auto fetch_mode = ecs::fetch_modes::unused;

        static constexpr auto fetcher(archetype&) {
            return [](size_t){ return ecs::with<C>{}; };
        }
    };

    template <typename C> struct without {};
    template <typename C> struct param_traits<ecs::without<C>>
    {
        using value_type = std::remove_cvref_t<C>;
        static constexpr auto match_mode = ecs::match_modes::disjoin;
        static constexpr auto fetch_mode = ecs::fetch_modes::unused;

        static constexpr auto fetcher(archetype&) {
            return [](size_t){ return ecs::without<C>{}; };
        }
    };

    template <typename C> struct param_traits<C*>
    {
        using value_type = std::remove_cvref_t<C>;
        static constexpr auto match_mode = ecs::match_modes::optional;
        static constexpr auto fetch_mode = ecs::fetch_mode_of_v<C*>;

        static constexpr auto fetcher(archetype& arch) {
            auto data = not arch.has<value_type>() ? nullptr : arch.span<value_type>().data();
            return [data](size_t index) -> C* {
                return (not data) ? nullptr : &data[index];
            };
        }
    };

} // namespace ecs

#endif /* ECS_PARAMS_HH */
