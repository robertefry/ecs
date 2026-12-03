#include <ecs/world.hh>

#include <catch2/catch_all.hpp>

#include <cstdint>
#include <optional>
#include <random>
#include <set>
#include <vector>

namespace {

struct FuzzPosition {
    int x;
    int y;
    friend auto operator<=>(FuzzPosition const&, FuzzPosition const&) = default;
};

struct FuzzVelocity {
    float x;
    float y;
    friend auto operator<=>(FuzzVelocity const&, FuzzVelocity const&) = default;
};

} // namespace

TEST_CASE("world invariants survive deterministic random operations", "[fuzz][world]")
{
    constexpr std::uint64_t seed = 0x5eed1234cafeULL;
    constexpr int operation_count = 5'000;
    constexpr size_t active_entity_limit = 64;

    std::mt19937_64 random(seed);
    ecs::world world;

    std::vector<bool> spawned;
    std::vector<ecs::entity> entities;
    std::vector<std::optional<FuzzPosition>> positions;
    std::vector<std::optional<FuzzVelocity>> velocities;

    for (int step = 0; step < operation_count; ++step) {
        auto const operation = random() % 5;
        std::vector<ecs::entity> active;

        for (size_t eid = 0; eid < spawned.size(); ++eid) {
            if (spawned[eid]) {
                active.push_back(entities[eid]);
            }
        }

        INFO("seed=" << seed << " step=" << step);

        switch (operation) {
        case 0: {
            if (active.size() == active_entity_limit) {
                break;
            }

            auto const shape = random() % 4;
            std::optional<FuzzPosition> position;
            std::optional<FuzzVelocity> velocity;
            if (shape == 1 or shape == 3) {
                position.emplace(
                    static_cast<int>(random() % 2'000) - 1'000,
                    static_cast<int>(random() % 2'000) - 1'000
                );
            }
            if (shape == 2 or shape == 3) {
                velocity.emplace(
                    static_cast<float>(random() % 2'000) - 1'000.0f,
                    static_cast<float>(random() % 2'000) - 1'000.0f
                );
            }

            ecs::entity eid = [&]{
                if (shape == 0) {
                    return world.spawn();
                } else if (shape == 1) {
                    return world.spawn(*position);
                } else if (shape == 2) {
                    return world.spawn(*velocity);
                } else {
                    return world.spawn(*position, *velocity);
                }
            }();

            auto const index = static_cast<size_t>(eid);
            REQUIRE(index == spawned.size());
            spawned.push_back(false);
            entities.push_back(eid);
            positions.emplace_back();
            velocities.emplace_back();
            spawned[index] = true;
            positions[index] = position;
            velocities[index] = velocity;
            break;
        }
        case 1: {
            if (active.empty()) {
                break;
            }
            auto const eid = active[random() % active.size()];
            world.despawn(eid);
            auto const index = static_cast<size_t>(eid);
            spawned[index] = false;
            positions[index].reset();
            velocities[index].reset();
            break;
        }
        case 2: {
            if (active.empty()) {
                break;
            }
            auto const eid = active[random() % active.size()];
            auto const index = static_cast<size_t>(eid);
            if (not positions[index]) {
                FuzzPosition position{
                    static_cast<int>(random() % 2'000) - 1'000,
                    static_cast<int>(random() % 2'000) - 1'000,
                };
                world.insert_component(eid, position);
                positions[index] = position;
            }
            break;
        }
        case 3: {
            if (active.empty()) {
                break;
            }
            auto const eid = active[random() % active.size()];
            auto const index = static_cast<size_t>(eid);
            if (not velocities[index]) {
                FuzzVelocity velocity{
                    static_cast<float>(random() % 2'000) - 1'000.0f,
                    static_cast<float>(random() % 2'000) - 1'000.0f,
                };
                world.insert_component(eid, velocity);
                velocities[index] = velocity;
            }
            break;
        }
        case 4: {
            if (active.empty()) {
                break;
            }
            auto const eid = active[random() % active.size()];
            auto const index = static_cast<size_t>(eid);
            if (random() & 1) {
                if (positions[index]) {
                    world.remove_component<FuzzPosition>(eid);
                    positions[index].reset();
                }
            } else {
                if (velocities[index]) {
                    world.remove_component<FuzzVelocity>(eid);
                    velocities[index].reset();
                }
            }
            break;
        }
        }

        for (size_t eid = 0; eid < spawned.size(); ++eid) {
            REQUIRE(world.is_spawned(entities[eid]) == spawned[eid]);
            if (spawned[eid]) {
                REQUIRE(world.has_component<FuzzPosition>(entities[eid]) == positions[eid].has_value());
                REQUIRE(world.has_component<FuzzVelocity>(entities[eid]) == velocities[eid].has_value());

                if (positions[eid]) {
                    REQUIRE(world.get_component<FuzzPosition>(entities[eid]) == *positions[eid]);
                }
                if (velocities[eid]) {
                    REQUIRE(world.get_component<FuzzVelocity>(entities[eid]) == *velocities[eid]);
                }
            }
        }

        std::set<ecs::entity> queried_positions;
        world.for_each([&](ecs::entity eid, FuzzPosition const& position) {
            auto const index = static_cast<size_t>(eid);
            REQUIRE(spawned[index]);
            REQUIRE(positions[index].has_value());
            REQUIRE(position == *positions[index]);
            queried_positions.insert(eid);
        });

        std::set<ecs::entity> expected_positions;
        for (size_t eid = 0; eid < spawned.size(); ++eid) {
            if (positions[eid]) {
                expected_positions.insert(entities[eid]);
            }
        }
        REQUIRE(queried_positions == expected_positions);

        std::set<ecs::entity> queried_optional_positions;
        world.for_each([&](ecs::entity eid, FuzzPosition* position) {
            auto const index = static_cast<size_t>(eid);
            REQUIRE(spawned[index]);
            if (positions[index]) {
                REQUIRE(position == &world.get_component<FuzzPosition>(eid));
            } else {
                REQUIRE(position == nullptr);
            }
            queried_optional_positions.insert(eid);
        });

        std::set<ecs::entity> expected_active;
        for (size_t eid = 0; eid < spawned.size(); ++eid) {
            if (spawned[eid]) {
                expected_active.insert(entities[eid]);
            }
        }
        REQUIRE(queried_optional_positions == expected_active);

        std::set<ecs::entity> queried_both;
        world.for_each([&](ecs::entity eid, FuzzPosition const& position, FuzzVelocity const& velocity) {
            auto const index = static_cast<size_t>(eid);
            REQUIRE(spawned[index]);
            REQUIRE(positions[index] == position);
            REQUIRE(velocities[index] == velocity);
            queried_both.insert(eid);
        });

        std::set<ecs::entity> expected_both;
        for (size_t eid = 0; eid < spawned.size(); ++eid) {
            if (positions[eid] and velocities[eid]) {
                expected_both.insert(entities[eid]);
            }
        }
        REQUIRE(queried_both == expected_both);

        std::set<ecs::entity> queried_with_velocity;
        world.for_each([&](ecs::entity eid, FuzzPosition const&, ecs::with<FuzzVelocity>) {
            queried_with_velocity.insert(eid);
        });
        REQUIRE(queried_with_velocity == expected_both);

        std::set<ecs::entity> queried_without_velocity;
        world.for_each([&](ecs::entity eid, FuzzPosition const&, ecs::without<FuzzVelocity>) {
            queried_without_velocity.insert(eid);
        });
        std::set<ecs::entity> expected_without_velocity;
        for (size_t eid = 0; eid < spawned.size(); ++eid) {
            if (positions[eid] and not velocities[eid]) {
                expected_without_velocity.insert(entities[eid]);
            }
        }
        REQUIRE(queried_without_velocity == expected_without_velocity);
    }
}
