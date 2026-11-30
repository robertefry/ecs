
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
    };

    template <typename C>
    struct pool_impl final : public pool {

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

    template <typename C>
    [[nodiscard]] auto make_pool() -> std::unique_ptr<pool> {
        return std::make_unique<pool_impl<C>>();
    }

} // namespace ecs

#endif /* ECS_POOL_HH */
