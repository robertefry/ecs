
#ifndef ECS_FACTORY_HH
#define ECS_FACTORY_HH

#include "entity.hh"
#include "type_id.hh"
#include "pool.hh"

#include <unordered_map>

namespace ecs {

    template <typename T>
    using factory = std::unique_ptr<T>(*)();

    [[nodiscard]] inline auto factories() -> auto& {
        static std::unordered_map<type_id,factory<pool>> factory_map {
            {idof<entity>(), make_pool<entity>}
        };
        return factory_map;
    }

    template <typename C>
    void register_component() {
        factories().try_emplace(idof<C>(),make_pool<C>);
    }

} // namespace ecs

#endif /* ECS_FACTORY_HH */
