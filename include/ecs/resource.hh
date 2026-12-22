
#ifndef ECS_RESOURCE_HH
#define ECS_RESOURCE_HH

#include "ecs/world.hh"
#include "ecs/params.hh"

#include <functional>

namespace ecs {

    template <typename R>
    class resource {

        std::reference_wrapper<R> data_;

    public:

        explicit resource(R& data) : data_{data} {}

        [[nodiscard]] auto get(this auto&& self) -> R& {
            return std::forward_like<decltype(self)>(self).data_.get();
        }

        [[nodiscard]] auto operator*(this auto&& self) -> R& {
            return std::forward_like<decltype(self)>(self).get();
        }

        [[nodiscard]] auto operator->(this auto&& self) -> R* {
            return &std::forward_like<decltype(self)>(self).get();
        }

    };

    template <typename R> struct param_traits<ecs::resource<R>>
    {
        using value_type = std::remove_cvref_t<R>;
        static constexpr auto match_mode = ecs::match_modes::optional;
        static constexpr auto fetch_mode = ecs::fetch_mode_of_v<R&>;

        static constexpr auto fetcher(query_context const& ctx) {
            auto resource = ecs::resource<R>{ ctx.world.get_resource<std::remove_cvref_t<R>>() };
            return [=](size_t) { return resource; };
        }
    };

} // namespace ecs

#endif /* ECS_RESOURCE_HH */
