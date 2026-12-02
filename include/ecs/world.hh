
#ifndef ECS_WORLD_HH
#define ECS_WORLD_HH

#include "ecs/type_set.hh"
#include "ecs/entity.hh"
#include "ecs/archetype.hh"
#include "ecs/query.hh"

#include <cassert>
#include <functional>
#include <type_traits>
#include <memory>
#include <vector>
#include <unordered_map>

namespace ecs {

    template <typename Signature>
    struct component_types;

    template <typename R, typename E, typename... Cs>
    struct component_types<std::function<R(E, Cs...)>> {
        [[nodiscard]] static auto make() -> type_set {
            return type_set{idof<std::remove_cvref_t<Cs>>()...};
        }
    };

    class world {

        using archetype_map = std::unordered_map<type_set,std::unique_ptr<archetype>>;
        archetype_map archetypes_;

        std::vector<archetype*> creation_order_;

        using query_map = std::unordered_map<type_set,query>;
        query_map queries_;

        struct location {
            archetype* arch;
            size_t row;
        };
        std::vector<location> locations_;

        world(world&&) noexcept = default;
        world& operator=(world&&) = default;

    public:

        explicit world() = default;

        [[nodiscard]] auto is_spawned(entity eid) const -> bool {
            return static_cast<size_t>(eid) < locations_.size() and locations_[eid].arch != nullptr;
        }

        template <typename... Cs>
        [[nodiscard]] auto spawn(Cs&&... components) -> entity {
            static_assert(
                ecs::is_distinct_pack_v<std::remove_cvref_t<Cs>...>,
                "each component type may only appear once"
            );
            register_pool<entity>();
            (register_pool<std::remove_cvref_t<Cs>>(), ...);

            entity eid = locations_.size();
            locations_.emplace_back();

            auto root = &archetype_for(type_set{
                idof<entity>(), idof<std::remove_cvref_t<Cs>>()...
            });
            locations_[eid] = location{
                root, root->insert(eid, std::forward<Cs>(components)...)
            };
            return eid;
        }

        void despawn(entity eid) {
            assert(is_spawned(eid) && "not a spawned entity");

            auto const moved = locations_[eid].arch->erase(locations_[eid].row);
            if (moved) {
                locations_[*moved].row = locations_[eid].row;
            }
            locations_[eid] = location{};
        }

        void despawn_all() {
            *this = world{};
        }

        template <typename C>
        [[nodiscard]] auto has_component(entity eid) const -> bool {
            static_assert(std::is_same_v<C,std::remove_cvref_t<C>>);
            assert(is_spawned(eid) && "not a spawned entity");
            return locations_[eid].arch->has(idof<C>());
        }

        template <typename C>
        [[nodiscard]] auto get_component(entity eid) & -> C& {
            static_assert(std::is_same_v<C,std::remove_cvref_t<C>>);
            assert(is_spawned(eid) && "not a spawned entity");
            assert(has_component<C>(eid) && "entity does not have the component");
            return locations_[eid].arch->get<C>(locations_[eid].row);
        }

        template <typename C>
        [[nodiscard]] auto get_component(entity eid) const& -> C const& {
            static_assert(std::is_same_v<C,std::remove_cvref_t<C>>);
            assert(is_spawned(eid) && "not a spawned entity");
            assert(has_component<C>(eid) && "entity does not have the component");
            return locations_[eid].arch->get<C>(locations_[eid].row);
        }

        template <typename C>
        auto insert_component(entity eid, C&& component) -> std::remove_cvref_t<C>& {
            using component_type = std::remove_cvref_t<C>;
            return emplace_component<component_type>(eid, std::forward<C>(component));
        }

        template <typename C, typename... Args>
        auto emplace_component(entity eid, Args&&... args) -> C&
        {
            static_assert(std::is_same_v<C,std::remove_cvref_t<C>>);
            static_assert(std::is_constructible_v<C,Args...>);
            assert(is_spawned(eid) && "not a spawned entity");
            assert(not has_component<C>(eid) && "entity already has the component");

            register_pool<C>();

            auto types = locations_[eid].arch->types();
            types.insert(idof<C>());

            archetype& source = *locations_[eid].arch;
            archetype& target = archetype_for(types);

            auto const row = target.adopt(
                eid, source, locations_[eid].row, C(std::forward<Args>(args)...)
            );

            auto const moved = source.erase(locations_[eid].row);
            if (moved) {
                locations_[*moved].row = locations_[eid].row;
            }

            locations_[eid] = location{ &target, row };
            return target.get<C>(row);
        }

        template <typename C>
        void remove_component(entity eid)
        {
            static_assert(std::is_same_v<C,std::remove_cvref_t<C>>);
            assert(is_spawned(eid) && "not a spawned entity");
            assert(has_component<C>(eid) && "entity does not have the component");

            auto types = locations_[eid].arch->types();
            types.erase(idof<C>());

            archetype& source = *locations_[eid].arch;
            archetype& target = archetype_for(types);

            auto const row = target.adopt(eid, source, locations_[eid].row);

            auto const moved = source.erase(locations_[eid].row);
            if (moved) {
                locations_[*moved].row = locations_[eid].row;
            }

            locations_[eid] = location{ &target, row };
        }

        template <typename F>
        void for_each(F&& func) {
            auto types = component_types<decltype(std::function{func})>::make();
            auto& query = queries_.try_emplace(types, types).first->second;
            query.continue_scan(creation_order_);
            query.for_each(func);
        }

    private:

        [[nodiscard]] auto archetype_for(type_set const& types) & -> archetype& {
            auto& slot = archetypes_[types];
            if (not slot) {
                slot = std::make_unique<archetype>(types);
                creation_order_.push_back(slot.get());
            }
            return *slot;
        }

    };

} // namespace ecs

#endif /* ECS_WORLD_HH */
