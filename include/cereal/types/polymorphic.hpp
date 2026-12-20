/**
 * @file polymorphic.hpp
 * @brief Polymorphic std::shared_ptr and std::weak_ptr serialization.
 */
#pragma once

#include <cstdint>
#include <memory>
#include <type_traits>
#include <typeindex>
#include <typeinfo>

#include "cereal/archives/cbor.hpp"
#include "cereal/types/memory.hpp"
#include "cereal/details/polymorphic_impl.hpp"

#define CEREAL_REGISTER_TYPE(T)                                                \
    namespace cereal                                                           \
    {                                                                          \
    namespace detail                                                           \
    {                                                                          \
    template <>                                                                \
    struct binding_name<T>                                                     \
    {                                                                          \
        static constexpr char const *name() { return #T; }                     \
    };                                                                         \
    }                                                                          \
    }                                                                          \
    CEREAL_BIND_TO_ARCHIVES(T)

#define CEREAL_REGISTER_TYPE_WITH_NAME_TO_ARCHIVES(T, Name)                    \
    namespace cereal                                                           \
    {                                                                          \
    namespace detail                                                           \
    {                                                                          \
    template <>                                                                \
    struct binding_name<T>                                                     \
    {                                                                          \
        static constexpr char const *name() { return Name; }                   \
    };                                                                         \
    }                                                                          \
    }                                                                          \
    CEREAL_BIND_TO_ARCHIVES(T)

#define CEREAL_REGISTER_TYPE_WITH_NAME(T, Name)                                \
    CEREAL_REGISTER_TYPE_WITH_NAME_TO_ARCHIVES(T, Name)

#define CEREAL_REGISTER_TYPE_ALIAS_IMPL(T, Alias, Line)                        \
    namespace                                                                  \
    {                                                                          \
    const bool cereal_register_type_alias_##Line =                             \
        (::cereal::detail::registerPolymorphicAlias(                           \
             Alias, ::cereal::detail::binding_name<T>::name()),                \
         true);                                                                \
    }

#define CEREAL_REGISTER_TYPE_ALIAS_EXPAND(T, Alias, Line)                      \
    CEREAL_REGISTER_TYPE_ALIAS_IMPL(T, Alias, Line)

#define CEREAL_REGISTER_TYPE_ALIAS(T, Alias)                                   \
    CEREAL_REGISTER_TYPE_ALIAS_EXPAND(T, Alias, __COUNTER__)

#define CEREAL_REGISTER_POLYMORPHIC_RELATION_IMPL(Base, Derived, Line)         \
    namespace cereal                                                           \
    {                                                                          \
    namespace detail                                                           \
    {                                                                          \
    template <>                                                                \
    struct PolymorphicRelation<Base, Derived>                                  \
    {                                                                          \
        static void bind()                                                     \
        {                                                                      \
            RegisterPolymorphicCaster<Base, Derived>::bind();                  \
        }                                                                      \
        static inline const bool registered = (bind(), true);                  \
    };                                                                         \
    }                                                                          \
    }                                                                          \
    namespace                                                                  \
    {                                                                          \
    const bool cereal_register_poly_rel_##Line =                               \
        ::cereal::detail::PolymorphicRelation<Base, Derived>::registered;      \
    }

#define CEREAL_REGISTER_POLYMORPHIC_RELATION_EXPAND(Base, Derived, Line)       \
    CEREAL_REGISTER_POLYMORPHIC_RELATION_IMPL(Base, Derived, Line)

#define CEREAL_REGISTER_POLYMORPHIC_RELATION(Base, Derived)                    \
    CEREAL_REGISTER_POLYMORPHIC_RELATION_EXPAND(Base, Derived, __COUNTER__)

#define CEREAL_REGISTER_POLYMORPHIC(Derived, Base)                             \
    CEREAL_REGISTER_TYPE(Derived)                                              \
    CEREAL_REGISTER_POLYMORPHIC_RELATION(Base, Derived)

namespace cereal
{
template <class T, std::enable_if_t<std::is_polymorphic_v<T>, int> = 0>
inline void CEREAL_SAVE_FUNCTION_NAME(CborOutputArchive &ar,
                                      std::shared_ptr<T> const &ptr)
{
    if (!ptr) {
        ar(CEREAL_NVP_("polymorphic_id", std::uint32_t{0}));
        return;
    }

    std::type_info const &ptrinfo = typeid(*ptr.get());
    if constexpr (!std::is_abstract_v<T>) {
        if (ptrinfo == typeid(T)) {
            ar(CEREAL_NVP_("polymorphic_id", detail::msb2_32bit));
            ar(CEREAL_NVP_("ptr_wrapper",
                           memory_detail::make_ptr_wrapper(ptr)));
            return;
        }
    }

    auto const saveFn = detail::findPolymorphicSaver(std::type_index(ptrinfo));
    saveFn(ar, ptr, typeid(T));
}

template <class T, std::enable_if_t<std::is_polymorphic_v<T>, int> = 0>
inline void CEREAL_LOAD_FUNCTION_NAME(CborInputArchive &ar,
                                      std::shared_ptr<T> &ptr)
{
    std::uint32_t nameid = 0;
    ar(CEREAL_NVP_("polymorphic_id", nameid));

    if (nameid == 0) {
        ptr.reset();
        return;
    }

    if (nameid & detail::msb2_32bit) {
        if constexpr (!std::is_abstract_v<T> &&
                      traits::is_default_constructible<
                          std::remove_const_t<T>>::value)
        {
            ar(CEREAL_NVP_("ptr_wrapper",
                           memory_detail::make_ptr_wrapper(ptr)));
            return;
        }
        else {
            throw Exception(
                "Cannot load an abstract or non-default-constructible "
                "polymorphic type directly.");
        }
    }

    auto const loadFn = detail::resolvePolymorphicLoader(ar, nameid);
    std::shared_ptr<void> result;
    loadFn(ar, result, typeid(T));
    ptr = std::static_pointer_cast<T>(result);
}

template <class T, std::enable_if_t<std::is_polymorphic_v<T>, int> = 0>
inline void CEREAL_SAVE_FUNCTION_NAME(CborOutputArchive &ar,
                                      std::weak_ptr<T> const &ptr)
{
    auto const sptr = ptr.lock();
    ar(CEREAL_NVP_("locked_ptr", sptr));
}

template <class T, std::enable_if_t<std::is_polymorphic_v<T>, int> = 0>
inline void CEREAL_LOAD_FUNCTION_NAME(CborInputArchive &ar,
                                      std::weak_ptr<T> &ptr)
{
    std::shared_ptr<T> sptr;
    ar(CEREAL_NVP_("locked_ptr", sptr));
    ptr = sptr;
}
} // namespace cereal
