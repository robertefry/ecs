
#ifndef ECS_POOL_HH
#define ECS_POOL_HH

#include "ecs/type_id.hh"

#include <cstddef>
#include <cassert>
#include <utility>
#include <type_traits>
#include <functional>
#include <span>
#include <vector>
#include <unordered_map>
#include <memory>

namespace ecs {

    struct pool {
        virtual ~pool() = default;
        virtual constexpr void swap_pop(size_t index) = 0;
        virtual constexpr void move_from(pool& source, size_t index) = 0;

    private:
        template <typename C> friend constexpr void register_pool();
        friend constexpr auto make_pool(type_id) -> std::unique_ptr<pool>;

        using pool_factory = std::function<std::unique_ptr<pool>()>;
        static inline std::unordered_map<type_id,pool_factory> s_pool_factory_map_{};
    };

    template <typename C>
    class pool_impl final : public pool {

        static_assert(std::is_same_v<C,std::remove_cvref_t<C>>);
        static_assert(not std::is_pointer_v<C>, "pointers are reserved for optional access");

        std::vector<C> data;

    public:

        [[nodiscard]] constexpr auto size() const noexcept -> size_t {
            return data.size();
        }

        [[nodiscard]] constexpr auto span() noexcept -> std::span<C> {
            return std::span{data};
        }
        [[nodiscard]] constexpr auto span() const noexcept -> std::span<C const> {
            return std::span{data};
        }

        [[nodiscard]] constexpr auto operator[](size_t index) noexcept -> C& {
            assert(index < data.size() && "out of range");
            return data[index];
        }
        [[nodiscard]] constexpr auto operator[](size_t index) const noexcept -> C const& {
            assert(index < data.size() && "out of range");
            return data[index];
        }

        template <typename... Args>
        constexpr auto emplace_back(Args&&... args) & -> C& {
            return data.emplace_back(std::forward<Args>(args)...);
        }

        constexpr void swap_pop(size_t index) override {
            assert(index < data.size() && "out of range");
            if (index + 1 < data.size()) {
                data[index] = std::move(data.back());
            }
            data.pop_back();
        }

        constexpr void move_from(pool& source, size_t index) override {
            data.push_back(std::move(static_cast<pool_impl&>(source).data[index]));
        }

    };

    template <typename C> constexpr void register_pool() {
        pool::s_pool_factory_map_.try_emplace(idof<C>(),[]{
            return std::make_unique<pool_impl<C>>();
        });
    }

    [[nodiscard]] constexpr inline auto make_pool(type_id type) -> std::unique_ptr<pool> {
        assert(pool::s_pool_factory_map_.contains(type) && "unregistered pool");
        return pool::s_pool_factory_map_[type]();
    }

} // namespace ecs

#endif /* ECS_POOL_HH */
