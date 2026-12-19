
#include <ecs/world.hh>

#include <catch2/catch_all.hpp>
#include <cstddef>
#include <format>

TEST_CASE("bench: ecs::for_each single-component", "[benchmark][component]")
{
    static constexpr size_t num_entities = 100'000;
    ecs::world world;

    for (size_t i = 0; i < num_entities; ++i) {
        auto eid = world.spawn();
        world.emplace_component<size_t>(eid, i);
    }

    volatile size_t sum = 0;

    BENCHMARK(std::format("num_entities = {}", num_entities))
    {
        sum = 0;
        world.for_each([&](ecs::entity eid, size_t& value) {
            sum += value;
        });
    };

    constexpr size_t target = num_entities * (num_entities - 1) >> 1;
    REQUIRE(sum == target);
}
