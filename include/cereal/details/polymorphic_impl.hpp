/**
 * @file polymorphic_impl.hpp
 * @brief Lightweight DLL-backed polymorphic serialization support.
 */
#pragma once

#include <memory>
#include <string_view>
#include <type_traits>
#include <typeindex>
#include <typeinfo>

#include "cereal/archives/cbor.hpp"
#include "cereal/details/polymorphic_impl_fwd.hpp"
#include "cereal/export.hpp"

namespace cereal
{
namespace memory_detail
{
template <class T>
struct PtrWrapper;

template <class T>
PtrWrapper<T> make_ptr_wrapper(T &&t);
} // namespace memory_detail

namespace detail
{
struct PolymorphicCaster
{
    PolymorphicCaster() = default;
    PolymorphicCaster(PolymorphicCaster const &) = default;
    PolymorphicCaster &operator=(PolymorphicCaster const &) = default;
    PolymorphicCaster(PolymorphicCaster &&) noexcept = default;
    PolymorphicCaster &operator=(PolymorphicCaster &&) noexcept = default;
    virtual ~PolymorphicCaster() noexcept = default;

    virtual void const *downcast(void const *ptr) const = 0;
    virtual void *upcast(void *ptr) const = 0;
    virtual std::shared_ptr<void>
    upcast(std::shared_ptr<void> const &ptr) const = 0;
};

using PolySaveFn = void (*)(CborOutputArchive &,
                            std::shared_ptr<void const> const &,
                            std::type_info const &);

using PolyLoadFn = void (*)(CborInputArchive &, std::shared_ptr<void> &,
                            std::type_info const &);

CEREAL_EXPORT void registerPolymorphicCaster(std::type_index baseType,
                                             std::type_index derivedType,
                                             PolymorphicCaster const *caster);

CEREAL_EXPORT void const *downcastPolymorphic(void const *ptr,
                                              std::type_index baseType,
                                              std::type_index derivedType);

CEREAL_EXPORT std::shared_ptr<void>
upcastPolymorphicShared(std::shared_ptr<void> const &ptr,
                        std::type_index baseType, std::type_index derivedType);

CEREAL_EXPORT void registerPolymorphicType(std::type_index type,
                                           std::string_view name,
                                           PolySaveFn saveFn,
                                           PolyLoadFn loadFn);

CEREAL_EXPORT void registerPolymorphicAlias(std::string_view alias,
                                            std::string_view canonicalName);

CEREAL_EXPORT PolySaveFn findPolymorphicSaver(std::type_index dynamicType);

CEREAL_EXPORT PolyLoadFn resolvePolymorphicLoader(CborInputArchive &ar,
                                                  std::uint32_t nameid);

CEREAL_EXPORT void writePolymorphicMetadata(CborOutputArchive &ar,
                                            char const *name);

template <class Base, class Derived>
struct PolymorphicVirtualCaster final : PolymorphicCaster
{
    PolymorphicVirtualCaster()
    {
        registerPolymorphicCaster(typeid(Base), typeid(Derived), this);
    }

    void const *downcast(void const *ptr) const override
    {
        return dynamic_cast<Derived const *>(static_cast<Base const *>(ptr));
    }

    void *upcast(void *ptr) const override
    {
        return static_cast<Base *>(static_cast<Derived *>(ptr));
    }

    std::shared_ptr<void>
    upcast(std::shared_ptr<void> const &ptr) const override
    {
        return std::static_pointer_cast<Base>(
            std::static_pointer_cast<Derived>(ptr));
    }
};

template <class Base, class Derived>
struct RegisterPolymorphicCaster
{
    static PolymorphicCaster const *bind()
    {
        (void)&dummy;
        if constexpr (std::is_polymorphic_v<Base>) {
            static PolymorphicVirtualCaster<Base, Derived> const instance;
            return &instance;
        }
        else {
            return nullptr;
        }
    }

    static inline const bool dummy = [] {
        if constexpr (std::is_polymorphic_v<Base>) {
            static PolymorphicVirtualCaster<Base, Derived> const instance;
            (void)instance;
        }
        return true;
    }();
};

template <class T>
struct binding_name
{
};

template <class T>
void registerPolymorphicBinding()
{
    static_assert(std::is_polymorphic_v<T>,
                  "Attempting to register non polymorphic type");

    if constexpr (!std::is_abstract_v<T>) {
        PolySaveFn saveFn = nullptr;
        if constexpr (traits::is_output_serializable<T,
                                                     CborOutputArchive>::value)
        {
            saveFn = [](CborOutputArchive &ar,
                        std::shared_ptr<void const> const &owner,
                        std::type_info const &baseInfo) {
                writePolymorphicMetadata(ar, binding_name<T>::name());
                auto const *dptr = static_cast<T const *>(downcastPolymorphic(
                    owner.get(), std::type_index(baseInfo),
                    std::type_index(typeid(T))));
                if (!dptr) {
                    throw Exception(
                        "Polymorphic downcast returned null while saving.");
                }
                std::shared_ptr<T const> const aliased(owner, dptr);
                ar(make_nvp("ptr_wrapper",
                            memory_detail::make_ptr_wrapper(aliased)));
            };
        }

        PolyLoadFn loadFn = nullptr;
        if constexpr (traits::is_input_serializable<T,
                                                    CborInputArchive>::value &&
                      traits::is_default_constructible<T>::value)
        {
            loadFn = [](CborInputArchive &ar, std::shared_ptr<void> &outBasePtr,
                        std::type_info const &baseInfo) {
                std::shared_ptr<T> ptr;
                ar(make_nvp("ptr_wrapper",
                            memory_detail::make_ptr_wrapper(ptr)));
                outBasePtr = upcastPolymorphicShared(
                    ptr, std::type_index(baseInfo),
                    std::type_index(typeid(T)));
            };
        }

        registerPolymorphicType(std::type_index(typeid(T)),
                                binding_name<T>::name(), saveFn, loadFn);
    }
}

template <class T>
struct init_binding;
} // namespace detail
} // namespace cereal

#define CEREAL_BIND_FORCE_INIT_IMPL(Line, ...)                                 \
    namespace                                                                  \
    {                                                                          \
    const bool cereal_bind_force_init_##Line =                                 \
        ::cereal::detail::init_binding<__VA_ARGS__>::registered;               \
    }

#define CEREAL_BIND_FORCE_INIT_EXPAND(Line, ...)                               \
    CEREAL_BIND_FORCE_INIT_IMPL(Line, __VA_ARGS__)

#define CEREAL_BIND_TO_ARCHIVES(...)                                           \
    namespace cereal                                                           \
    {                                                                          \
    namespace detail                                                           \
    {                                                                          \
    template <>                                                                \
    struct init_binding<__VA_ARGS__>                                           \
    {                                                                          \
        static inline const bool registered =                                  \
            (::cereal::detail::registerPolymorphicBinding<__VA_ARGS__>(),      \
             true);                                                            \
    };                                                                         \
    }                                                                          \
    }                                                                          \
    CEREAL_BIND_FORCE_INIT_EXPAND(__COUNTER__, __VA_ARGS__)
