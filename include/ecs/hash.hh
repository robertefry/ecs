
#ifndef ECS_HASH_HH
#define ECS_HASH_HH

#include <cstddef>
#include <cstdint>
#include <climits>
#include <functional>

namespace ecs {

    class hasher {

        template <size_t N> struct hash_spec;

        template <> struct hash_spec<64> {
            static constexpr uint64_t gamma      = 0x9e3779b97f4a7c15;
            static constexpr uint64_t multiplier = 0xbf58476d1ce4e5b9;
            static constexpr uint8_t  shift      = 31;
        };

        template <> struct hash_spec<32> {
            static constexpr uint32_t gamma      = 0x9e3779b9;
            static constexpr uint32_t multiplier = 0x85ebca6b;
            static constexpr uint8_t  shift      = 16;
        };

        using spec = hash_spec<CHAR_BIT*sizeof(size_t)>;

        size_t seed = 0;

    public:

        template <typename T>
        constexpr auto combine(T const& data) noexcept -> hasher& {
            auto value = std::hash<T>{}(data);
            seed ^= value + spec::gamma;
            seed *= spec::multiplier;
            seed ^= seed >> spec::shift;
            return *this;
        }

        [[nodiscard]] constexpr auto value() const noexcept -> size_t { return seed; }

    };

} // namespace ecs

#endif /* ECS_HASH_HH */
