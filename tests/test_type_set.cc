#include <ecs/type_set.hh>

#include <catch2/catch_all.hpp>
#include <algorithm>
#include <type_traits>
#include <utility>

namespace {

    struct Type1 {};
    struct Type2 {};
    struct Type3 {};

} // namespace

TEST_CASE("is_distinct_type_set accepts distinct type ids", "[type_set]")
{
    static_assert(ecs::is_distinct_type_set());
    static_assert(ecs::is_distinct_type_set(ecs::idof<Type1>()));
    static_assert(ecs::is_distinct_type_set(
        ecs::idof<Type1>(),
        ecs::idof<Type2>(),
        ecs::idof<Type3>()
    ));

    static_assert(not ecs::is_distinct_type_set(
        ecs::idof<Type1>(),
        ecs::idof<Type1>()
    ));
    static_assert(not ecs::is_distinct_type_set(
        ecs::idof<Type1>(),
        ecs::idof<Type2>(),
        ecs::idof<Type1>()
    ));
}

TEST_CASE("type_set is an ordered set of type ids", "[type_set]")
{
    constexpr ecs::type_id type_1 = ecs::idof<Type1>();
    constexpr ecs::type_id type_2 = ecs::idof<Type2>();
    constexpr ecs::type_id type_3 = ecs::idof<Type3>();

    ecs::type_set types {type_2, type_1, type_3};

    REQUIRE(types.size() == 3);
    REQUIRE(types.contains(type_1));
    REQUIRE(types.contains(type_2));
    REQUIRE(types.contains(type_3));
    REQUIRE(std::is_sorted(types.begin(), types.end()));

    ecs::type_set duplicates {type_1, type_2, type_1};
    REQUIRE(duplicates.size() == 2);
}

TEST_CASE("type_set supports copy and move operations", "[type_set]")
{
    ecs::type_set types {ecs::idof<Type1>(), ecs::idof<Type2>()};
    ecs::type_set copied = types;
    ecs::type_set moved = std::move(copied);

    REQUIRE(types == moved);
    REQUIRE(moved.size() == 2);
    REQUIRE(moved.contains(ecs::idof<Type1>()));
    REQUIRE(moved.contains(ecs::idof<Type2>()));
}

TEST_CASE("type set hashing is stable for equal sets", "[type_set]")
{
    ecs::type_set types_1 {ecs::idof<Type1>(), ecs::idof<Type2>()};
    ecs::type_set types_2 {ecs::idof<Type2>(), ecs::idof<Type1>()};
    ecs::type_set types_copy = types_1;

    REQUIRE(types_1 == types_2);
    REQUIRE(
        std::hash<ecs::type_set>{}(types_1) == std::hash<ecs::type_set>{}(types_2)
    );
    REQUIRE(
        std::hash<ecs::type_set>{}(types_1) == std::hash<ecs::type_set>{}(types_copy)
    );
}

