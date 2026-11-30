
#include <ecs/world.hh>

#include <iostream>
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

int main() {
    ecs::world world;

    ecs::entity_t cat = world.spawn();
    ecs::entity_t dog = world.spawn();
    ecs::entity_t tree = world.spawn();

    world.add_component<Name>(cat, Name{"Cat"});
    world.add_component<Name>(dog, Name{"Dog"});
    world.add_component<Name>(tree, Name{"Tree"});

    world.add_component<Position>(cat, Position{0, 0});
    world.add_component<Velocity>(cat, Velocity{1, 0});

    world.add_component<Position>(dog, Position{10, 5});
    world.add_component<Velocity>(dog, Velocity{-1, 1});

    world.add_component<Position>(tree, Position{20, 10});

    std::cout << "Moving things:\n";

    for (int step = 1; step <= 3; ++step) {
        std::cout << "Step " << step << ":\n";

        world.for_each([](ecs::entity_t, Name const& name, Position& position, Velocity const& velocity) {
            position.x += velocity.x;
            position.y += velocity.y;
            std::cout << "  " << name.value << " is at "
                      << position.x << ", " << position.y << '\n';
        });
    }

    std::cout << "\nThe tree is stationary:\n";
    world.for_each([](ecs::entity_t, Name const& name, Position const& position) {
        if (name.value == "Tree") {
            std::cout << "  " << name.value << " stayed at "
                      << position.x << ", " << position.y << '\n';
        }
    });
}
