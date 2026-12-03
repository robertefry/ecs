
#ifndef ECS_ARCHETYPE_HH
#define ECS_ARCHETYPE_HH

#include "ecs/type_id.hh"
#include "ecs/type_set.hh"
#include "ecs/entity.hh"
#include "ecs/pool.hh"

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

        type_set types_;

        using pool_map = std::flat_map<type_id,std::unique_ptr<pool>>;
        pool_map pools_;

    public:

        constexpr explicit archetype(type_set types)
            : types_{std::move(types)}
        {
            assert(types_.contains(idof<entity>()) && "entity not in the component set");

            for (type_id type : types_) {
                pools_.try_emplace(type, make_pool(type));
            }
        }

        [[nodiscard]] constexpr auto types() const -> auto const& {
            return types_;
        }

        [[nodiscard]] constexpr auto size() const -> size_t {
            return pool_of<entity>().size();
        }

        [[nodiscard]] constexpr auto has(type_id type) const -> bool {
            return types_.contains(type);
        }

        template <typename C>
        [[nodiscard]] constexpr auto has() const -> bool {
            return has(idof<C>());
        }

        template <typename C>
        [[nodiscard]] constexpr auto get(size_t index) & -> C& {
            assert(index < size() && "out of range");
            return pool_of<C>()[index];
        }

        template <typename C>
        [[nodiscard]] constexpr auto get(size_t index) const& -> C const& {
            assert(index < size() && "out of range");
            return pool_of<C>()[index];
        }

        template <typename C>
        [[nodiscard]] constexpr auto span() & -> std::span<C> {
            return pool_of<C>().span();
        }

        template <typename C>
        [[nodiscard]] constexpr auto span() const& -> std::span<C const> {
            return pool_of<C>().span();
        }

        template <typename... Cs>
        [[nodiscard]] constexpr auto insert(entity eid, Cs&&... components) -> size_t {
            assert(
                (type_set{idof<entity>(), idof<std::remove_cvref_t<Cs>>()...} == types_)
                && "components must be exactly this archetype's type set"
            );
            (pool_of<std::remove_cvref_t<Cs>>().emplace_back(std::forward<Cs>(components)), ...);
            pool_of<entity>().emplace_back(eid);
            return size()-1;
        }

        [[nodiscard]] constexpr auto erase(size_t index) -> std::optional<entity>
        {
            assert(index < size() && "out of range");

            for (auto&& [type, pool] : pools_) {
                pool->swap_pop(index);
            }

            return (index == size())
                ? std::nullopt : std::optional{ get<entity>(index) };
        }

        template <typename... Ds>
        [[nodiscard]] constexpr auto adopt(entity eid, archetype& source, size_t index, Ds&&... components) -> size_t
        {
            assert(&source != this && "cannot adopt from itself");
            assert(is_adoptable<Ds...>(source) && "cannot adopt the given components");
            assert(index < source.size() && "out of range");
            assert(source.pool_of<entity>()[index] == eid && "archetype does not hold this entity");

            (pool_of<std::remove_cvref_t<Ds>>().emplace_back(std::forward<Ds>(components)), ...);

            for (auto&& [type, pool] : pools_) if (source.has(type)) {
                pool->move_from(*source.pools_.at(type), index);
            }
            return size() - 1;
        }

    private:

        template <typename... Ds>
        [[nodiscard]] constexpr bool is_adoptable(archetype const& source) const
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
        [[nodiscard]] constexpr auto pool_of() & -> pool_impl<C>& {
            assert(has<C>() && "archetype does not store this component");
            return static_cast<pool_impl<C>&>(*pools_.at(idof<C>()));
        }

        template <typename C>
        [[nodiscard]] constexpr auto pool_of() const& -> pool_impl<C> const& {
            assert(has<C>() && "archetype does not store this component");
            return static_cast<pool_impl<C> const&>(*pools_.at(idof<C>()));
        }

    };

} // namespace ecs

#endif /* ECS_ARCHETYPE_HH */
