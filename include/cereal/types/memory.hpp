/**
 * @file memory.hpp
 * @brief Support for std::shared_ptr, std::weak_ptr, and non-polymorphic
 * std::unique_ptr with pointer tracking.
 */
#pragma once

#include <cstdint>
#include <memory>
#include <type_traits>
#include <utility>

#include "cereal/cereal.hpp"

namespace cereal
{
namespace memory_detail
{
template <class T>
struct PtrWrapper
{
    PtrWrapper(T &&p) : ptr(std::forward<T>(p)) {}
    T &ptr;

    PtrWrapper(PtrWrapper const &) = default;
    PtrWrapper &operator=(PtrWrapper const &) = delete;
};

template <class T>
inline PtrWrapper<T> make_ptr_wrapper(T &&t)
{
    return {std::forward<T>(t)};
}
} // namespace memory_detail

// ----------------------------------------------------------------------------
// Non-polymorphic smart pointers
// ----------------------------------------------------------------------------
template <class Archive, class T>
    requires(!std::is_polymorphic_v<T>)
inline void CEREAL_SAVE_FUNCTION_NAME(Archive &ar, std::shared_ptr<T> const &ptr)
{
    ar(CEREAL_NVP_("ptr_wrapper", memory_detail::make_ptr_wrapper(ptr)));
}

template <class Archive, class T>
    requires(!std::is_polymorphic_v<T>)
inline void CEREAL_LOAD_FUNCTION_NAME(Archive &ar, std::shared_ptr<T> &ptr)
{
    ar(CEREAL_NVP_("ptr_wrapper", memory_detail::make_ptr_wrapper(ptr)));
}

template <class Archive, class T>
    requires(!std::is_polymorphic_v<T>)
inline void CEREAL_SAVE_FUNCTION_NAME(Archive &ar, std::weak_ptr<T> const &ptr)
{
    auto const sptr = ptr.lock();
    ar(CEREAL_NVP_("ptr_wrapper", memory_detail::make_ptr_wrapper(sptr)));
}

template <class Archive, class T>
    requires(!std::is_polymorphic_v<T>)
inline void CEREAL_LOAD_FUNCTION_NAME(Archive &ar, std::weak_ptr<T> &ptr)
{
    std::shared_ptr<T> sptr;
    ar(CEREAL_NVP_("ptr_wrapper", memory_detail::make_ptr_wrapper(sptr)));
    ptr = sptr;
}

template <class Archive, class T, class D>
    requires(!std::is_polymorphic_v<T>)
inline void CEREAL_SAVE_FUNCTION_NAME(Archive &ar,
                                      std::unique_ptr<T, D> const &ptr)
{
    ar(CEREAL_NVP_("ptr_wrapper", memory_detail::make_ptr_wrapper(ptr)));
}

template <class Archive, class T, class D>
    requires(!std::is_polymorphic_v<T>)
inline void CEREAL_LOAD_FUNCTION_NAME(Archive &ar, std::unique_ptr<T, D> &ptr)
{
    ar(CEREAL_NVP_("ptr_wrapper", memory_detail::make_ptr_wrapper(ptr)));
}

// ----------------------------------------------------------------------------
// PtrWrapper implementations
// ----------------------------------------------------------------------------
template <class Archive, class T>
inline void CEREAL_SAVE_FUNCTION_NAME(
    Archive &ar,
    memory_detail::PtrWrapper<std::shared_ptr<T> const &> const &wrapper)
{
    auto const &ptr = wrapper.ptr;
    std::uint32_t id = ar.registerSharedPointer(ptr);
    ar(CEREAL_NVP_("id", id));

    if (id & detail::msb_32bit) {
        ar(CEREAL_NVP_("data", *ptr));
    }
}

template <class Archive, class T>
inline void
CEREAL_LOAD_FUNCTION_NAME(Archive &ar,
                          memory_detail::PtrWrapper<std::shared_ptr<T> &> &wrapper)
{
    std::uint32_t id = 0;
    ar(CEREAL_NVP_("id", id));

    if (id & detail::msb_32bit) {
        using NonConstT = std::remove_const_t<T>;
        static_assert(
            traits::is_default_constructible<NonConstT>::value,
            "Trying to deserialize a shared_ptr to a type with no default "
            "constructor.");
        auto ptr = access::make_shared<NonConstT>();
        ar.registerSharedPointer(id, ptr);
        ar(CEREAL_NVP_("data", *ptr));
        wrapper.ptr = std::move(ptr);
    }
    else {
        wrapper.ptr = std::static_pointer_cast<T>(ar.getSharedPointer(id));
    }
}

template <class Archive, class T, class D>
inline void CEREAL_SAVE_FUNCTION_NAME(
    Archive &ar,
    memory_detail::PtrWrapper<std::unique_ptr<T, D> const &> const &wrapper)
{
    auto const &ptr = wrapper.ptr;
    if (!ptr) {
        ar(CEREAL_NVP_("valid", std::uint8_t{0}));
    }
    else {
        ar(CEREAL_NVP_("valid", std::uint8_t{1}));
        ar(CEREAL_NVP_("data", *ptr));
    }
}

template <class Archive, class T, class D>
inline void CEREAL_LOAD_FUNCTION_NAME(
    Archive &ar, memory_detail::PtrWrapper<std::unique_ptr<T, D> &> &wrapper)
{
    std::uint8_t isValid = 0;
    ar(CEREAL_NVP_("valid", isValid));

    if (isValid) {
        using NonConstT = std::remove_const_t<T>;
        static_assert(
            traits::is_default_constructible<NonConstT>::value,
            "Trying to deserialize a unique_ptr to a type with no default "
            "constructor.");
        auto ptr = access::make_unique<NonConstT, D>();
        ar(CEREAL_NVP_("data", *ptr));
        wrapper.ptr = std::move(ptr);
    }
    else {
        wrapper.ptr.reset(nullptr);
    }
}
} // namespace cereal

// Automatically include polymorphic support
#include "cereal/types/polymorphic.hpp"
