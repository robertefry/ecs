
#ifndef ECS_QUERY_SPEC_HH
#define ECS_QUERY_SPEC_HH

#include "ecs/type_set.hh"
#include "ecs/archetype.hh"
#include "ecs/hash.hh"

#include <algorithm>
#include <type_traits>
#include <functional>

namespace ecs {

    class world;

    enum class match_modes { disjoin, optional, conjoin };
    enum class fetch_modes { unused, unique, shared };

    template <typename T> inline constexpr bool is_sharable_fetch_v = true
        and not (std::is_reference_v<T> and not std::is_const_v<std::remove_reference_t<T>>)
        and not (std::is_pointer_v<T> and not std::is_const_v<std::remove_pointer_t<T>>)
    ;

    template <typename T> inline constexpr auto fetch_mode_of_v
        = is_sharable_fetch_v<T> ? fetch_modes::shared : fetch_modes::unique;

    struct query_context {
        ecs::world& world;
        ecs::archetype& arch;
    };

    struct query_spec
    {
        type_set match_conjoin;
        type_set match_disjoin;

        type_set fetch_unique;
        type_set fetch_shared;

        [[nodiscard]] friend constexpr bool operator==(query_spec const&, query_spec const&) = default;

        [[nodiscard]] static constexpr bool is_conflict(query_spec const& a, query_spec const& b)
        {
            static constexpr auto has_overlap = [](type_set const& x, type_set const& y) {
                return std::ranges::any_of(x, [&](type_id type){ return y.contains(type); });
            };
            return false
                or has_overlap(a.fetch_unique, b.fetch_unique)
                or has_overlap(a.fetch_unique, b.fetch_shared)
                or has_overlap(a.fetch_shared, b.fetch_unique)
            ;
        }
    };

    template <typename C> struct param_traits
    {
        using value_type = std::remove_cvref_t<C>;
        static constexpr auto match_mode = ecs::match_modes::conjoin;
        static constexpr auto fetch_mode = ecs::fetch_mode_of_v<C>;

        static constexpr auto fetcher(query_context const& ctx) {
            return [span = ctx.arch.span<value_type>()](size_t index) -> C {
                return static_cast<C>(span[index]);
            };
        }
    };

    template <typename... Cs>
    [[nodiscard]] constexpr auto query_spec_of(std::type_identity<std::function<void(Cs...)>>) -> query_spec
    {
        static constexpr auto parse_param = []<typename C>(query_spec& spec) {

            if constexpr (param_traits<C>::match_mode == ecs::match_modes::disjoin) {
                using value_type = typename param_traits<C>::value_type;
                spec.match_disjoin.insert(idof<value_type>());
            }
            if constexpr (param_traits<C>::match_mode == ecs::match_modes::conjoin) {
                using value_type = typename param_traits<C>::value_type;
                spec.match_conjoin.insert(idof<value_type>());
            }

            if constexpr (param_traits<C>::fetch_mode == ecs::fetch_modes::unique) {
                using value_type = typename param_traits<C>::value_type;
                spec.fetch_unique.insert(idof<value_type>());
            }
            if constexpr (param_traits<C>::fetch_mode == ecs::fetch_modes::shared) {
                using value_type = typename param_traits<C>::value_type;
                spec.fetch_shared.insert(idof<value_type>());
            }
        };
        query_spec spec;
        (parse_param.template operator()<Cs>(spec), ...);
        return spec;
    }

} // namespace ecs

template <>
struct std::hash<ecs::query_spec> {
    [[nodiscard]] constexpr auto operator()(ecs::query_spec const& spec) const noexcept -> size_t {
        return ecs::hasher{}
            .combine(spec.match_conjoin)
            .combine(spec.match_disjoin)
            .combine(spec.fetch_unique)
            .combine(spec.fetch_shared)
            .value();
    }
};

#endif /* ECS_QUERY_SPEC_HH */
