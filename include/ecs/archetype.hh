
#ifndef ECS_ARCHETYPE_HH
#define ECS_ARCHETYPE_HH

#include "ecs/type_id.hh"
#include "ecs/type_set.hh"
#include "ecs/entity.hh"
#include "ecs/pool.hh"
#include "ecs/factory.hh"

#include <cstddef>
#include <cassert>
#include <utility>
#include <type_traits>
#include <memory>
#include <optional>
#include <span>
#include <vector>
#include <flat_map>

namespace ecs {

    class archetype {

        type_set              types_;
        std::vector<entity_t> entities_;

        using pool_map = std::flat_map<type_id,std::unique_ptr<pool>>;
        pool_map pools_;

    public:

        explicit archetype(type_set types)
            : types_{std::move(types)}
        {
            for (type_id type : types_) {
                assert(factories().contains(type) && "unregistered component");
                pools_.try_emplace(type, factories()[type]());
            }
        }

        [[nodiscard]] auto types() const -> auto const& {
            return types_;
        }

        [[nodiscard]] auto size() const -> size_t {
            return entities_.size();
        }

        [[nodiscard]] auto entity_at(size_t index) const -> entity_t {
            assert(index < size() && "out of range");
            return entities_[index];
        }

        [[nodiscard]] auto has(type_id type) const -> bool {
            return types_.contains(type);
        }

        template <typename C>
        [[nodiscard]] auto has() const -> bool {
            return has(idof<C>());
        }

        template <typename C>
        [[nodiscard]] auto get(size_t index) & -> C& {
            assert(index < size() && "out of range");
            return pool_of<C>().data[index];
        }

        template <typename C>
        [[nodiscard]] auto get(size_t index) const& -> C const& {
            assert(index < size() && "out of range");
            return pool_of<C>().data[index];
        }

        template <typename C>
        [[nodiscard]] auto span() & -> std::span<C> {
            return pool_of<C>().data;
        }

        template <typename C>
        [[nodiscard]] auto span() const& -> std::span<C const> {
            return pool_of<C>().data;
        }

        template <typename... Cs>
        [[nodiscard]] auto insert(entity_t entity, Cs&&... components) -> size_t {
            assert(
                (type_set{idof<std::remove_cvref_t<Cs>>()...} == types_)
                && "components must be exactly this archetype's type set"
            );
            entities_.push_back(entity);
            (pool_of<std::remove_cvref_t<Cs>>().data.push_back(std::forward<Cs>(components)), ...);
            return entities_.size() - 1;
        }

        auto erase(size_t index) -> std::optional<entity_t>
        {
            // NB: Returns the entity which was moved to this index.
            assert(index < size() && "out of range");

            for (auto&& [type, pool] : pools_) {
                pool->swap_pop(index);
            }

            std::optional<entity_t> moved;

            if (index + 1 < entities_.size()) {
                entities_[index] = entities_.back();
                moved = entities_[index];
            }
            entities_.pop_back();

            return moved;
        }

        template <typename... Ds>
        [[nodiscard]] auto adopt(entity_t entity, archetype& source, size_t index, Ds&&... components) -> size_t
        {
            assert(&source != this && "cannot adopt from itself");
            assert(is_adoptable<Ds...>(source) && "cannot adopt the given components");
            assert(source.entity_at(index) == entity && "archetype does not hold this entity");

            entities_.push_back(entity);
            (pool_of<std::remove_cvref_t<Ds>>().data.push_back(std::forward<Ds>(components)), ...);

            for (auto&& [type, pool] : pools_) if (source.has(type)) {
                pool->move_from(*source.pools_.at(type), index);
            }
            return entities_.size() - 1;
        }

    private:

        template <typename... Ds>
        [[nodiscard]] bool is_adoptable(archetype const& source) const
        {
            auto const given = type_set{idof<std::remove_cvref_t<Ds>>()...};
            if (given.size() != sizeof...(Ds)) { return false; }

            for (type_id type : given) {
                if (not types_.contains(type)) { return false; }
            }
            for (type_id type : types_) {
                if (source.has(type) == given.contains(type)) { return false; }
            }
            return true;
        }

        template <typename C>
        [[nodiscard]] auto pool_of() & -> pool_impl<C>& {
            assert(has(idof<C>()) && "archetype does not store this component");
            return static_cast<pool_impl<C>&>(*pools_.at(idof<C>()));
        }

        template <typename C>
        [[nodiscard]] auto pool_of() const& -> pool_impl<C> const& {
            assert(has(idof<C>()) && "archetype does not store this component");
            return static_cast<pool_impl<C> const&>(*pools_.at(idof<C>()));
        }

    };

} // namespace ecs

#endif /* ECS_ARCHETYPE_HH */
