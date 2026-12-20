/**
 * @file access.hpp
 * @brief Access control and construction helpers for serialization.
 */
#pragma once

#include <cstdint>
#include <memory>
#include <type_traits>
#include <utility>

#include "cereal/macros.hpp"

namespace cereal
{
class access
{
public:
    template <class Archive, class T>
    static auto member_serialize(Archive &ar, T &t)
        -> decltype(t.CEREAL_SERIALIZE_FUNCTION_NAME(ar))
    {
        return t.CEREAL_SERIALIZE_FUNCTION_NAME(ar);
    }

    template <class Archive, class T>
    static auto member_serialize(Archive &ar, T &t, std::uint32_t version)
        -> decltype(t.CEREAL_SERIALIZE_FUNCTION_NAME(ar, version))
    {
        return t.CEREAL_SERIALIZE_FUNCTION_NAME(ar, version);
    }

    template <class Archive, class T>
    static auto member_save(Archive &ar, T const &t)
        -> decltype(t.CEREAL_SAVE_FUNCTION_NAME(ar))
    {
        return t.CEREAL_SAVE_FUNCTION_NAME(ar);
    }

    template <class Archive, class T>
    static auto member_save(Archive &ar, T const &t, std::uint32_t version)
        -> decltype(t.CEREAL_SAVE_FUNCTION_NAME(ar, version))
    {
        return t.CEREAL_SAVE_FUNCTION_NAME(ar, version);
    }

    template <class Archive, class T>
    static auto member_load(Archive &ar, T &t)
        -> decltype(t.CEREAL_LOAD_FUNCTION_NAME(ar))
    {
        return t.CEREAL_LOAD_FUNCTION_NAME(ar);
    }

    template <class Archive, class T>
    static auto member_load(Archive &ar, T &t, std::uint32_t version)
        -> decltype(t.CEREAL_LOAD_FUNCTION_NAME(ar, version))
    {
        return t.CEREAL_LOAD_FUNCTION_NAME(ar, version);
    }

    template <class Archive, class T>
    static auto member_save_minimal(Archive const &ar, T const &t)
        -> decltype(t.CEREAL_SAVE_MINIMAL_FUNCTION_NAME(ar))
    {
        return t.CEREAL_SAVE_MINIMAL_FUNCTION_NAME(ar);
    }

    template <class Archive, class T>
    static auto member_save_minimal(Archive const &ar, T const &t,
                                    std::uint32_t version)
        -> decltype(t.CEREAL_SAVE_MINIMAL_FUNCTION_NAME(ar, version))
    {
        return t.CEREAL_SAVE_MINIMAL_FUNCTION_NAME(ar, version);
    }

    template <class Archive, class T, class U>
    static auto member_load_minimal(Archive const &ar, T &t, U &&u)
        -> decltype(t.CEREAL_LOAD_MINIMAL_FUNCTION_NAME(ar,
                                                         std::forward<U>(u)))
    {
        return t.CEREAL_LOAD_MINIMAL_FUNCTION_NAME(ar, std::forward<U>(u));
    }

    template <class Archive, class T, class U>
    static auto member_load_minimal(Archive const &ar, T &t, U &&u,
                                    std::uint32_t version)
        -> decltype(t.CEREAL_LOAD_MINIMAL_FUNCTION_NAME(ar, std::forward<U>(u),
                                                         version))
    {
        return t.CEREAL_LOAD_MINIMAL_FUNCTION_NAME(ar, std::forward<U>(u),
                                                   version);
    }

    template <class T>
    static auto construct() -> decltype(new T())
    {
        return new T();
    }

    template <class T>
    static std::shared_ptr<T> make_shared()
    {
        if constexpr (std::is_default_constructible_v<T>) {
            return std::make_shared<T>();
        }
        else {
            return std::shared_ptr<T>(new T());
        }
    }

    template <class T, class D = std::default_delete<T>>
    static std::unique_ptr<T, D> make_unique()
    {
        return std::unique_ptr<T, D>(new T());
    }
};
} // namespace cereal
