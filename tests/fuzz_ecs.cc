#include <ecs/scheduler.hh>
#include <ecs/resource.hh>
#include <ecs/world.hh>

#include <catch2/catch_all.hpp>

#include <cstddef>
#include <cstdint>
#include <algorithm>
#include <random>
#include <numeric>
#include <optional>
#include <array>
#include <vector>
#include <set>
#include <atomic>
#include <mutex>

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

struct FuzzResource {
    int value;
};

} // namespace

struct FuzzSchedulerProbe {};

struct FuzzSchedulerSet : ecs::system_set {
    int id;

    explicit FuzzSchedulerSet(int id)
        : id{id}
    {}

    friend bool operator==(FuzzSchedulerSet const&, FuzzSchedulerSet const&) = default;
};

template <>
struct std::hash<FuzzSchedulerSet> {
    [[nodiscard]] auto operator()(FuzzSchedulerSet const& set) const noexcept -> size_t {
        return std::hash<int>{}(set.id);
    }
};

TEST_CASE("world invariants survive deterministic random operations", "[fuzz][world]")
{
    constexpr std::uint64_t seed = 0x5eed1234cafeULL;
    constexpr int operation_count = 5'000;
    constexpr size_t active_entity_limit = 64;

    std::mt19937_64 random(seed);
    ecs::world world;
    ecs::scheduler scheduler;
    std::atomic<int> position_read_count = 0;
    std::atomic<int> velocity_read_count = 0;

    scheduler.add_system([](FuzzPosition& position) {
        position.x += 1;
    });
    scheduler.add_system([](FuzzVelocity& velocity) {
        velocity.x += 1.0f;
    });
    scheduler.add_system([](FuzzPosition& position, FuzzVelocity const& velocity) {
        position.y += static_cast<int>(velocity.x);
    });
    scheduler.add_system([&position_read_count](FuzzPosition const&) {
        position_read_count.fetch_add(1);
    });
    scheduler.add_system([&velocity_read_count](FuzzVelocity const&) {
        velocity_read_count.fetch_add(1);
    });

    std::vector<bool> spawned;
    std::vector<ecs::entity> entities;
    std::vector<std::optional<FuzzPosition>> positions;
    std::vector<std::optional<FuzzVelocity>> velocities;

    for (int step = 0; step < operation_count; ++step) {
        auto const operation = random() % 9;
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
        case 5: {
            if (active.empty()) {
                break;
            }
            auto const eid = active[random() % active.size()];
            auto const index = static_cast<size_t>(eid);
            if (random() & 1) {
                if (not positions[index]) {
                    FuzzPosition position{
                        static_cast<int>(random() % 2'000) - 1'000,
                        static_cast<int>(random() % 2'000) - 1'000,
                    };
                    (void)world.emplace_component<FuzzPosition>(eid, position.x, position.y);
                    positions[index] = position;
                }
            } else {
                if (not velocities[index]) {
                    FuzzVelocity velocity{
                        static_cast<float>(random() % 2'000) - 1'000.0f,
                        static_cast<float>(random() % 2'000) - 1'000.0f,
                    };
                    (void)world.emplace_component<FuzzVelocity>(eid, velocity.x, velocity.y);
                    velocities[index] = velocity;
                }
            }
            break;
        }
        case 6: {
            position_read_count.store(0);
            velocity_read_count.store(0);
            scheduler.build().run(world);

            int expected_position_reads = 0;
            int expected_velocity_reads = 0;
            for (size_t eid = 0; eid < spawned.size(); ++eid) {
                if (not spawned[eid]) {
                    continue;
                }
                if (positions[eid]) {
                    positions[eid]->x += 1;
                    ++expected_position_reads;
                }
                if (velocities[eid]) {
                    velocities[eid]->x += 1.0f;
                    ++expected_velocity_reads;
                }
                if (positions[eid] and velocities[eid]) {
                    positions[eid]->y += static_cast<int>(velocities[eid]->x);
                }
            }

            REQUIRE(position_read_count.load() == expected_position_reads);
            REQUIRE(velocity_read_count.load() == expected_velocity_reads);
            break;
        }
        case 7: {
            world.despawn_all();
            for (size_t eid = 0; eid < spawned.size(); ++eid) {
                spawned[eid] = false;
                positions[eid].reset();
                velocities[eid].reset();
            }
            break;
        }
        case 8: {
            world.reset();
            spawned.clear();
            entities.clear();
            positions.clear();
            velocities.clear();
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

        std::set<ecs::entity> queried_world_parameters;
        world.for_each([&](ecs::world const& system_world, ecs::entity eid) {
            auto const index = static_cast<size_t>(eid);
            REQUIRE(&system_world == &world);
            REQUIRE(system_world.is_spawned(eid));
            REQUIRE(spawned[index]);

            if (positions[index]) {
                REQUIRE(system_world.has_component<FuzzPosition>(eid));
                REQUIRE(system_world.get_component<FuzzPosition>(eid) == *positions[index]);
            } else {
                REQUIRE_FALSE(system_world.has_component<FuzzPosition>(eid));
            }
            if (velocities[index]) {
                REQUIRE(system_world.has_component<FuzzVelocity>(eid));
                REQUIRE(system_world.get_component<FuzzVelocity>(eid) == *velocities[index]);
            } else {
                REQUIRE_FALSE(system_world.has_component<FuzzVelocity>(eid));
            }
            queried_world_parameters.insert(eid);
        });
        REQUIRE(queried_world_parameters == expected_active);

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

TEST_CASE("resource invariants survive deterministic random operations", "[fuzz][resource]")
{
    constexpr std::uint64_t seed = 0x7e50a11ceULL;
    constexpr int operation_count = 2'000;
    constexpr size_t active_entity_limit = 32;

    std::mt19937_64 random(seed);
    ecs::world world;
    std::optional<int> expected_resource;
    size_t active_entities = 0;

    for (int step = 0; step < operation_count; ++step) {
        auto const operation = random() % 6;
        INFO("seed=" << seed << " step=" << step);

        switch (operation) {
        case 0:
            if (not expected_resource) {
                int const value = static_cast<int>(random() % 2'000) - 1'000;
                world.emplace_resource<FuzzResource>(value);
                expected_resource = value;
            }
            break;
        case 1:
            if (not expected_resource) {
                int const value = static_cast<int>(random() % 2'000) - 1'000;
                world.insert_resource(FuzzResource{value});
                expected_resource = value;
            }
            break;
        case 2:
            if (expected_resource) {
                int const delta = static_cast<int>(random() % 101) - 50;
                world.get_resource<FuzzResource>().value += delta;
                *expected_resource += delta;
            }
            break;
        case 3:
            if (expected_resource) {
                world.remove_resource<FuzzResource>();
                expected_resource.reset();
            }
            break;
        case 4:
            if (active_entities < active_entity_limit) {
                world.spawn();
                ++active_entities;
            }
            break;
        case 5:
            world.despawn_all();
            active_entities = 0;
            break;
        }

        REQUIRE(world.has_resource<FuzzResource>() == expected_resource.has_value());
        if (expected_resource) {
            REQUIRE(world.get_resource<FuzzResource>().value == *expected_resource);

            size_t visited = 0;
            world.for_each([&](ecs::resource<FuzzResource> resource) {
                REQUIRE(&resource.get() == &world.get_resource<FuzzResource>());
                REQUIRE(resource->value == *expected_resource);
                ++visited;
            });
            REQUIRE(visited == active_entities);
        }
    }
}

TEST_CASE("random system set constraints preserve configured ordering", "[fuzz][scheduler]")
{
    constexpr std::uint64_t seed = 0x5ced1234cafeULL;
    constexpr int trial_count = 24;
    constexpr int system_count = 8;
    constexpr int group_count = 4;
    constexpr int leaf_id_base = 100;
    constexpr int group_id_base = 200;

    std::mt19937_64 random(seed);

    for (int trial = 0; trial < trial_count; ++trial) {
        std::array<int, system_count> rank{};
        std::iota(rank.begin(), rank.end(), 0);
        std::shuffle(rank.begin(), rank.end(), random);

        std::array<int, system_count> group{};
        for (auto& group_id : group) {
            group_id = static_cast<int>(random() % group_count);
        }

        ecs::world world;
        world.spawn(FuzzSchedulerProbe{});

        ecs::scheduler scheduler;
        std::mutex order_mutex;
        std::vector<int> order;
        for (int system = 0; system < system_count; ++system) {
            scheduler.add_system([&, system](FuzzSchedulerProbe const&) {
                std::lock_guard lock{order_mutex};
                order.push_back(system);
            }).in_set(FuzzSchedulerSet{leaf_id_base + system});
            scheduler.configure(FuzzSchedulerSet{leaf_id_base + system})
                .in_set(FuzzSchedulerSet{group_id_base + group[system]});
        }

        std::vector<std::pair<int, int>> required_order;
        for (int before = 0; before < system_count; ++before) {
            for (int after = 0; after < system_count; ++after) {
                if (rank[before] < rank[after] and random() % 5 == 0) {
                    scheduler.configure(FuzzSchedulerSet{leaf_id_base + before})
                        .before(FuzzSchedulerSet{leaf_id_base + after});
                    required_order.emplace_back(before, after);
                }
            }
        }

        std::array<int, group_count> earliest_rank{};
        std::array<int, group_count> latest_rank{};
        earliest_rank.fill(system_count);
        latest_rank.fill(-1);
        for (int system = 0; system < system_count; ++system) {
            earliest_rank[group[system]] = std::min(earliest_rank[group[system]], rank[system]);
            latest_rank[group[system]] = std::max(latest_rank[group[system]], rank[system]);
        }

        for (int before = 0; before < group_count; ++before) {
            if (latest_rank[before] < 0) {
                continue;
            }
            for (int after = 0; after < group_count; ++after) {
                if (earliest_rank[after] <= latest_rank[before] or random() % 3 != 0) {
                    continue;
                }
                scheduler.configure(FuzzSchedulerSet{group_id_base + before})
                    .before(FuzzSchedulerSet{group_id_base + after});
                for (int before_system = 0; before_system < system_count; ++before_system) {
                    for (int after_system = 0; after_system < system_count; ++after_system) {
                        if (group[before_system] == before and group[after_system] == after) {
                            required_order.emplace_back(before_system, after_system);
                        }
                    }
                }
            }
        }

        INFO("seed=" << seed << " trial=" << trial);
        scheduler.build().run(world);

        REQUIRE(order.size() == system_count);
        std::array<int, system_count> position{};
        for (int i = 0; i < system_count; ++i) {
            position[order[i]] = i;
        }
        for (auto const [before, after] : required_order) {
            INFO("before system=" << before << " after system=" << after);
            REQUIRE(position[before] < position[after]);
        }
    }
}
