
#ifndef ECS_TEST_FIXTURES_HH
#define ECS_TEST_FIXTURES_HH

#include "ecs/world.hh"

#include <catch2/catch_all.hpp>
#include <cstddef>
#include <vector>
#include <algorithm>

struct EcsFixture {

    ecs::world world;

    [[nodiscard]] auto spawn_entities(size_t count = 20)
    {
        std::vector<ecs::entity> entities;

        for (size_t i = 0; i < count; ++i) {
            auto const eid_new = world.spawn();
            REQUIRE(world.is_spawned(eid_new));
            REQUIRE(std::ranges::none_of(entities, [&](auto eid){ return eid_new == eid; }));
            entities.emplace_back(eid_new);
        }
        return entities;
    }

};

#endif /* ECS_TEST_FIXTURES_HH */
