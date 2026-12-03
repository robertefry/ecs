
#ifndef ECS_POOL_HH
#define ECS_POOL_HH

#include <cstddef>
#include <cassert>
#include <utility>
#include <vector>
#include <memory>

namespace ecs {

    struct pool {
        virtual ~pool() = default;
        virtual void swap_pop(size_t index) = 0;
        virtual void move_from(pool& source, size_t index) = 0;

    private:
        template <typename C> friend void register_pool();
        friend auto make_pool(type_id) -> std::unique_ptr<pool>;

        using pool_factory = std::function<std::unique_ptr<pool>()>;
        static inline std::unordered_map<type_id,pool_factory> s_pool_factory_map_{};
    };

    template <typename C>
    struct pool_impl final : public pool {

        static_assert(std::is_same_v<C,std::remove_cvref_t<C>>);
        std::vector<C> data;

        void swap_pop(size_t index) override {
            assert(index < data.size() && "out of range");
            if (index + 1 < data.size()) {
                data[index] = std::move(data.back());
            }
            data.pop_back();
        }

        void move_from(pool& source, size_t index) override {
            data.push_back(std::move(static_cast<pool_impl&>(source).data[index]));
        }

    };

    template <typename C> void register_pool() {
        static_assert(std::is_same_v<C,std::remove_cvref_t<C>>);
        static_assert(not std::is_pointer_v<C>, "pointer components are disallowed");
        pool::s_pool_factory_map_.try_emplace(idof<C>(),[]{
            return std::make_unique<pool_impl<C>>();
        });
    }

    [[nodiscard]] inline auto make_pool(type_id type) -> std::unique_ptr<pool> {
        assert(pool::s_pool_factory_map_.contains(type) && "unregistered pool");
        return pool::s_pool_factory_map_[type]();
    }

} // namespace ecs

#endif /* ECS_POOL_HH */
