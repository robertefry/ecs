
#include <ecs/world.hh>

#include <print>
#include <string>

struct Name {
    std::string value;
};

struct Position {
    int x;
    int y;
};

struct Velocity {
    int x;
    int y;
};

int main()
{
    // Create the ECS world.
    ecs::world world;

    // Create some entities.
    ecs::entity_t cat = world.spawn();
    ecs::entity_t dog = world.spawn();
    ecs::entity_t tree = world.spawn();

    // Add some components to our entities.
    world.add_component<Name>(cat, Name{"Cat"});
    world.add_component<Name>(dog, Name{"Dog"});
    world.add_component<Name>(tree, Name{"Tree"});

    world.add_component<Position>(cat, Position{0, 0});
    world.add_component<Velocity>(cat, Velocity{1, 0});

    world.add_component<Position>(dog, Position{10, 5});
    world.add_component<Velocity>(dog, Velocity{-1, 1});

    world.add_component<Position>(tree, Position{20, 10});

    // Now lets run some systems.
    std::println("Moving things:");

    for (int step = 1; step <= 3; ++step) {
        std::println("Step {}", step);

        world.for_each([](ecs::entity_t, Name const& name, Position& position, Velocity const& velocity) {
            position.x += velocity.x;
            position.y += velocity.y;
            std::println("  {} is at ({},{})", name.value, position.x, position.y);
        });
    }

    std::println("The tree is stationary");
    world.for_each([](ecs::entity_t, Name const& name, Position const& position) {
        if (name.value == "Tree") {
            std::println("  {} stayed at ({},{})", name.value, position.x, position.y);
        }
    });
}
