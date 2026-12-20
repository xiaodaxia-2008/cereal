/**
 * @file base_class.hpp
 * @brief Support for non-virtual base class serialization.
 */
#pragma once

#include <type_traits>

#include "cereal/details/polymorphic_impl_fwd.hpp"
#include "cereal/details/traits.hpp"

namespace cereal
{
namespace base_class_detail
{
template <class Base, class Derived,
          bool IsPolymorphic = std::is_polymorphic_v<Base>>
struct RegisterPolymorphicBaseClass
{
    static void bind() {}
};

template <class Base, class Derived>
struct RegisterPolymorphicBaseClass<Base, Derived, true>
{
    static void bind()
    {
        detail::RegisterPolymorphicCaster<Base, Derived>::bind();
    }
};
} // namespace base_class_detail

template <class Base>
struct base_class : private traits::detail::BaseCastBase
{
    using base_type = Base;

    template <class Derived>
    explicit base_class(Derived const *derived)
        : base_ptr(const_cast<Base *>(static_cast<Base const *>(derived)))
    {
        static_assert(std::is_base_of_v<Base, Derived>,
                      "Can only use base_class on a valid base class");
        base_class_detail::RegisterPolymorphicBaseClass<Base, Derived>::bind();
    }

    Base *base_ptr;
};
} // namespace cereal
