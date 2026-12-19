#include <ecs/type_id.hh>

#include <catch2/catch_all.hpp>
#include <cstddef>
#include <type_traits>
#include <set>
#include <unordered_set>

namespace {

    struct Type1 {};
    struct Type2 {};

} // namespace

TEST_CASE("type ids are a copyable and movable value type", "[type_id]")
{
    static_assert(std::is_copy_constructible_v<ecs::type_id>);
    static_assert(std::is_copy_assignable_v<ecs::type_id>);
    static_assert(std::is_move_constructible_v<ecs::type_id>);
    static_assert(std::is_move_assignable_v<ecs::type_id>);
    static_assert(not std::is_default_constructible_v<ecs::type_id>);
}

TEST_CASE("idof identifies types uniquely and consistently", "[type_id]")
{
    static_assert(ecs::idof<Type1>() == ecs::idof<Type1>());
    static_assert(ecs::idof<Type1>() != ecs::idof<Type2>());
}

TEST_CASE("type ids are stable", "[type_id]")
{
    constexpr ecs::type_id type_1 = ecs::idof<Type1>();
    constexpr ecs::type_id type_1_copy = type_1;

    static_assert(type_1 == type_1_copy);
    static_assert((type_1 <=> type_1_copy) == std::strong_ordering::equal);
}

TEST_CASE("type ids are ordered and hashable", "[type_id]")
{
    constexpr ecs::type_id type_1 = ecs::idof<Type1>();
    constexpr ecs::type_id type_2 = ecs::idof<Type2>();
    constexpr ecs::type_id type_i = ecs::idof<int>();
    constexpr ecs::type_id type_v = ecs::idof<void>();

    std::set<ecs::type_id> ordered {type_1, type_2, type_i, type_v};
    REQUIRE(ordered.size() == 4);
    REQUIRE(ordered.contains(type_1));
    REQUIRE(ordered.contains(type_2));
    REQUIRE(ordered.contains(type_i));
    REQUIRE(ordered.contains(type_v));

    std::unordered_set<ecs::type_id> unordered {type_1, type_2, type_i, type_v};
    REQUIRE(unordered.size() == 4);
    REQUIRE(unordered.contains(type_1));
    REQUIRE(unordered.contains(type_2));
    REQUIRE(unordered.contains(type_i));
    REQUIRE(unordered.contains(type_v));
}

TEST_CASE("type id hashing is stable for equal ids", "[type_id]")
{
    constexpr ecs::type_id type_1 = ecs::idof<Type1>();
    constexpr ecs::type_id type_1_copy = type_1;

    REQUIRE(
        std::hash<ecs::type_id>{}(type_1) == std::hash<ecs::type_id>{}(type_1_copy)
    );
    REQUIRE(
        std::hash<ecs::type_id>{}(ecs::idof<Type1>()) == std::hash<ecs::type_id>{}(type_1)
    );
}
