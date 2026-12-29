#include <ecs/scheduler.hh>
#include <ecs/world.hh>

#include <catch2/catch_all.hpp>
#include <cstddef>
#include <stdexcept>
#include <set>
#include <vector>
#include <atomic>
#include <mutex>

struct SchedulerPosition {
    int x = 0;
};

struct SchedulerVelocity {
    int x = 0;
};

struct SchedulerPhase : ecs::system_set {};
struct SchedulerChildPhase : ecs::system_set {};
struct SchedulerLaterPhase : ecs::system_set {};
struct SchedulerFirstPhase : ecs::system_set {};
struct SchedulerSecondPhase : ecs::system_set {};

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

    scheduler.build().run(world);

    REQUIRE(world.get_component<SchedulerPosition>(entity).x == 3);
    REQUIRE(world.get_component<SchedulerVelocity>(entity).x == 2);
}

TEST_CASE("scheduler passes the world to system parameters", "[scheduler][params]")
{
    ecs::world world;
    auto const positioned = world.spawn(SchedulerPosition{1});
    auto const unpositioned = world.spawn();

    std::vector<ecs::entity> visited;
    bool received_world = true;
    bool all_entities_spawned = true;
    ecs::scheduler scheduler;
    scheduler.add_system([&](ecs::world const& system_world, ecs::entity eid) {
        received_world = (received_world and (&system_world == &world));
        all_entities_spawned = (all_entities_spawned and system_world.is_spawned(eid));
        visited.push_back(eid);
    });

    scheduler.build().run(world);

    REQUIRE(received_world);
    REQUIRE(all_entities_spawned);
    REQUIRE(visited.size() == 2);
    REQUIRE(std::set<ecs::entity>{visited.begin(), visited.end()}
            == std::set<ecs::entity>{positioned, unpositioned});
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

    scheduler.build().run(world);

    std::lock_guard lock{observed_mutex};
    REQUIRE(observed == std::vector<int>{10});
    REQUIRE(world.get_component<SchedulerPosition>(entity).x == 15);
}

TEST_CASE("scheduler does not serialize systems that only read the same component", "[scheduler][dependencies]")
{
    ecs::world world;
    world.spawn(SchedulerPosition{7});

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

    scheduler.build().run(world);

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
    scheduler.build().run(world);

    REQUIRE(world.get_component<SchedulerPosition>(entity).x == 11);
    REQUIRE(world.get_component<SchedulerVelocity>(entity).x == 22);

    ecs::world empty_world;
    ecs::scheduler empty_scheduler;
    empty_scheduler.build().run(empty_world);
}

TEST_CASE("scheduler orders systems before and after system sets", "[scheduler][system-sets]")
{
    ecs::world world;
    world.spawn(SchedulerPosition{});

    std::mutex order_mutex;
    std::vector<int> order;
    auto const record = [&](int index, SchedulerPosition&) {
        std::lock_guard lock{order_mutex};
        order.push_back(index);
    };

    ecs::scheduler scheduler;
    scheduler.add_system([&](SchedulerPosition& position) { record(0, position); })
        .after(SchedulerPhase{});
    scheduler.add_system([&](SchedulerPosition& position) { record(1, position); })
        .in_set(SchedulerPhase{});
    scheduler.add_system([&](SchedulerPosition& position) { record(2, position); })
        .before(SchedulerPhase{});

    scheduler.build().run(world);

    REQUIRE(order == std::vector<int>{2, 1, 0});
}

TEST_CASE("scheduler applies parent set ordering to nested members", "[scheduler][system-sets]")
{
    ecs::world world;
    world.spawn(SchedulerPosition{});

    std::mutex order_mutex;
    std::vector<int> order;
    auto const record = [&](int index) {
        std::lock_guard lock{order_mutex};
        order.push_back(index);
    };

    ecs::scheduler scheduler;
    scheduler.add_system([&](SchedulerPosition&) { record(0); })
        .in_set(SchedulerLaterPhase{});
    scheduler.add_system([&](SchedulerPosition&) { record(1); })
        .in_set(SchedulerChildPhase{});
    scheduler.add_system([&](SchedulerPosition&) { record(2); })
        .in_set(SchedulerPhase{});
    scheduler.add_system([&](SchedulerPosition&) { record(3); })
        .in_set(SchedulerChildPhase{});
    scheduler.configure(SchedulerChildPhase{}).in_set(SchedulerPhase{});
    scheduler.configure(SchedulerPhase{}).before(SchedulerLaterPhase{});

    scheduler.build().run(world);

    REQUIRE(order == std::vector<int>{1, 2, 3, 0});
}

TEST_CASE("scheduler rejects cycles in system set nesting and ordering", "[scheduler][system-sets]")
{
    SECTION("nesting cycle")
    {
        ecs::scheduler scheduler;
        scheduler.add_system([](SchedulerPosition&) {}).in_set(SchedulerFirstPhase{});
        scheduler.configure(SchedulerFirstPhase{}).in_set(SchedulerSecondPhase{});
        scheduler.configure(SchedulerSecondPhase{}).in_set(SchedulerFirstPhase{});

        REQUIRE_THROWS_AS(scheduler.build(), std::logic_error);
    }

    SECTION("system set self dependency")
    {
        ecs::scheduler scheduler;
        scheduler.add_system([](SchedulerPosition&) {}).in_set(SchedulerFirstPhase{});
        scheduler.configure(SchedulerFirstPhase{}).before(SchedulerFirstPhase{});

        REQUIRE_THROWS_AS(scheduler.build(), std::logic_error);
    }

    SECTION("ordering cycle")
    {
        ecs::scheduler scheduler;
        scheduler.add_system([](SchedulerPosition&) {}).in_set(SchedulerFirstPhase{});
        scheduler.add_system([](SchedulerPosition&) {}).in_set(SchedulerSecondPhase{});
        scheduler.configure(SchedulerFirstPhase{}).before(SchedulerSecondPhase{});
        scheduler.configure(SchedulerSecondPhase{}).before(SchedulerFirstPhase{});

        REQUIRE_THROWS_AS(scheduler.build(), std::logic_error);
    }
}

TEST_CASE("thread pool forwards arguments and reports idle state", "[thread-pool]")
{
    ecs::thread_pool pool{2};

    auto future = pool.enqueue([](int value, int increment) {
        return value + increment;
    }, 1, 2);

    REQUIRE(future.get() == 3);
    pool.wait();
    REQUIRE(pool.is_idle());
    REQUIRE(pool.num_workers() == 2);
}

TEST_CASE("thread pool runs tasks inline with no workers", "[thread-pool]")
{
    ecs::thread_pool pool{ecs::inline_execution};
    bool ran = false;

    auto future = pool.enqueue([&] {
        ran = true;
        return 42;
    });

    REQUIRE(pool == ecs::inline_execution);
    REQUIRE(ecs::inline_execution == pool);
    REQUIRE(pool.num_workers() == 0);
    REQUIRE(ran);
    REQUIRE(future.get() == 42);
    REQUIRE(pool.is_idle());
}

TEST_CASE("thread pool treats zero workers as inline execution", "[thread-pool]")
{
    ecs::thread_pool pool{0};
    bool ran = false;

    auto future = pool.enqueue([&] {
        ran = true;
        return 42;
    });

    REQUIRE(pool == ecs::inline_execution);
    REQUIRE(ran);
    REQUIRE(future.get() == 42);
    REQUIRE(pool.is_idle());
}

TEST_CASE("scheduler runs dependent systems with a no-worker pool", "[scheduler][thread-pool]")
{
    ecs::world world;
    auto const entity = world.spawn(SchedulerPosition{1});
    ecs::thread_pool pool{ecs::inline_execution};

    ecs::scheduler scheduler;
    scheduler.add_system([](SchedulerPosition& position) {
        position.x += 1;
    });
    scheduler.add_system([](SchedulerPosition& position) {
        position.x *= 2;
    });

    scheduler.build().run(pool, world);

    REQUIRE(world.get_component<SchedulerPosition>(entity).x == 4);
}
