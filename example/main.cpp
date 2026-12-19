
#include <ecs/scheduler.hh>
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
    ecs::world world;

    // Create some entities and components.

    ecs::entity cat = world.spawn();
    world.insert_component(cat, Name{"Cat"});
    world.insert_component(cat, Position{0, 0});
    world.insert_component(cat, Velocity{1, 0});

    ecs::entity dog = world.spawn();
    world.insert_component(dog, Name{"Dog"});
    world.insert_component(dog, Position{10, 5});
    world.insert_component(dog, Velocity{-1, 1});

    ecs::entity tree = world.spawn();
    world.insert_component(tree, Name{"Tree"});
    world.insert_component(tree, Position{20, 10});

    // Create some systems.

    struct physics : ecs::system_set {};
    ecs::scheduler scheduler;

    scheduler
        .add_system([](Position& position, Velocity const& velocity) {
            position.x += velocity.x;
            position.y += velocity.y;
        })
        .in_set(physics{});

    scheduler
        .add_system([](Name const& name, Position const& position, Velocity const&) {
            std::println("  {} is at ({},{})", name.value, position.x, position.y);
        })
        .after(physics{});

    // Build and run the simulation.

    auto const schedule = scheduler.build();

    for (int step = 1; step <= 3; ++step) {
        std::println("Step {}", step);
        schedule.run(world);
    }

    std::println("The tree is stationary");
    world.for_each([=](ecs::entity eid, Name const& name, Position const& position) {
        if (eid == tree) {
            std::println("  {} stayed at ({},{})", name.value, position.x, position.y);
        }
    });

}
