/**
 * @file helpers.hpp
 * @brief Internal helpers, NVP/BinaryData/SizeTag wrappers, and version API.
 */
#pragma once

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <typeindex>
#include <utility>

#include "cereal/export.hpp"
#include "cereal/macros.hpp"

namespace cereal
{
struct Exception : public std::runtime_error
{
    explicit Exception(std::string const &what_) : std::runtime_error(what_) {}
    explicit Exception(char const *what_) : std::runtime_error(what_) {}
};

using size_type = CEREAL_SIZE_TYPE;

namespace detail
{
struct NameValuePairCore
{
};

inline constexpr std::uint32_t msb_32bit = 0x80000000u;
inline constexpr std::uint32_t msb2_32bit = 0x40000000u;

CEREAL_EXPORT void registerClassVersion(std::type_index type,
                                        std::uint32_t version);

CEREAL_EXPORT std::uint32_t lookupClassVersion(std::type_index type,
                                               std::uint32_t defaultVersion);

template <class T>
struct Version
{
    static inline constexpr std::uint32_t version = 0;
};
} // namespace detail

template <class T>
class NameValuePair : detail::NameValuePairCore
{
private:
    using BaseT = std::remove_reference_t<T>;
    using Type = std::conditional_t<
        std::is_array_v<BaseT>, std::remove_cv_t<T>,
        std::conditional_t<std::is_lvalue_reference_v<T>, T, std::decay_t<T>>>;

    static_assert(!std::is_base_of_v<detail::NameValuePairCore, BaseT>,
                  "Cannot pair a name to a NameValuePair");

    NameValuePair &operator=(NameValuePair const &) = delete;

public:
    NameValuePair(std::string_view n, T &&v)
        : name(n), value(std::forward<T>(v))
    {
    }

    NameValuePair(char const *n, T &&v)
        : name(n ? std::string_view(n) : std::string_view{}),
          value(std::forward<T>(v))
    {
    }

    NameValuePair(std::string const &n, T &&v)
        : name(n), value(std::forward<T>(v))
    {
    }

    std::string_view name;
    Type value;
};

template <class T>
inline NameValuePair<T> make_nvp(std::string_view name, T &&value)
{
    return {name, std::forward<T>(value)};
}

template <class T>
inline NameValuePair<T> make_nvp(std::string const &name, T &&value)
{
    return {std::string_view(name), std::forward<T>(value)};
}

template <class T>
inline NameValuePair<T> make_nvp(char const *name, T &&value)
{
    return {name, std::forward<T>(value)};
}

template <class Archive, class T>
inline NameValuePair<T> make_nvp(std::string_view name, T &&value)
{
    return {name, std::forward<T>(value)};
}

template <class Archive, class T>
inline NameValuePair<T> make_nvp(std::string const &name, T &&value)
{
    return {std::string_view(name), std::forward<T>(value)};
}

template <class Archive, class T>
inline NameValuePair<T> make_nvp(char const *name, T &&value)
{
    return {name, std::forward<T>(value)};
}

#define CEREAL_NVP(T) ::cereal::make_nvp(#T, T)
#define CEREAL_NVP_(name, value) ::cereal::make_nvp(name, value)

template <class T>
struct BinaryData
{
    using PT = std::conditional_t<
        std::is_const_v<std::remove_pointer_t<std::remove_reference_t<T>>>,
        void const *, void *>;

    BinaryData(T &&d, std::uint64_t s) : data(std::forward<T>(d)), size(s) {}

    PT data;
    std::uint64_t size;
};

template <class T>
inline BinaryData<T> binary_data(T &&data, std::size_t size)
{
    return {std::forward<T>(data), static_cast<std::uint64_t>(size)};
}

template <class T>
class SizeTag
{
private:
    using Type =
        std::conditional_t<std::is_lvalue_reference_v<T>, T, std::decay_t<T>>;

    SizeTag &operator=(SizeTag const &) = delete;

public:
    explicit SizeTag(T &&sz) : size(std::forward<T>(sz)) {}

    Type size;
};

template <class T>
inline SizeTag<T> make_size_tag(T &&sz)
{
    return SizeTag<T>(std::forward<T>(sz));
}

template <class Key, class Value>
struct MapItem
{
    using KeyType = std::conditional_t<std::is_lvalue_reference_v<Key>, Key,
                                       std::decay_t<Key>>;
    using ValueType = std::conditional_t<std::is_lvalue_reference_v<Value>,
                                         Value, std::decay_t<Value>>;

    MapItem(Key &&key_, Value &&value_)
        : key(std::forward<Key>(key_)), value(std::forward<Value>(value_))
    {
    }

    MapItem &operator=(MapItem const &) = delete;

    KeyType key;
    ValueType value;

    template <class Archive>
    void CEREAL_SERIALIZE_FUNCTION_NAME(Archive &archive)
    {
        archive(make_nvp("key", key), make_nvp("value", value));
    }
};

template <class KeyType, class ValueType>
inline MapItem<KeyType, ValueType> make_map_item(KeyType &&key,
                                                 ValueType &&value)
{
    return {std::forward<KeyType>(key), std::forward<ValueType>(value)};
}
} // namespace cereal
