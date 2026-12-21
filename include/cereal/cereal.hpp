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

#define CEREAL_CLASS_VERSION_IMPL(TYPE, VERSION_NUMBER, LINE)                  \
    namespace cereal::detail                                                   \
    {                                                                          \
    template <>                                                                \
    struct Version<TYPE>                                                       \
    {                                                                          \
        static std::uint32_t registerVersion()                                 \
        {                                                                      \
            std::uint32_t const v = static_cast<std::uint32_t>(VERSION_NUMBER);\
            registerClassVersion(typeid(TYPE), v);                             \
            return v;                                                          \
        }                                                                      \
        static inline const std::uint32_t version = registerVersion();         \
    };                                                                         \
    }                                                                          \
    namespace                                                                  \
    {                                                                          \
    [[maybe_unused]] const std::uint32_t cereal_class_version_init_##LINE =    \
        ::cereal::detail::Version<TYPE>::version;                              \
    }

#define CEREAL_CLASS_VERSION_EXPAND(TYPE, VERSION_NUMBER, LINE)                \
    CEREAL_CLASS_VERSION_IMPL(TYPE, VERSION_NUMBER, LINE)

#define CEREAL_CLASS_VERSION(TYPE, VERSION_NUMBER)                             \
    CEREAL_CLASS_VERSION_EXPAND(TYPE, VERSION_NUMBER, __COUNTER__)
