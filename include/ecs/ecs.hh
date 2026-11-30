
#ifndef ECS_HH
#define ECS_HH

// TODO: Make the entity_t a part of the archetype table, rather than the row primary key
// TODO: Make thread-safe
// TODO: Make resources

#include "ecs/world.hh"

namespace ecs {

    [[nodiscard]] inline auto default_world() -> world& {
        static ecs::world s_world {};
        return s_world;
    }

} // namespace ecs

#endif /* ECS_HH */
