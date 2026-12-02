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
    std::vector<std::optional<FuzzPosition>> positions;
    std::vector<std::optional<FuzzVelocity>> velocities;

    for (int step = 0; step < operation_count; ++step) {
        auto const operation = random() % 5;
        std::vector<size_t> active;

        for (size_t eid = 0; eid < spawned.size(); ++eid) {
            if (spawned[eid]) {
                active.push_back(eid);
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

            ecs::entity_t eid;
            if (shape == 0) {
                eid = world.spawn();
            } else if (shape == 1) {
                eid = world.spawn(*position);
            } else if (shape == 2) {
                eid = world.spawn(*velocity);
            } else {
                eid = world.spawn(*position, *velocity);
            }

            REQUIRE(eid == spawned.size());
            spawned.push_back(false);
            positions.emplace_back();
            velocities.emplace_back();
            spawned[eid] = true;
            positions[eid] = position;
            velocities[eid] = velocity;
            break;
        }
        case 1: {
            if (active.empty()) {
                break;
            }
            auto const eid = active[random() % active.size()];
            world.despawn(eid);
            spawned[eid] = false;
            positions[eid].reset();
            velocities[eid].reset();
            break;
        }
        case 2: {
            if (active.empty()) {
                break;
            }
            auto const eid = active[random() % active.size()];
            if (not positions[eid]) {
                FuzzPosition position{
                    static_cast<int>(random() % 2'000) - 1'000,
                    static_cast<int>(random() % 2'000) - 1'000,
                };
                world.insert_component(eid, position);
                positions[eid] = position;
            }
            break;
        }
        case 3: {
            if (active.empty()) {
                break;
            }
            auto const eid = active[random() % active.size()];
            if (not velocities[eid]) {
                FuzzVelocity velocity{
                    static_cast<float>(random() % 2'000) - 1'000.0f,
                    static_cast<float>(random() % 2'000) - 1'000.0f,
                };
                world.insert_component(eid, velocity);
                velocities[eid] = velocity;
            }
            break;
        }
        case 4: {
            if (active.empty()) {
                break;
            }
            auto const eid = active[random() % active.size()];
            if (random() & 1) {
                if (positions[eid]) {
                    world.remove_component<FuzzPosition>(eid);
                    positions[eid].reset();
                }
            } else {
                if (velocities[eid]) {
                    world.remove_component<FuzzVelocity>(eid);
                    velocities[eid].reset();
                }
            }
            break;
        }
        }

        for (size_t eid = 0; eid < spawned.size(); ++eid) {
            REQUIRE(world.is_spawned(eid) == spawned[eid]);
            if (spawned[eid]) {
                REQUIRE(world.has_component<FuzzPosition>(eid) == positions[eid].has_value());
                REQUIRE(world.has_component<FuzzVelocity>(eid) == velocities[eid].has_value());

                if (positions[eid]) {
                    REQUIRE(world.get_component<FuzzPosition>(eid) == *positions[eid]);
                }
                if (velocities[eid]) {
                    REQUIRE(world.get_component<FuzzVelocity>(eid) == *velocities[eid]);
                }
            }
        }

        std::set<ecs::entity_t> queried_positions;
        world.for_each([&](ecs::entity_t eid, FuzzPosition const& position) {
            REQUIRE(spawned[eid]);
            REQUIRE(positions[eid].has_value());
            REQUIRE(position == *positions[eid]);
            queried_positions.insert(eid);
        });

        std::set<ecs::entity_t> expected_positions;
        for (size_t eid = 0; eid < spawned.size(); ++eid) {
            if (positions[eid]) {
                expected_positions.insert(eid);
            }
        }
        REQUIRE(queried_positions == expected_positions);

        std::set<ecs::entity_t> queried_both;
        world.for_each([&](ecs::entity_t eid, FuzzPosition const& position, FuzzVelocity const& velocity) {
            REQUIRE(spawned[eid]);
            REQUIRE(positions[eid] == position);
            REQUIRE(velocities[eid] == velocity);
            queried_both.insert(eid);
        });

        std::set<ecs::entity_t> expected_both;
        for (size_t eid = 0; eid < spawned.size(); ++eid) {
            if (positions[eid] and velocities[eid]) {
                expected_both.insert(eid);
            }
        }
        REQUIRE(queried_both == expected_both);
    }
}
