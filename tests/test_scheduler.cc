#include <ecs/scheduler.hh>

#include <catch2/catch_all.hpp>
#include <atomic>
#include <mutex>
#include <vector>

struct SchedulerPosition {
    int x = 0;
};

struct SchedulerVelocity {
    int x = 0;
};

TEST_CASE("scheduler executes systems and updates the world", "[scheduler]")
{
    ecs::world world;
    auto const entity = world.spawn(
        SchedulerPosition{1},
        SchedulerVelocity{2}
    );

    ecs::scheduler scheduler;
    scheduler.add_system([](SchedulerPosition& position, SchedulerVelocity& velocity) {
        position.x += velocity.x;
    });

    scheduler.run(world);

    REQUIRE(world.get_component<SchedulerPosition>(entity).x == 3);
    REQUIRE(world.get_component<SchedulerVelocity>(entity).x == 2);
}

TEST_CASE("scheduler serializes conflicting write and read systems", "[scheduler][dependencies]")
{
    ecs::world world;
    auto const entity = world.spawn(SchedulerPosition{1});

    std::mutex observed_mutex;
    std::vector<int> observed;

    ecs::scheduler scheduler;
    scheduler.add_system([](SchedulerPosition& position) {
        position.x = 10;
    });
    scheduler.add_system([&](SchedulerPosition const& position) {
        std::lock_guard lock{observed_mutex};
        observed.push_back(position.x);
    });
    scheduler.add_system([](SchedulerPosition& position) {
        position.x += 5;
    });

    scheduler.run(world);

    std::lock_guard lock{observed_mutex};
    REQUIRE(observed == std::vector<int>{10});
    REQUIRE(world.get_component<SchedulerPosition>(entity).x == 15);
}

TEST_CASE("scheduler does not serialize systems that only read the same component", "[scheduler][dependencies]")
{
    ecs::world world;
    (void)world.spawn(SchedulerPosition{7});

    std::atomic<int> read_count = 0;

    ecs::scheduler scheduler;
    scheduler.add_system([&](SchedulerPosition const& position) {
        if (position.x == 7) {
            read_count.fetch_add(1);
        }
    });
    scheduler.add_system([&](SchedulerPosition const& position) {
        if (position.x == 7) {
            read_count.fetch_add(1);
        }
    });

    scheduler.run(world);

    REQUIRE(read_count.load() == 2);
}

TEST_CASE("scheduler handles independent components and empty worlds", "[scheduler]")
{
    ecs::world world;
    auto const entity = world.spawn(
        SchedulerPosition{1},
        SchedulerVelocity{2}
    );

    ecs::scheduler scheduler;
    scheduler.add_system([](SchedulerPosition& position) {
        position.x += 10;
    });
    scheduler.add_system([](SchedulerVelocity& velocity) {
        velocity.x += 20;
    });
    scheduler.run(world);

    REQUIRE(world.get_component<SchedulerPosition>(entity).x == 11);
    REQUIRE(world.get_component<SchedulerVelocity>(entity).x == 22);

    ecs::world empty_world;
    ecs::scheduler empty_scheduler;
    empty_scheduler.run(empty_world);
}
