/**
 * @file polymorphic_impl_fwd.hpp
 * @brief Forward declarations for polymorphic casting support.
 */
#pragma once

namespace cereal
{
namespace detail
{
struct PolymorphicCaster;

template <class Base, class Derived>
struct RegisterPolymorphicCaster;

template <class Base, class Derived>
struct PolymorphicRelation;
} // namespace detail
} // namespace cereal
