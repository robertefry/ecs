
#ifndef ECS_WORLD_HH
#define ECS_WORLD_HH

#include "ecs/type_set.hh"
#include "ecs/entity.hh"
#include "ecs/archetype.hh"
#include "ecs/query.hh"
#include "ecs/query_spec.hh"

#include <cstddef>
#include <cassert>
#include <utility>
#include <type_traits>
#include <functional>
#include <memory>
#include <vector>
#include <unordered_map>

namespace ecs {

    class world {
        friend class schedule;

        using archetype_map = std::unordered_map<type_set,std::unique_ptr<archetype>>;
        archetype_map archetypes_;

        std::vector<archetype*> creation_order_;

        struct resource_box_base {
            virtual ~resource_box_base() = default;
        };
        template <typename R> struct resource_box final : resource_box_base {
            R resource;
            template <typename... Args> explicit resource_box(Args&&... args)
                : resource{std::forward<Args>(args)...}
            {}
        };

        using resource_map = std::unordered_map<type_id, std::unique_ptr<resource_box_base>>;
        resource_map resources_;

        using query_map = std::unordered_map<query_spec,query>;
        query_map queries_;

        struct location {
            archetype* arch;
            size_t row;
        };
        std::vector<location> locations_;

    public:

        world(world&&) noexcept = default;
        world& operator=(world&&) noexcept = default;

        explicit world() = default;

        [[nodiscard]] auto is_spawned(entity eid) const -> bool {
            return static_cast<size_t>(eid) < locations_.size() and locations_[eid].arch != nullptr;
        }

        template <typename... Cs>
        auto spawn(Cs&&... components) -> entity {
            static_assert(
                ecs::is_distinct_type_set(idof<std::remove_cvref_t<Cs>>()...),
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
            locations_[eid] = {};
        }

        void despawn_all() {
            for (auto& location : locations_) {
                location = {};
            }
            archetypes_.clear();
            creation_order_.clear();
            queries_.clear();
        }

        void reset() {
            *this = world{};
        }

        template <typename C>
        [[nodiscard]] auto has_component(entity eid) const -> bool {
            assert(is_spawned(eid) && "not a spawned entity");
            return locations_[eid].arch->has<C>();
        }

        template <typename C>
        [[nodiscard]] auto get_component(entity eid) & -> C& {
            assert(is_spawned(eid) && "not a spawned entity");
            assert(has_component<C>(eid) && "entity does not have the component");
            return locations_[eid].arch->get<C>(locations_[eid].row);
        }

        template <typename C>
        [[nodiscard]] auto get_component(entity eid) const& -> C const& {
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

        template <typename R>
        [[nodiscard]] auto has_resource() const -> bool {
            return resources_.contains(idof<R>());
        }

        template <typename R>
        [[nodiscard]] auto get_resource() & -> R& {
            assert(has_resource<R>() && "resource not registered");
            return static_cast<resource_box<R>&>(*resources_.at(idof<R>())).resource;
        }

        template <typename R>
        [[nodiscard]] auto get_resource() const& -> R const& {
            assert(has_resource<R>() && "resource not registered");
            return static_cast<resource_box<R> const&>(*resources_.at(idof<R>())).resource;
        }

        template <typename R>
        auto insert_resource(R&& resource) -> std::remove_cvref_t<R>& {
            return emplace_resource<std::remove_cvref_t<R>>(std::forward<R>(resource));
        }

        template <typename R, typename... Args>
        auto emplace_resource(Args&&... args) -> R& {
            static_assert(std::is_same_v<R,std::remove_cvref_t<R>>);
            assert(not has_resource<R>() && "resource already registered");
            auto box = std::make_unique<resource_box<R>>(std::forward<Args>(args)...);
            auto [it,_] = resources_.emplace(idof<R>(), std::move(box));
            return static_cast<resource_box<R>&>(*it->second).resource;
        }

        template <typename R>
        void remove_resource() {
            assert(has_resource<R>() && "resource not registered");
            resources_.erase(idof<R>());
        }

        template <typename F>
        void for_each(F&& func) {
            auto spec = query_spec_of(std::type_identity<decltype(std::function{func})>{});
            query_for(spec).for_each(*this, func);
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

        [[nodiscard]] auto query_for(query_spec const& spec) & -> query& {
            auto& query = queries_.try_emplace(spec,spec).first->second;
            query.continue_scan(creation_order_);
            return query;
        }

    };

} // namespace ecs

#endif /* ECS_WORLD_HH */
