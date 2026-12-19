
#ifndef ECS_SYSTEM_SET_HH
#define ECS_SYSTEM_SET_HH

#include "ecs/type_id.hh"
#include "ecs/hash.hh"

#include <cstddef>
#include <utility>
#include <concepts>
#include <functional>
#include <type_traits>
#include <memory>

namespace ecs {

    struct system_set {
        template <std::same_as<system_set> Self>
        [[nodiscard]] friend bool operator==(Self const&, Self const&) { return true; }
    };

    template <typename T>
    concept is_system_set = std::derived_from<T, system_set> and not std::same_as<T, system_set>;

    class system_set_id {
        friend std::hash<system_set_id>;

        struct system_set_base {
            virtual ~system_set_base() = default;
            [[nodiscard]] virtual bool equals(system_set_base const&) const = 0;
            [[nodiscard]] virtual auto hash() const -> size_t = 0;
        };

        template <typename T>
        struct system_set_impl : system_set_base {

            T value;

            explicit system_set_impl(T value)
                : value(std::move(value))
            {}

            [[nodiscard]] bool equals(system_set_base const& other) const final {
                if constexpr (std::is_empty_v<T>) {
                    return true;
                } else {
                    // NB: Safe because we check other is of the same type before calling.
                    return value == static_cast<system_set_impl const&>(other).value;
                }
            }

            [[nodiscard]] auto hash() const -> size_t final {
                if constexpr (std::is_empty_v<T>) {
                    return 0;
                } else {
                    return std::hash<T>{}(value);
                }
            }

        };

        type_id type_;
        std::shared_ptr<system_set_base const> value_;

    public:

        template <typename T>
            requires ecs::is_system_set<std::remove_cvref_t<T>>
        explicit system_set_id(T&& t)
            : type_{idof<std::remove_cvref_t<T>>()}
            , value_{std::make_shared<system_set_impl<std::remove_cvref_t<T>>>(std::forward<T>(t))}
        {}

        [[nodiscard]] friend bool operator==(system_set_id const& a, system_set_id const& b) {
            return a.type_ == b.type_ and a.value_->equals(*b.value_);
        }

    };

} // namespace ecs

template <>
struct std::hash<ecs::system_set_id> {
    [[nodiscard]] auto operator()(ecs::system_set_id const& id) const noexcept -> size_t {
        return ecs::hasher{}.combine(id.type_).combine(id.value_->hash()).value();
    }
};

#endif /* ECS_SYSTEM_SET_HH */
