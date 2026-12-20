/**
 * @file cereal.hpp
 * @brief Core header for C++23 CBOR-only cereal.
 */
#pragma once

#include <concepts>
#include <cstdint>
#include <typeinfo>

#include "cereal/access.hpp"
#include "cereal/details/helpers.hpp"
#include "cereal/details/traits.hpp"
#include "cereal/fwd.hpp"
#include "cereal/macros.hpp"
#include "cereal/specialize.hpp"
#include "cereal/types/base_class.hpp"
#include "cereal/types/common.hpp"

#define CEREAL_CLASS_VERSION(TYPE, VERSION_NUMBER)                             \
    namespace cereal                                                           \
    {                                                                          \
    namespace detail                                                           \
    {                                                                          \
    template <>                                                                \
    struct Version<TYPE>                                                       \
    {                                                                          \
        static std::uint32_t registerVersion()                                 \
        {                                                                      \
            const std::uint32_t v = static_cast<std::uint32_t>(VERSION_NUMBER);\
            registerClassVersion(typeid(TYPE), v);                             \
            return v;                                                          \
        }                                                                      \
        static inline const std::uint32_t version = registerVersion();         \
    };                                                                         \
    }                                                                          \
    }

namespace cereal
{
template <typename Archive>
concept CanCheckName = requires(Archive const &ar) {
    { ar.hasName("dummy") } -> std::convertible_to<bool>;
};
} // namespace cereal
