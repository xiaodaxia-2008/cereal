/**
 * @file specialize.hpp
 * @brief Serialization disambiguation helpers.
 */
#pragma once

#include <type_traits>

namespace cereal
{
class access;

enum class specialization
{
    member_serialize,
    member_load_save,
    member_load_save_minimal,
    non_member_serialize,
    non_member_load_save,
    non_member_load_save_minimal
};

template <class Archive, class T, specialization S>
struct specialize : public std::false_type
{
};

#define CEREAL_SPECIALIZE_FOR_ALL_ARCHIVES(Type, Specialization)               \
    namespace cereal                                                           \
    {                                                                          \
    template <class Archive>                                                   \
    struct specialize<Archive, Type, Specialization>                           \
    {                                                                          \
    };                                                                         \
    }

#define CEREAL_SPECIALIZE_FOR_ARCHIVE(Archive, Type, Specialization)           \
    namespace cereal                                                           \
    {                                                                          \
    template <>                                                                \
    struct specialize<Archive, Type, Specialization>                           \
    {                                                                          \
    };                                                                         \
    }
} // namespace cereal
