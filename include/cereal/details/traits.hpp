/**
 * @file traits.hpp
 * @brief C++23 concept-based serialization traits.
 */
#pragma once

#include <concepts>
#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

#include "cereal/access.hpp"
#include "cereal/details/helpers.hpp"
#include "cereal/fwd.hpp"
#include "cereal/macros.hpp"
#include "cereal/specialize.hpp"

namespace cereal
{
namespace traits
{
using yes = std::true_type;
using no = std::false_type;

namespace detail
{
template <class T>
struct delay_static_assert : std::false_type
{
};

struct BaseCastBase
{
};

enum class sfinae
{
};
} // namespace detail

inline constexpr detail::sfinae sfinae{};

template <bool... Conditions>
using EnableIf = std::enable_if_t<(Conditions && ...), detail::sfinae>;

template <bool... Conditions>
using DisableIf = std::enable_if_t<!(Conditions || ...), detail::sfinae>;

struct TextArchive
{
};

template <class A>
struct is_text_archive : std::false_type
{
};

template <class ArchiveT, class CerealArchiveT>
struct is_same_archive
    : std::is_same<std::decay_t<ArchiveT>, CerealArchiveT>
{
};

template <class T>
struct is_string : std::false_type
{
};

template <class CharT, class Traits, class Alloc>
struct is_string<std::basic_string<CharT, Traits, Alloc>> : std::true_type
{
};

template <class T>
inline constexpr bool is_string_v = is_string<std::remove_cvref_t<T>>::value;

template <class T>
inline constexpr bool is_minimal_type_v =
    std::is_arithmetic_v<std::remove_cvref_t<T>> || is_string_v<T>;

namespace detail
{
template <class T, bool IsAbstract = std::is_abstract_v<T>>
struct is_default_constructible_impl : std::false_type
{
};

template <class T>
struct is_default_constructible_impl<T, false>
    : std::bool_constant<requires { ::cereal::access::construct<T>(); }>
{
};
} // namespace detail

template <class T>
struct is_default_constructible : detail::is_default_constructible_impl<T>
{
};

template <class Archive, class T, specialization S>
inline constexpr bool is_specialized_for_v =
    !std::is_base_of_v<std::false_type, specialize<Archive, T, S>>;

template <class Archive, class T>
inline constexpr bool is_specialized_v =
    is_specialized_for_v<Archive, T, specialization::member_serialize> ||
    is_specialized_for_v<Archive, T, specialization::member_load_save> ||
    is_specialized_for_v<Archive, T,
                         specialization::member_load_save_minimal> ||
    is_specialized_for_v<Archive, T, specialization::non_member_serialize> ||
    is_specialized_for_v<Archive, T, specialization::non_member_load_save> ||
    is_specialized_for_v<Archive, T,
                         specialization::non_member_load_save_minimal>;

// ----------------------------------------------------------------------------
// Member serialization concepts
// ----------------------------------------------------------------------------
template <class T, class Ar>
concept HasMemberSerialize =
    requires(Ar &ar, T &t) { ::cereal::access::member_serialize(ar, t); };

template <class T, class Ar>
concept HasMemberVersionedSerialize = requires(Ar &ar, T &t) {
    ::cereal::access::member_serialize(ar, t, std::uint32_t{0});
};

template <class T, class Ar>
concept HasMemberSave =
    requires(Ar &ar, T const &t) { ::cereal::access::member_save(ar, t); };

template <class T, class Ar>
concept HasMemberVersionedSave = requires(Ar &ar, T const &t) {
    ::cereal::access::member_save(ar, t, std::uint32_t{0});
};

template <class T, class Ar>
concept HasMemberLoad =
    requires(Ar &ar, T &t) { ::cereal::access::member_load(ar, t); };

template <class T, class Ar>
concept HasMemberVersionedLoad = requires(Ar &ar, T &t) {
    ::cereal::access::member_load(ar, t, std::uint32_t{0});
};

template <class T, class Ar>
concept HasMemberSaveMinimal = requires(Ar const &ar, T const &t) {
    ::cereal::access::member_save_minimal(ar, t);
} && is_minimal_type_v<decltype(::cereal::access::member_save_minimal(
         std::declval<Ar const &>(), std::declval<T const &>()))>;

template <class T, class Ar>
concept HasMemberVersionedSaveMinimal = requires(Ar const &ar, T const &t) {
    ::cereal::access::member_save_minimal(ar, t, std::uint32_t{0});
} && is_minimal_type_v<decltype(::cereal::access::member_save_minimal(
         std::declval<Ar const &>(), std::declval<T const &>(),
         std::uint32_t{0}))>;

template <class T, class OutAr>
using member_save_minimal_t =
    decltype(::cereal::access::member_save_minimal(
        std::declval<OutAr const &>(), std::declval<T const &>()));

template <class T, class OutAr>
using member_versioned_save_minimal_t =
    decltype(::cereal::access::member_save_minimal(
        std::declval<OutAr const &>(), std::declval<T const &>(),
        std::uint32_t{0}));

template <class T, class InAr, class OutAr = CborOutputArchive>
concept HasMemberLoadMinimal =
    HasMemberSaveMinimal<T, OutAr> &&
    requires(InAr const &ar, T &t, member_save_minimal_t<T, OutAr> const &val) {
        ::cereal::access::member_load_minimal(ar, t, val);
    };

template <class T, class InAr, class OutAr = CborOutputArchive>
concept HasMemberVersionedLoadMinimal =
    HasMemberVersionedSaveMinimal<T, OutAr> &&
    requires(InAr const &ar, T &t,
             member_versioned_save_minimal_t<T, OutAr> const &val) {
        ::cereal::access::member_load_minimal(ar, t, val, std::uint32_t{0});
    };

// ----------------------------------------------------------------------------
// Non-member (ADL + namespace cereal) serialization concepts
// ----------------------------------------------------------------------------
template <class T, class Ar>
concept HasNonMemberSerialize =
    requires(Ar &ar, T &t) { CEREAL_SERIALIZE_FUNCTION_NAME(ar, t); };

template <class T, class Ar>
concept HasNonMemberVersionedSerialize = requires(Ar &ar, T &t) {
    CEREAL_SERIALIZE_FUNCTION_NAME(ar, t, std::uint32_t{0});
};

template <class T, class Ar>
concept HasNonMemberSave =
    requires(Ar &ar, T const &t) { CEREAL_SAVE_FUNCTION_NAME(ar, t); };

template <class T, class Ar>
concept HasNonMemberVersionedSave = requires(Ar &ar, T const &t) {
    CEREAL_SAVE_FUNCTION_NAME(ar, t, std::uint32_t{0});
};

template <class T, class Ar>
concept HasNonMemberLoad =
    requires(Ar &ar, T &t) { CEREAL_LOAD_FUNCTION_NAME(ar, t); };

template <class T, class Ar>
concept HasNonMemberVersionedLoad = requires(Ar &ar, T &t) {
    CEREAL_LOAD_FUNCTION_NAME(ar, t, std::uint32_t{0});
};

template <class T, class Ar>
concept HasNonMemberSaveMinimal = requires(Ar const &ar, T const &t) {
    CEREAL_SAVE_MINIMAL_FUNCTION_NAME(ar, t);
} && is_minimal_type_v<decltype(CEREAL_SAVE_MINIMAL_FUNCTION_NAME(
         std::declval<Ar const &>(), std::declval<T const &>()))>;

template <class T, class Ar>
concept HasNonMemberVersionedSaveMinimal = requires(Ar const &ar, T const &t) {
    CEREAL_SAVE_MINIMAL_FUNCTION_NAME(ar, t, std::uint32_t{0});
} && is_minimal_type_v<decltype(CEREAL_SAVE_MINIMAL_FUNCTION_NAME(
         std::declval<Ar const &>(), std::declval<T const &>(),
         std::uint32_t{0}))>;

template <class T, class OutAr>
using non_member_save_minimal_t =
    decltype(CEREAL_SAVE_MINIMAL_FUNCTION_NAME(std::declval<OutAr const &>(),
                                               std::declval<T const &>()));

template <class T, class OutAr>
using non_member_versioned_save_minimal_t =
    decltype(CEREAL_SAVE_MINIMAL_FUNCTION_NAME(
        std::declval<OutAr const &>(), std::declval<T const &>(),
        std::uint32_t{0}));

template <class T, class InAr, class OutAr = CborOutputArchive>
concept HasNonMemberLoadMinimal =
    HasNonMemberSaveMinimal<T, OutAr> &&
    requires(InAr const &ar, T &t,
             non_member_save_minimal_t<T, OutAr> const &val) {
        CEREAL_LOAD_MINIMAL_FUNCTION_NAME(ar, t, val);
    };

template <class T, class InAr, class OutAr = CborOutputArchive>
concept HasNonMemberVersionedLoadMinimal =
    HasNonMemberVersionedSaveMinimal<T, OutAr> &&
    requires(InAr const &ar, T &t,
             non_member_versioned_save_minimal_t<T, OutAr> const &val) {
        CEREAL_LOAD_MINIMAL_FUNCTION_NAME(ar, t, val, std::uint32_t{0});
    };

// Thin struct aliases kept for compatibility with cereal/types/pfr.hpp
template <class T, class A>
struct has_member_serialize : std::bool_constant<HasMemberSerialize<T, A>>
{
};

template <class T, class A>
struct has_member_save : std::bool_constant<HasMemberSave<T, A>>
{
};

template <class T, class A>
struct has_member_load : std::bool_constant<HasMemberLoad<T, A>>
{
};

// ----------------------------------------------------------------------------
// Minimal serialization detection (honors cereal::specialize)
// ----------------------------------------------------------------------------
template <class T, class OutAr>
inline constexpr bool has_minimal_output_v =
    is_specialized_v<OutAr, T>
        ? (is_specialized_for_v<OutAr, T,
                                specialization::member_load_save_minimal> ||
           is_specialized_for_v<OutAr, T,
                                specialization::non_member_load_save_minimal>)
        : (HasMemberSaveMinimal<T, OutAr> ||
           HasMemberVersionedSaveMinimal<T, OutAr> ||
           HasNonMemberSaveMinimal<T, OutAr> ||
           HasNonMemberVersionedSaveMinimal<T, OutAr>);

template <class T, class InAr>
inline constexpr bool has_minimal_input_v =
    is_specialized_v<InAr, T>
        ? (is_specialized_for_v<InAr, T,
                                specialization::member_load_save_minimal> ||
           is_specialized_for_v<InAr, T,
                                specialization::non_member_load_save_minimal>)
        : (HasMemberLoadMinimal<T, InAr> ||
           HasMemberVersionedLoadMinimal<T, InAr> ||
           HasNonMemberLoadMinimal<T, InAr> ||
           HasNonMemberVersionedLoadMinimal<T, InAr>);

template <class T, class OutAr>
struct has_minimal_output_serialization
    : std::bool_constant<has_minimal_output_v<T, OutAr>>
{
};

template <class T, class InAr>
struct has_minimal_input_serialization
    : std::bool_constant<has_minimal_input_v<T, InAr>>
{
};

// ----------------------------------------------------------------------------
// is_output_serializable / is_input_serializable
// ----------------------------------------------------------------------------
template <class T, class Archive>
inline constexpr bool is_cbor_builtin_v =
    std::is_arithmetic_v<T> || std::is_enum_v<T> || is_string_v<T> ||
    std::is_null_pointer_v<T>;

template <class T, class Archive>
struct is_output_serializable
    : std::bool_constant<
          is_cbor_builtin_v<std::remove_cvref_t<T>, Archive> ||
          std::is_same_v<std::remove_cvref_t<T>, std::string_view> ||
          is_specialized_v<Archive, std::remove_cvref_t<T>> ||
          HasMemberSerialize<std::remove_cvref_t<T>, Archive> ||
          HasMemberVersionedSerialize<std::remove_cvref_t<T>, Archive> ||
          HasMemberSave<std::remove_cvref_t<T>, Archive> ||
          HasMemberVersionedSave<std::remove_cvref_t<T>, Archive> ||
          HasNonMemberSerialize<std::remove_cvref_t<T>, Archive> ||
          HasNonMemberVersionedSerialize<std::remove_cvref_t<T>, Archive> ||
          HasNonMemberSave<std::remove_cvref_t<T>, Archive> ||
          HasNonMemberVersionedSave<std::remove_cvref_t<T>, Archive> ||
          HasMemberSaveMinimal<std::remove_cvref_t<T>, Archive> ||
          HasMemberVersionedSaveMinimal<std::remove_cvref_t<T>, Archive> ||
          HasNonMemberSaveMinimal<std::remove_cvref_t<T>, Archive> ||
          HasNonMemberVersionedSaveMinimal<std::remove_cvref_t<T>, Archive>>
{
};

template <class T>
struct is_output_serializable<BinaryData<T>, CborOutputArchive> : std::true_type
{
};

template <class T, class Archive>
struct is_input_serializable
    : std::bool_constant<
          is_cbor_builtin_v<std::remove_cvref_t<T>, Archive> ||
          is_specialized_v<Archive, std::remove_cvref_t<T>> ||
          HasMemberSerialize<std::remove_cvref_t<T>, Archive> ||
          HasMemberVersionedSerialize<std::remove_cvref_t<T>, Archive> ||
          HasMemberLoad<std::remove_cvref_t<T>, Archive> ||
          HasMemberVersionedLoad<std::remove_cvref_t<T>, Archive> ||
          HasNonMemberSerialize<std::remove_cvref_t<T>, Archive> ||
          HasNonMemberVersionedSerialize<std::remove_cvref_t<T>, Archive> ||
          HasNonMemberLoad<std::remove_cvref_t<T>, Archive> ||
          HasNonMemberVersionedLoad<std::remove_cvref_t<T>, Archive> ||
          HasMemberLoadMinimal<std::remove_cvref_t<T>, Archive> ||
          HasMemberVersionedLoadMinimal<std::remove_cvref_t<T>, Archive> ||
          HasNonMemberLoadMinimal<std::remove_cvref_t<T>, Archive> ||
          HasNonMemberVersionedLoadMinimal<std::remove_cvref_t<T>, Archive>>
{
};

template <class T>
struct is_input_serializable<BinaryData<T>, CborInputArchive> : std::true_type
{
};
} // namespace traits
} // namespace cereal
