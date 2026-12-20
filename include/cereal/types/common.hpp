/**
 * @file common.hpp
 * @brief Common type guards and C-array serialization.
 */
#pragma once

#include <type_traits>

#include "cereal/details/helpers.hpp"
#include "cereal/details/traits.hpp"
#include "cereal/macros.hpp"

namespace cereal
{
template <class Archive, class T>
inline void CEREAL_SERIALIZE_FUNCTION_NAME(Archive &, T *&)
{
    static_assert(
        traits::detail::delay_static_assert<T>::value,
        "Cereal does not support serializing raw pointers - please use a smart "
        "pointer");
}

template <class Archive, class T>
    requires std::is_array_v<T>
inline void CEREAL_SERIALIZE_FUNCTION_NAME(Archive &ar, T &array)
{
    if constexpr (std::is_arithmetic_v<std::remove_all_extents_t<T>> &&
                  traits::is_output_serializable<BinaryData<T>, Archive>::value)
    {
        ar(binary_data(array, sizeof(array)));
    }
    else {
        for (auto &item : array) {
            ar(item);
        }
    }
}
} // namespace cereal
