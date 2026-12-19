
#include <ecs/world.hh>

#include <catch2/catch_all.hpp>
#include <cstddef>
#include <utility>
#include <type_traits>
#include <algorithm>
#include <vector>
#include <set>
#include <unordered_set>


namespace {

    [[nodiscard]] auto spawn_entities(ecs::world& world, size_t count = 20)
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

} // namespace

TEST_CASE("entity is a copyable and movable value type", "[entity]")
{
    static_assert(std::is_copy_constructible_v<ecs::entity>);
    static_assert(std::is_move_constructible_v<ecs::entity>);
    static_assert(not std::is_copy_assignable_v<ecs::entity>);
    static_assert(not std::is_move_assignable_v<ecs::entity>);
    static_assert(not std::is_default_constructible_v<ecs::entity>);
}

TEST_CASE("entity is convertible to size_t", "[entity]")
{
    static_assert(std::is_convertible_v<ecs::entity, size_t>);
    static_assert(not std::is_convertible_v<size_t, ecs::entity>);
}

TEST_CASE("entity ids are stable", "[entity]")
{
    ecs::world world;
    std::vector<ecs::entity> entities = spawn_entities(world);

    SECTION("after copying")
    {
        auto eid_copy = entities.front();
        REQUIRE(static_cast<std::size_t>(eid_copy) == static_cast<std::size_t>(entities.front()));
        REQUIRE(eid_copy == entities.front());
        REQUIRE(world.is_spawned(eid_copy));

        auto eid_new = world.spawn();
        REQUIRE(world.is_spawned(eid_new));
        REQUIRE(std::ranges::none_of(entities, [&](auto eid){ return eid_new == eid; }));
    }

    SECTION("after moving")
    {
        auto eid_copy = entities.front();
        auto eid_move = std::move(entities.front());
        entities.pop_back();

        REQUIRE(static_cast<std::size_t>(eid_move) == static_cast<size_t>(eid_copy));
        REQUIRE(eid_move == eid_copy);
        REQUIRE(world.is_spawned(eid_move));

        auto eid_new = world.spawn();
        REQUIRE(world.is_spawned(eid_new));
        REQUIRE(std::ranges::none_of(entities, [&](auto eid){ return eid_new == eid; }));
    }

    SECTION("after despawning")
    {
        CHECK(entities.size() > 5);
        auto eid = entities[GENERATE_REF(range(0uz,entities.size()))];
        CAPTURE(static_cast<size_t>(eid));

        world.despawn(eid);
        REQUIRE(std::ranges::all_of(entities, [&](auto eid_2){
            return world.is_spawned(eid_2) == (eid != eid_2);
        }));

        auto eid_new = world.spawn();
        REQUIRE(world.is_spawned(eid_new));
        REQUIRE(std::ranges::none_of(entities, [&](auto eid){ return eid_new == eid; }));
    }

    SECTION("after despawning all")
    {
        CHECK(entities.size() > 5);
        world.despawn_all();
        REQUIRE(std::ranges::none_of(entities, [&](auto eid){ return world.is_spawned(eid); }));

        auto eid_new = world.spawn();
        REQUIRE(world.is_spawned(eid_new));
        REQUIRE(std::ranges::none_of(entities, [&](auto eid){ return eid_new == eid; }));
    }
}

TEST_CASE("entity ids are ordered and hashable", "[entity]")
{
    ecs::world world;
    std::vector<ecs::entity> entities = spawn_entities(world);

    SECTION("entity ids are ordered") {
        std::set<ecs::entity> entity_set {entities.begin(), entities.end()};
        REQUIRE(entity_set.size() == entities.size());
    }

    SECTION("ordering is idempotent with indexes")
    {
        for (size_t i = 0; i < entities.size(); ++i)
            for (size_t j = 0; j < entities.size(); ++j)
        {
            REQUIRE((i <=> j) == (entities[i] <=> entities[j]));
        }
    }

    SECTION("entity ids are hashable") {
        std::unordered_set<ecs::entity> entity_set {entities.begin(), entities.end()};
        REQUIRE(entity_set.size() == entities.size());
    }

    SECTION("hashing is stable")
    {
        for (size_t i = 0; i < entities.size(); ++i)
            for (size_t j = 0; j < entities.size(); ++j)
        {
            auto const hash_i = std::hash<ecs::entity>{}(entities[i]);
            auto const hash_j = std::hash<ecs::entity>{}(entities[j]);
            REQUIRE((i == j) == (hash_i == hash_j));
        }
    }
}
