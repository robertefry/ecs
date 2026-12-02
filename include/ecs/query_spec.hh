
#ifndef ECS_QUERY_SPEC_HH
#define ECS_QUERY_SPEC_HH

#include "ecs/type_set.hh"
#include "ecs/archetype.hh"
#include "ecs/hash.hh"

namespace ecs {

    struct query_spec {
        type_set included;
        type_set excluded;

        [[nodiscard]] friend constexpr auto operator<=>(query_spec const&, query_spec const&) = default;
    };

    template <typename P>
    struct param_traits {
        static consteval auto param_id() noexcept -> type_id {
            return idof<std::remove_cvref_t<P>>();
        }
        static constexpr void apply(query_spec& spec) {
            spec.included.insert(idof<std::remove_cvref_t<P>>());
        }
        static constexpr auto fetch(archetype& arch) {
            return [span = arch.span<std::remove_cvref_t<P>>()](size_t index) -> P {
                return static_cast<P>(span[index]);
            };
        }
    };

    template <typename>
    struct function_query_spec;

    template <typename R, typename... Cs>
    struct function_query_spec<std::function<R(Cs...)>> : query_spec {
        constexpr explicit function_query_spec() { (param_traits<Cs>::apply(*this), ...); }
    };

} // namespace ecs

template <>
struct std::hash<ecs::query_spec> {
    [[nodiscard]] constexpr auto operator()(ecs::query_spec const& spec) const noexcept -> size_t {
        return ecs::hasher{}.combine(spec.included).combine(spec.excluded).value();
    }
};

#endif /* ECS_QUERY_SPEC_HH */
