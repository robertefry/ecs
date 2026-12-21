
#include <ecs/world.hh>

#include <catch2/catch_all.hpp>
#include <cstddef>
#include <utility>
#include <type_traits>
#include <algorithm>
#include <vector>
#include <set>
#include <map>
#include <string>
#include <memory>

struct Text {
    std::string data;
    explicit Text(std::string data) : data{std::move(data)} {}
    Text(Text&&) noexcept = default;
    Text& operator=(Text&&) noexcept = default;
    friend auto operator<=>(Text const&, Text const&) = default;
};

struct Color {
    float r,g,b;
    friend auto operator<=>(Color const&, Color const&) = default;
};

struct Position {
    int x;
    int y;
    friend auto operator<=>(Position const&, Position const&) = default;
};

struct Velocity {
    float x;
    float y;
    friend auto operator<=>(Velocity const&, Velocity const&) = default;
};

struct MoveOnly {
    std::unique_ptr<int> value;

    explicit MoveOnly(int value) : value{std::make_unique<int>(value)} {}
    MoveOnly(MoveOnly&&) noexcept = default;
    MoveOnly& operator=(MoveOnly&&) noexcept = default;
};

TEST_CASE("world reports whether entities have components", "[world][components]")
{
    ecs::world world;

    auto const e1 = world.spawn();
    auto const e2 = world.spawn();

    REQUIRE(not world.has_component<Text>(e1));
    auto& inserted = world.insert_component(e1, Text{"some text 1"});
    static_assert(std::is_same_v<decltype(inserted), Text&>);
    REQUIRE(inserted.data == "some text 1");
    REQUIRE(world.has_component<Text>(e1));

    REQUIRE(not world.has_component<Text>(e2));
    world.emplace_component<Text>(e2, "some text 2");
    REQUIRE(world.has_component<Text>(e2));
}

TEST_CASE("world returns components and iterates matching entities", "[world][components][queries]")
{
    ecs::world world;
    auto const e1 = world.spawn();
    auto const e2 = world.spawn();

    world.emplace_component<Text>(e1, "some text 1");
    REQUIRE(world.has_component<Text>(e1));
    auto& mutable_text = world.get_component<Text>(e1);
    static_assert(std::is_same_v<decltype(mutable_text), Text&>);
    REQUIRE(mutable_text.data == "some text 1");
    REQUIRE(not world.has_component<Color>(e1));

    world.insert_component(e2, Color{ .r = 1.0f, .g = 0.0f, .b = 0.0f });
    REQUIRE(world.has_component<Color>(e2));
    REQUIRE(world.get_component<Color>(e2) == Color{ .r = 1.0f, .g = 0.0f, .b = 0.0f });
    REQUIRE(not world.has_component<Text>(e2));

    world.emplace_component<Text>(e2, "some text 2");
    REQUIRE(world.has_component<Text>(e2));
    REQUIRE(world.get_component<Text>(e2).data == "some text 2");

    std::set<std::string> text;
    world.for_each([&](ecs::entity eid, Text const& value){ text.insert(value.data); });
    REQUIRE(text == std::set<std::string>{"some text 1", "some text 2"});
}

TEST_CASE("world adds and removes components without disturbing other components", "[world][components]")
{
    ecs::world world;

    auto const e1 = world.spawn();
    REQUIRE(not world.has_component<Text>(e1));
    REQUIRE(not world.has_component<Color>(e1));

    world.emplace_component<Text>(e1, "some text");
    REQUIRE(world.has_component<Text>(e1));
    REQUIRE(world.get_component<Text>(e1).data == "some text");
    REQUIRE(not world.has_component<Color>(e1));

    world.insert_component(e1, Color{ .r = 1.0f, .g = 0.0f, .b = 0.0f });
    REQUIRE(world.has_component<Text>(e1));
    REQUIRE(world.get_component<Text>(e1).data == "some text");
    REQUIRE(world.has_component<Color>(e1));
    REQUIRE(world.get_component<Color>(e1) == Color{ .r = 1.0f, .g = 0.0f, .b = 0.0f });

    world.remove_component<Text>(e1);
    REQUIRE(not world.has_component<Text>(e1));
    REQUIRE(world.has_component<Color>(e1));
    REQUIRE(world.get_component<Color>(e1) == Color{ .r = 1.0f, .g = 0.0f, .b = 0.0f });

    world.remove_component<Color>(e1);
    REQUIRE(not world.has_component<Text>(e1));
    REQUIRE(not world.has_component<Color>(e1));
}

TEST_CASE("world despawning moves the last entity into the erased row", "[world][lifecycle]")
{
    ecs::world world;
    auto const e1 = world.spawn();
    auto const e2 = world.spawn();
    world.insert_component(e1, Position{1, 2});
    world.insert_component(e2, Position{3, 4});

    world.despawn(e1);

    REQUIRE_FALSE(world.is_spawned(e1));
    REQUIRE(world.is_spawned(e2));
    REQUIRE(world.get_component<Position>(e2) == Position{3, 4});

    std::set<ecs::entity> visited;
    world.for_each([&](ecs::entity eid, Position const&) {
        visited.insert(eid);
    });
    REQUIRE(visited == std::set<ecs::entity>{e2});
}

TEST_CASE("world spawns entities with components", "[world][components][lifecycle]")
{
    ecs::world world;

    Position source{1, 2};
    auto const position_only = world.spawn(source);
    REQUIRE(world.get_component<Position>(position_only) == Position{1, 2});

    source.x = 3;
    REQUIRE(world.get_component<Position>(position_only) == Position{1, 2});

    auto const multiple_components = world.spawn(
        Position{4, 5}, Velocity{1.5f, -2.5f}, Text{"spawned"}
    );
    REQUIRE(world.get_component<Position>(multiple_components) == Position{4, 5});
    REQUIRE(world.get_component<Velocity>(multiple_components) == Velocity{1.5f, -2.5f});
    REQUIRE(world.get_component<Text>(multiple_components).data == "spawned");

    auto const move_only = world.spawn(MoveOnly{42});
    REQUIRE(*world.get_component<MoveOnly>(move_only).value == 42);

    std::set<ecs::entity> queried_positions;
    world.for_each([&](ecs::entity eid, Position const& position) {
        REQUIRE(world.is_spawned(eid));
        REQUIRE(position == world.get_component<Position>(eid));
        queried_positions.insert(eid);
    });
    REQUIRE(queried_positions == std::set<ecs::entity>{position_only, multiple_components});
}

TEST_CASE("component changes preserve entities and their remaining components", "[world][components][archetypes]")
{
    ecs::world world;
    auto const e1 = world.spawn();
    auto const e2 = world.spawn();

    world.insert_component(e1, Position{10, 20});
    world.insert_component(e1, Velocity{1.5f, -2.5f});
    world.insert_component(e2, Position{30, 40});

    world.remove_component<Velocity>(e1);
    REQUIRE(world.get_component<Position>(e1) == Position{10, 20});
    REQUIRE_FALSE(world.has_component<Velocity>(e1));

    world.remove_component<Position>(e1);
    REQUIRE_FALSE(world.has_component<Position>(e1));
    REQUIRE(world.get_component<Position>(e2) == Position{30, 40});

    world.insert_component(e2, Color{.r = 0.1f, .g = 0.2f, .b = 0.3f});
    REQUIRE(world.get_component<Position>(e2) == Position{30, 40});
    REQUIRE(world.get_component<Color>(e2) == Color{.r = 0.1f, .g = 0.2f, .b = 0.3f});
}

TEST_CASE("world supports move-only components", "[world][components]")
{
    ecs::world world;
    auto const eid = world.spawn();
    auto& added = world.emplace_component<MoveOnly>(eid, 42);
    static_assert(std::is_same_v<decltype(added), MoveOnly&>);

    REQUIRE(added.value);
    REQUIRE(*added.value == 42);
    world.for_each([](ecs::entity, MoveOnly& move_only) {
        static_assert(std::is_same_v<decltype(move_only), MoveOnly&>);
        REQUIRE(move_only.value);
        *move_only.value = 84;
    });
    REQUIRE(world.get_component<MoveOnly>(eid).value);
    REQUIRE(*world.get_component<MoveOnly>(eid).value == 84);

    world.remove_component<MoveOnly>(eid);
    REQUIRE_FALSE(world.has_component<MoveOnly>(eid));
}

TEST_CASE("queries include entities containing every requested component", "[world][queries]")
{
    ecs::world world;
    auto const both = world.spawn();
    auto const position_only = world.spawn();
    auto const velocity_only = world.spawn();

    world.insert_component(both, Position{1, 1});
    world.insert_component(both, Velocity{2, 2});
    world.insert_component(position_only, Position{3, 3});
    world.insert_component(velocity_only, Velocity{4, 4});

    std::set<ecs::entity> position_entities;
    world.for_each([&](ecs::entity eid, Position const&) {
        position_entities.insert(eid);
    });
    REQUIRE(position_entities == std::set<ecs::entity>{both, position_only});

    std::set<ecs::entity> velocity_entities;
    world.for_each([&](ecs::entity eid, Velocity const&) {
        velocity_entities.insert(eid);
    });
    REQUIRE(velocity_entities == std::set<ecs::entity>{both, velocity_only});

    std::set<ecs::entity> position_velocity_entities;
    world.for_each([&](ecs::entity eid, Position const& position, Velocity const& velocity) {
        REQUIRE(position == Position{1, 1});
        REQUIRE(velocity == Velocity{2, 2});
        position_velocity_entities.insert(eid);
    });
    REQUIRE(position_velocity_entities == std::set<ecs::entity>{both});

    std::set<ecs::entity> all_entities;
    world.for_each([&](ecs::entity eid) {
        all_entities.insert(eid);
    });
    REQUIRE(all_entities == std::set<ecs::entity>{both, position_only, velocity_only});
}

TEST_CASE("query cache discovers newly created matching archetypes", "[world][queries][cache]")
{
    ecs::world world;
    auto const e1 = world.spawn();
    world.insert_component(e1, Position{1, 2});

    std::vector<Position> positions;
    world.for_each([&](ecs::entity, Position const& position) {
        positions.push_back(position);
    });
    REQUIRE(positions == std::vector<Position>{{1, 2}});

    auto const e2 = world.spawn();
    world.insert_component(e2, Position{3, 4});
    positions.clear();

    world.for_each([&](ecs::entity, Position const& position) {
        positions.push_back(position);
    });
    REQUIRE(positions.size() == 2);
    REQUIRE(std::set<Position>{positions.begin(), positions.end()}
            == std::set<Position>{Position{1, 2}, Position{3, 4}});
}

TEST_CASE("systems process matching entities across different archetypes", "[world][systems][archetypes]")
{
    ecs::world world;

    auto const position_only = world.spawn();
    world.insert_component(position_only, Position{1, 10});

    auto const position_velocity = world.spawn();
    world.insert_component(position_velocity, Position{2, 20});
    world.insert_component(position_velocity, Velocity{1.0f, -1.0f});

    auto const position_color = world.spawn();
    world.insert_component(position_color, Position{3, 30});
    world.insert_component(position_color, Color{.r = 1.0f, .g = 0.5f, .b = 0.25f});

    auto const velocity_only = world.spawn();
    world.insert_component(velocity_only, Velocity{2.0f, 2.0f});

    std::set<ecs::entity> visited;
    world.for_each([&](ecs::entity eid, Position& position) {
        visited.insert(eid);
        position.x *= 10;
        position.y += 100;
    });

    REQUIRE(visited == std::set<ecs::entity>{
        position_only,
        position_velocity,
        position_color,
    });
    REQUIRE(world.get_component<Position>(position_only) == Position{10, 110});
    REQUIRE(world.get_component<Position>(position_velocity) == Position{20, 120});
    REQUIRE(world.get_component<Position>(position_color) == Position{30, 130});

    REQUIRE(world.get_component<Velocity>(position_velocity) == Velocity{1.0f, -1.0f});
    REQUIRE(world.get_component<Velocity>(velocity_only) == Velocity{2.0f, 2.0f});
    REQUIRE(world.get_component<Color>(position_color)
            == Color{.r = 1.0f, .g = 0.5f, .b = 0.25f});
}

TEST_CASE("queries preserve component parameter semantics", "[world][queries]")
{
    ecs::world world;
    auto const e1 = world.spawn();
    auto const e2 = world.spawn();
    world.insert_component(e1, Position{1, 2});
    world.insert_component(e2, Position{3, 4});

    world.for_each([](ecs::entity, Position const& position) {
        static_assert(std::is_same_v<decltype(position), Position const&>);
        REQUIRE(position.x >= 0);
    });

    world.for_each([](ecs::entity, Position& position) {
        static_assert(std::is_same_v<decltype(position), Position&>);
        position.x *= 10;
        position.y *= 10;
    });

    REQUIRE(world.get_component<Position>(e1) == Position{10, 20});
    REQUIRE(world.get_component<Position>(e2) == Position{30, 40});

    world.for_each([](ecs::entity, Position& position) {
        static_assert(std::is_same_v<decltype(position), Position&>);
        position.x += 1;
        position.y += 1;
    });

    REQUIRE(world.get_component<Position>(e1) == Position{11, 21});
    REQUIRE(world.get_component<Position>(e2) == Position{31, 41});

    std::vector<Position> copied;
    world.for_each([&](ecs::entity, Position value) {
        static_assert(std::is_same_v<decltype(value), Position>);
        value.x = -value.x;
        copied.push_back(value);
    });

    REQUIRE(copied.size() == 2);
    REQUIRE(std::set<Position>{copied.begin(), copied.end()}
            == std::set<Position>{Position{-11, 21}, Position{-31, 41}});
    REQUIRE(world.get_component<Position>(e1) == Position{11, 21});
    REQUIRE(world.get_component<Position>(e2) == Position{31, 41});
}

TEST_CASE("systems accept copied components and archetype filters", "[world][systems][params]")
{
    ecs::world world;
    auto const matching = world.spawn(Position{1, 2}, Velocity{3.0f, 4.0f});
    auto const missing_velocity = world.spawn(Position{5, 6});
    auto const missing_position = world.spawn(Velocity{7.0f, 8.0f});

    std::set<ecs::entity> visited;
    world.for_each([&](ecs::entity eid, Position position, ecs::with<Velocity>) {
        static_assert(std::is_same_v<decltype(position), Position>);
        visited.insert(eid);
        position.x = 100;
    });

    REQUIRE(visited == std::set<ecs::entity>{matching});
    REQUIRE(world.get_component<Position>(matching) == Position{1, 2});
    REQUIRE(world.get_component<Position>(missing_velocity) == Position{5, 6});
    REQUIRE(world.get_component<Velocity>(missing_position) == Velocity{7.0f, 8.0f});
}

TEST_CASE("systems accept mutable and const world parameters", "[world][systems][params]")
{
    ecs::world world;
    auto const with_position = world.spawn(Position{1, 2});
    auto const without_position = world.spawn();

    std::set<ecs::entity> mutable_world_entities;
    world.for_each([&](ecs::world& system_world, ecs::entity eid) {
        static_assert(std::is_same_v<decltype(system_world), ecs::world&>);
        REQUIRE(&system_world == &world);
        REQUIRE(system_world.is_spawned(eid));
        mutable_world_entities.insert(eid);

        if (system_world.has_component<Position>(eid)) {
            ++system_world.get_component<Position>(eid).x;
        }
    });
    REQUIRE(mutable_world_entities == std::set<ecs::entity>{with_position, without_position});
    REQUIRE(world.get_component<Position>(with_position) == Position{2, 2});

    std::set<ecs::entity> const_world_entities;
    world.for_each([&](ecs::world const& system_world, ecs::entity eid) {
        static_assert(std::is_same_v<decltype(system_world), ecs::world const&>);
        REQUIRE(&system_world == &world);
        REQUIRE(system_world.is_spawned(eid));
        const_world_entities.insert(eid);
    });
    REQUIRE(const_world_entities == mutable_world_entities);
}

TEST_CASE("systems support without parameters", "[world][systems][params]")
{
    ecs::world world;
    auto const position_velocity = world.spawn(Position{1, 2}, Velocity{3.0f, 4.0f});
    auto const position_only = world.spawn(Position{5, 6});

    std::set<ecs::entity> with_velocity;
    world.for_each([&](ecs::entity eid, Position const&, ecs::with<Velocity>) {
        with_velocity.insert(eid);
    });
    REQUIRE(with_velocity == std::set<ecs::entity>{position_velocity});

    std::set<ecs::entity> without_velocity;
    world.for_each([&](ecs::entity eid, Position& position, ecs::without<Velocity>) {
        without_velocity.insert(eid);
        ++position.x;
    });
    REQUIRE(without_velocity == std::set<ecs::entity>{position_only});
    REQUIRE(world.get_component<Position>(position_only) == Position{6, 6});
    REQUIRE(world.get_component<Position>(position_velocity) == Position{1, 2});
}

TEST_CASE("systems support optional pointer components", "[world][systems][params]")
{
    ecs::world world;
    auto const position_only = world.spawn(Position{1, 2});
    auto const velocity_only = world.spawn(Velocity{3.0f, 4.0f});

    world.insert_component(velocity_only, Position{5, 6});

    std::map<ecs::entity, Position*> positions;
    world.for_each([&](ecs::entity eid, Position* position) {
        static_assert(std::is_same_v<decltype(position), Position*>);
        positions.emplace(eid, position);
    });

    REQUIRE(positions.at(position_only) == &world.get_component<Position>(position_only));
    REQUIRE(positions.at(velocity_only) == &world.get_component<Position>(velocity_only));

    auto const no_components = world.spawn();
    positions.clear();
    world.for_each([&](ecs::entity eid, Position* position) {
        positions.emplace(eid, position);
    });

    REQUIRE(positions.at(position_only) != nullptr);
    REQUIRE(positions.at(velocity_only) != nullptr);
    REQUIRE(positions.at(no_components) == nullptr);

    world.insert_component(no_components, Position{7, 8});
    positions.clear();
    world.for_each([&](ecs::entity eid, Position* position) {
        positions.emplace(eid, position);
    });
    REQUIRE(positions.at(no_components) == &world.get_component<Position>(no_components));
}

TEST_CASE("components in the same archetype are stored contiguously", "[world][components][storage]")
{
    ecs::world world;

    constexpr int entity_count = 5;
    std::vector<ecs::entity> entities;
    entities.reserve(entity_count);

    for (int i = 0; i < entity_count; ++i) {
        auto const eid = world.spawn();
        world.insert_component(eid, Position{i, i * 10});
        world.insert_component(eid, Color{
            .r = static_cast<float>(i),
            .g = 0.0f,
            .b = 0.0f,
        });
        entities.push_back(eid);
    }

    std::vector<Position*> positions;
    world.for_each([&](ecs::entity, Position& position) {
        positions.push_back(&position);
    });

    REQUIRE(positions.size() == entity_count);
    std::ranges::sort(positions);
    for (size_t i = 1; i < positions.size(); ++i) {
        REQUIRE(positions[i] == positions[i - 1] + 1);
    }

    std::vector<Color*> colors;
    world.for_each([&](ecs::entity eid, Color& color) {
        REQUIRE(world.is_spawned(eid));
        REQUIRE(std::ranges::find(entities, eid) != entities.end());
        colors.push_back(&color);
    });

    REQUIRE(colors.size() == entity_count);
    std::ranges::sort(colors);
    for (size_t i = 1; i < colors.size(); ++i) {
        REQUIRE(colors[i] == colors[i - 1] + 1);
    }

    world.remove_component<Position>(entities.front());
    REQUIRE_FALSE(world.has_component<Position>(entities.front()));
    REQUIRE(world.has_component<Color>(entities.front()));
}

TEST_CASE("const worlds provide read-only component access", "[world][components][const]")
{
    ecs::world world;
    auto const eid = world.spawn();
    world.insert_component(eid, Text{"immutable"});

    ecs::world const& const_world = world;
    REQUIRE(const_world.is_spawned(eid));
    REQUIRE(const_world.has_component<Text>(eid));
    Text const& immutable_text = const_world.get_component<Text>(eid);
    static_assert(std::is_same_v<decltype(immutable_text), Text const&>);
    static_assert(std::is_same_v<
        decltype(const_world.get_component<Text>(eid)),
        Text const&
    >);
    REQUIRE(immutable_text.data == "immutable");
}
