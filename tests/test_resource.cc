#include <ecs/resource.hh>
#include <ecs/scheduler.hh>

#include <catch2/catch_all.hpp>

#include <memory>
#include <type_traits>

namespace {

struct TestResource {
    int value;
};

struct MoveOnlyResource {
    std::unique_ptr<int> value;

    explicit MoveOnlyResource(int initial)
        : value{std::make_unique<int>(initial)}
    {}
};

} // namespace

TEST_CASE("world stores, accesses, and removes resources", "[world][resource]")
{
    ecs::world world;

    REQUIRE_FALSE(world.has_resource<TestResource>());

    auto& inserted = world.emplace_resource<TestResource>(42);
    static_assert(std::is_same_v<decltype(inserted), TestResource&>);
    REQUIRE(world.has_resource<TestResource>());
    REQUIRE(inserted.value == 42);
    REQUIRE(&world.get_resource<TestResource>() == &inserted);

    inserted.value = 84;
    REQUIRE(world.get_resource<TestResource>().value == 84);

    ecs::world const& const_world = world;
    auto const& const_resource = const_world.get_resource<TestResource>();
    static_assert(std::is_same_v<decltype(const_resource), TestResource const&>);
    REQUIRE(const_resource.value == 84);

    world.remove_resource<TestResource>();
    REQUIRE_FALSE(world.has_resource<TestResource>());

    MoveOnlyResource source{123};
    auto& move_only = world.insert_resource(std::move(source));
    static_assert(std::is_same_v<decltype(move_only), MoveOnlyResource&>);
    REQUIRE(world.has_resource<MoveOnlyResource>());
    REQUIRE(*world.get_resource<MoveOnlyResource>().value == 123);
}

TEST_CASE("world reset and despawn_all handle resources independently", "[world][resource]")
{
    ecs::world world;
    auto const eid = world.spawn();
    world.emplace_resource<TestResource>(7);

    world.despawn_all();
    REQUIRE_FALSE(world.is_spawned(eid));
    REQUIRE(world.has_resource<TestResource>());
    REQUIRE(world.get_resource<TestResource>().value == 7);

    world.reset();
    REQUIRE_FALSE(world.has_resource<TestResource>());
}

TEST_CASE("resource parameters access shared world state through queries", "[world][resource][queries]")
{
    ecs::world world;
    world.spawn();
    world.spawn();
    auto& stored = world.emplace_resource<TestResource>(1);

    size_t visited = 0;
    world.for_each([&](ecs::resource<TestResource> resource) {
        static_assert(std::is_same_v<decltype(resource.get()), TestResource&>);
        REQUIRE(&resource.get() == &stored);
        ++resource->value;
        ++visited;
    });

    REQUIRE(visited == 2);
    REQUIRE(stored.value == 3);

    size_t read_only_visited = 0;
    world.for_each([&](ecs::resource<TestResource const> resource) {
        static_assert(std::is_same_v<decltype(resource.get()), TestResource const&>);
        REQUIRE(resource->value == 3);
        ++read_only_visited;
    });
    REQUIRE(read_only_visited == 2);
}

TEST_CASE("scheduler orders systems that conflict on resource access", "[scheduler][resource]")
{
    ecs::world world;
    world.spawn();
    world.emplace_resource<TestResource>(0);

    ecs::scheduler scheduler;
    int observed_value = -1;
    scheduler.add_system([](ecs::resource<TestResource> resource) {
        ++resource->value;
    });
    scheduler.add_system([&observed_value](ecs::resource<TestResource const> resource) {
        observed_value = resource->value;
    });

    scheduler.build().run(world);
    REQUIRE(observed_value == 1);
    REQUIRE(world.get_resource<TestResource>().value == 1);
}
