/**
 * Copyright © 2026 Zen Shawn. All rights reserved.
 *
 * @file cbor.hpp
 * @brief Concrete C++23 CBOR output and zero-copy input archives.
 */
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iosfwd>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <typeindex>
#include <typeinfo>
#include <utility>
#include <vector>

#include "cereal/cereal.hpp"
#include "cereal/export.hpp"

namespace cereal
{
namespace detail
{
template <class T, template <class...> class Template>
inline constexpr bool is_specialization_of_v = false;

template <template <class...> class Template, class... Args>
inline constexpr bool is_specialization_of_v<Template<Args...>, Template> = true;

// Two-phase ADL dispatch helpers. Intentionally NOT named save/load/serialize
// so unqualified lookup in phase 2 finds user ADL and namespace cereal
// overloads even when cereal/types/*.hpp headers are included after cbor.hpp.
template <class Ar, class T>
inline void dispatchOutput(Ar &ar, T const &t)
{
    using traits::HasMemberSave;
    using traits::HasMemberSaveMinimal;
    using traits::HasMemberSerialize;
    using traits::HasMemberVersionedSave;
    using traits::HasMemberVersionedSaveMinimal;
    using traits::HasMemberVersionedSerialize;
    using traits::HasNonMemberSave;
    using traits::HasNonMemberSaveMinimal;
    using traits::HasNonMemberSerialize;
    using traits::HasNonMemberVersionedSave;
    using traits::HasNonMemberVersionedSaveMinimal;
    using traits::HasNonMemberVersionedSerialize;
    using traits::is_specialized_for_v;
    using traits::is_specialized_v;

    if constexpr (is_specialized_v<Ar, T>) {
        if constexpr (is_specialized_for_v<Ar, T,
                                           specialization::member_serialize>) {
            if constexpr (HasMemberVersionedSerialize<T, Ar>) {
                access::member_serialize(ar, const_cast<T &>(t),
                                         ar.template registerClassVersion<T>());
            }
            else {
                access::member_serialize(ar, const_cast<T &>(t));
            }
        }
        else if constexpr (is_specialized_for_v<
                               Ar, T, specialization::non_member_serialize>) {
            if constexpr (HasNonMemberVersionedSerialize<T, Ar>) {
                CEREAL_SERIALIZE_FUNCTION_NAME(
                    ar, const_cast<T &>(t),
                    ar.template registerClassVersion<T>());
            }
            else {
                CEREAL_SERIALIZE_FUNCTION_NAME(ar, const_cast<T &>(t));
            }
        }
        else if constexpr (is_specialized_for_v<
                               Ar, T, specialization::member_load_save>) {
            if constexpr (HasMemberVersionedSave<T, Ar>) {
                access::member_save(ar, t,
                                    ar.template registerClassVersion<T>());
            }
            else {
                access::member_save(ar, t);
            }
        }
        else if constexpr (is_specialized_for_v<
                               Ar, T, specialization::non_member_load_save>) {
            if constexpr (HasNonMemberVersionedSave<T, Ar>) {
                CEREAL_SAVE_FUNCTION_NAME(
                    ar, t, ar.template registerClassVersion<T>());
            }
            else {
                CEREAL_SAVE_FUNCTION_NAME(ar, t);
            }
        }
        else if constexpr (is_specialized_for_v<
                               Ar, T,
                               specialization::member_load_save_minimal>) {
            if constexpr (HasMemberVersionedSaveMinimal<T, Ar>) {
                auto const ver = ar.template registerClassVersion<T>();
                ar(access::member_save_minimal(ar, t, ver));
            }
            else {
                ar(access::member_save_minimal(ar, t));
            }
        }
        else if constexpr (is_specialized_for_v<
                               Ar, T,
                               specialization::non_member_load_save_minimal>) {
            if constexpr (HasNonMemberVersionedSaveMinimal<T, Ar>) {
                auto const ver = ar.template registerClassVersion<T>();
                ar(CEREAL_SAVE_MINIMAL_FUNCTION_NAME(ar, t, ver));
            }
            else {
                ar(CEREAL_SAVE_MINIMAL_FUNCTION_NAME(ar, t));
            }
        }
        else {
            static_assert(traits::detail::delay_static_assert<T>::value,
                          "cereal detected an invalid specialization for "
                          "CborOutputArchive.");
        }
    }
    else if constexpr (HasMemberVersionedSerialize<T, Ar>) {
        access::member_serialize(ar, const_cast<T &>(t),
                                 ar.template registerClassVersion<T>());
    }
    else if constexpr (HasMemberSerialize<T, Ar>) {
        access::member_serialize(ar, const_cast<T &>(t));
    }
    else if constexpr (HasNonMemberVersionedSerialize<T, Ar>) {
        CEREAL_SERIALIZE_FUNCTION_NAME(ar, const_cast<T &>(t),
                                       ar.template registerClassVersion<T>());
    }
    else if constexpr (HasNonMemberSerialize<T, Ar>) {
        CEREAL_SERIALIZE_FUNCTION_NAME(ar, const_cast<T &>(t));
    }
    else if constexpr (HasMemberVersionedSave<T, Ar>) {
        access::member_save(ar, t, ar.template registerClassVersion<T>());
    }
    else if constexpr (HasMemberSave<T, Ar>) {
        access::member_save(ar, t);
    }
    else if constexpr (HasNonMemberVersionedSave<T, Ar>) {
        CEREAL_SAVE_FUNCTION_NAME(ar, t, ar.template registerClassVersion<T>());
    }
    else if constexpr (HasNonMemberSave<T, Ar>) {
        CEREAL_SAVE_FUNCTION_NAME(ar, t);
    }
    else if constexpr (HasMemberVersionedSaveMinimal<T, Ar>) {
        auto const ver = ar.template registerClassVersion<T>();
        ar(access::member_save_minimal(ar, t, ver));
    }
    else if constexpr (HasMemberSaveMinimal<T, Ar>) {
        ar(access::member_save_minimal(ar, t));
    }
    else if constexpr (HasNonMemberVersionedSaveMinimal<T, Ar>) {
        auto const ver = ar.template registerClassVersion<T>();
        ar(CEREAL_SAVE_MINIMAL_FUNCTION_NAME(ar, t, ver));
    }
    else if constexpr (HasNonMemberSaveMinimal<T, Ar>) {
        ar(CEREAL_SAVE_MINIMAL_FUNCTION_NAME(ar, t));
    }
    else {
        static_assert(
            traits::detail::delay_static_assert<T>::value,
            "cereal could not find any output serialization function for the "
            "provided type with CborOutputArchive.");
    }
}

template <class Ar, class T>
inline void dispatchInput(Ar &ar, T &t)
{
    using traits::HasMemberLoad;
    using traits::HasMemberLoadMinimal;
    using traits::HasMemberSerialize;
    using traits::HasMemberVersionedLoad;
    using traits::HasMemberVersionedLoadMinimal;
    using traits::HasMemberVersionedSerialize;
    using traits::HasNonMemberLoad;
    using traits::HasNonMemberLoadMinimal;
    using traits::HasNonMemberSerialize;
    using traits::HasNonMemberVersionedLoad;
    using traits::HasNonMemberVersionedLoadMinimal;
    using traits::HasNonMemberVersionedSerialize;
    using traits::is_specialized_for_v;
    using traits::is_specialized_v;

    if constexpr (is_specialized_v<Ar, T>) {
        if constexpr (is_specialized_for_v<Ar, T,
                                           specialization::member_serialize>) {
            if constexpr (HasMemberVersionedSerialize<T, Ar>) {
                access::member_serialize(ar, t,
                                         ar.template loadClassVersion<T>());
            }
            else {
                access::member_serialize(ar, t);
            }
        }
        else if constexpr (is_specialized_for_v<
                               Ar, T, specialization::non_member_serialize>) {
            if constexpr (HasNonMemberVersionedSerialize<T, Ar>) {
                CEREAL_SERIALIZE_FUNCTION_NAME(
                    ar, t, ar.template loadClassVersion<T>());
            }
            else {
                CEREAL_SERIALIZE_FUNCTION_NAME(ar, t);
            }
        }
        else if constexpr (is_specialized_for_v<
                               Ar, T, specialization::member_load_save>) {
            if constexpr (HasMemberVersionedLoad<T, Ar>) {
                access::member_load(ar, t, ar.template loadClassVersion<T>());
            }
            else {
                access::member_load(ar, t);
            }
        }
        else if constexpr (is_specialized_for_v<
                               Ar, T, specialization::non_member_load_save>) {
            if constexpr (HasNonMemberVersionedLoad<T, Ar>) {
                CEREAL_LOAD_FUNCTION_NAME(ar, t,
                                          ar.template loadClassVersion<T>());
            }
            else {
                CEREAL_LOAD_FUNCTION_NAME(ar, t);
            }
        }
        else if constexpr (is_specialized_for_v<
                               Ar, T,
                               specialization::member_load_save_minimal>) {
            if constexpr (HasMemberVersionedLoadMinimal<T, Ar>) {
                auto const ver = ar.template loadClassVersion<T>();
                traits::member_versioned_save_minimal_t<T, CborOutputArchive>
                    val{};
                ar(val);
                access::member_load_minimal(ar, t, val, ver);
            }
            else {
                traits::member_save_minimal_t<T, CborOutputArchive> val{};
                ar(val);
                access::member_load_minimal(ar, t, val);
            }
        }
        else if constexpr (is_specialized_for_v<
                               Ar, T,
                               specialization::non_member_load_save_minimal>) {
            if constexpr (HasNonMemberVersionedLoadMinimal<T, Ar>) {
                auto const ver = ar.template loadClassVersion<T>();
                traits::non_member_versioned_save_minimal_t<T,
                                                            CborOutputArchive>
                    val{};
                ar(val);
                CEREAL_LOAD_MINIMAL_FUNCTION_NAME(ar, t, val, ver);
            }
            else {
                traits::non_member_save_minimal_t<T, CborOutputArchive> val{};
                ar(val);
                CEREAL_LOAD_MINIMAL_FUNCTION_NAME(ar, t, val);
            }
        }
        else {
            static_assert(traits::detail::delay_static_assert<T>::value,
                          "cereal detected an invalid specialization for "
                          "CborInputArchive.");
        }
    }
    else if constexpr (HasMemberVersionedSerialize<T, Ar>) {
        access::member_serialize(ar, t, ar.template loadClassVersion<T>());
    }
    else if constexpr (HasMemberSerialize<T, Ar>) {
        access::member_serialize(ar, t);
    }
    else if constexpr (HasNonMemberVersionedSerialize<T, Ar>) {
        CEREAL_SERIALIZE_FUNCTION_NAME(ar, t,
                                       ar.template loadClassVersion<T>());
    }
    else if constexpr (HasNonMemberSerialize<T, Ar>) {
        CEREAL_SERIALIZE_FUNCTION_NAME(ar, t);
    }
    else if constexpr (HasMemberVersionedLoad<T, Ar>) {
        access::member_load(ar, t, ar.template loadClassVersion<T>());
    }
    else if constexpr (HasMemberLoad<T, Ar>) {
        access::member_load(ar, t);
    }
    else if constexpr (HasNonMemberVersionedLoad<T, Ar>) {
        CEREAL_LOAD_FUNCTION_NAME(ar, t, ar.template loadClassVersion<T>());
    }
    else if constexpr (HasNonMemberLoad<T, Ar>) {
        CEREAL_LOAD_FUNCTION_NAME(ar, t);
    }
    else if constexpr (HasMemberVersionedLoadMinimal<T, Ar>) {
        auto const ver = ar.template loadClassVersion<T>();
        traits::member_versioned_save_minimal_t<T, CborOutputArchive> val{};
        ar(val);
        access::member_load_minimal(ar, t, val, ver);
    }
    else if constexpr (HasMemberLoadMinimal<T, Ar>) {
        traits::member_save_minimal_t<T, CborOutputArchive> val{};
        ar(val);
        access::member_load_minimal(ar, t, val);
    }
    else if constexpr (HasNonMemberVersionedLoadMinimal<T, Ar>) {
        auto const ver = ar.template loadClassVersion<T>();
        traits::non_member_versioned_save_minimal_t<T, CborOutputArchive> val{};
        ar(val);
        CEREAL_LOAD_MINIMAL_FUNCTION_NAME(ar, t, val, ver);
    }
    else if constexpr (HasNonMemberLoadMinimal<T, Ar>) {
        traits::non_member_save_minimal_t<T, CborOutputArchive> val{};
        ar(val);
        CEREAL_LOAD_MINIMAL_FUNCTION_NAME(ar, t, val);
    }
    else {
        static_assert(
            traits::detail::delay_static_assert<T>::value,
            "cereal could not find any input serialization function for the "
            "provided type with CborInputArchive.");
    }
}
} // namespace detail

// ============================================================================
// CborOutputArchive
// ============================================================================
class CborOutputArchive
{
public:
    using is_loading = std::false_type;
    using is_saving = std::true_type;

    class Options
    {
    public:
        static Options Default()
        {
            return Options();
        }
    };

    CEREAL_EXPORT explicit CborOutputArchive(
        std::ostream &stream, Options const & = Options::Default());

    CEREAL_EXPORT explicit CborOutputArchive(
        std::vector<std::byte> &buffer, Options const & = Options::Default());

    CEREAL_EXPORT ~CborOutputArchive() noexcept;

    CborOutputArchive(CborOutputArchive const &) = delete;
    CborOutputArchive &operator=(CborOutputArchive const &) = delete;
    CborOutputArchive(CborOutputArchive &&) = delete;
    CborOutputArchive &operator=(CborOutputArchive &&) = delete;

    template <class... Types>
    CborOutputArchive &operator()(Types &&...args)
    {
        (process(std::forward<Types>(args)), ...);
        return *this;
    }

    CEREAL_EXPORT void startNode();
    CEREAL_EXPORT void finishNode();
    CEREAL_EXPORT void makeArray();
    CEREAL_EXPORT void writeName();

    CEREAL_EXPORT void setNextName(std::string_view name);
    CEREAL_EXPORT void setNextName(char const *name);
    CEREAL_EXPORT void clearNextName();

    CEREAL_EXPORT void saveBool(bool b);
    CEREAL_EXPORT void saveInt(std::int64_t val);
    CEREAL_EXPORT void saveUint(std::uint64_t val);
    CEREAL_EXPORT void saveFloat(float f);
    CEREAL_EXPORT void saveDouble(double d);
    CEREAL_EXPORT void saveLongDouble(long double ld);
    CEREAL_EXPORT void saveString(std::string_view s);
    CEREAL_EXPORT void saveNull();

    CEREAL_EXPORT void saveBinaryValue(void const *data, std::size_t size);
    CEREAL_EXPORT void saveBinaryValue(void const *data, std::size_t size,
                                       char const *name);

    // Compatibility saveValue overloads
    void saveValue(bool b) { saveBool(b); }
    void saveValue(float f) { saveFloat(f); }
    void saveValue(double d) { saveDouble(d); }
    void saveValue(long double ld) { saveLongDouble(ld); }
    void saveValue(std::string const &s) { saveString(s); }
    void saveValue(std::string_view s) { saveString(s); }
    void saveValue(char const *s)
    {
        saveString(s ? std::string_view(s) : std::string_view{});
    }
    void saveValue(std::nullptr_t) { saveNull(); }

    template <class T>
        requires(std::is_integral_v<T> && !std::is_same_v<T, bool>)
    void saveValue(T val)
    {
        if constexpr (std::is_signed_v<T>) {
            saveInt(static_cast<std::int64_t>(val));
        }
        else {
            saveUint(static_cast<std::uint64_t>(val));
        }
    }

    template <class CharT, class Traits, class Alloc>
        requires(!std::is_same_v<CharT, char>)
    void saveValue(std::basic_string<CharT, Traits, Alloc> const &s)
    {
        saveBinaryValue(s.data(), s.size() * sizeof(CharT));
    }

    //! @internal
    CEREAL_EXPORT std::uint32_t
    registerSharedPointer(std::shared_ptr<void const> const &sharedPointer);

    //! @internal
    CEREAL_EXPORT std::uint32_t registerPolymorphicType(char const *name);

    //! @internal
    template <class T>
    std::uint32_t registerClassVersion()
    {
        std::type_index const type(typeid(T));
        std::uint32_t const version =
            detail::lookupClassVersion(type, detail::Version<T>::version);
        if (markClassVersionSaved(type)) {
            process(make_nvp("cereal_class_version", version));
        }
        return version;
    }

private:
    CEREAL_EXPORT bool markClassVersionSaved(std::type_index type);

    template <class T>
    void saveArithmetic(T val)
    {
        if constexpr (std::is_same_v<T, bool>) {
            saveBool(val);
        }
        else if constexpr (std::is_same_v<T, float>) {
            saveFloat(val);
        }
        else if constexpr (std::is_same_v<T, double>) {
            saveDouble(val);
        }
        else if constexpr (std::is_same_v<T, long double>) {
            saveLongDouble(val);
        }
        else if constexpr (std::is_signed_v<T>) {
            saveInt(static_cast<std::int64_t>(val));
        }
        else {
            saveUint(static_cast<std::uint64_t>(val));
        }
    }

    template <class T>
    void process(T const &head)
    {
        using Decayed = std::remove_cvref_t<T>;

        if constexpr (detail::is_specialization_of_v<Decayed, NameValuePair>) {
            setNextName(head.name);
            process(head.value);
        }
        else if constexpr (detail::is_specialization_of_v<Decayed, SizeTag>) {
            makeArray();
            writeName();
            saveUint(static_cast<std::uint64_t>(head.size));
        }
        else if constexpr (detail::is_specialization_of_v<Decayed, BinaryData>) {
            writeName();
            saveBinaryValue(head.data, static_cast<std::size_t>(head.size));
        }
        else if constexpr (std::is_null_pointer_v<Decayed>) {
            writeName();
            saveNull();
        }
        else if constexpr (std::is_arithmetic_v<Decayed>) {
            writeName();
            saveArithmetic(head);
        }
        else if constexpr (std::is_enum_v<Decayed>) {
            writeName();
            saveArithmetic(
                static_cast<std::underlying_type_t<Decayed>>(head));
        }
        else if constexpr (detail::is_specialization_of_v<Decayed,
                                                          std::basic_string>) {
            writeName();
            if constexpr (std::is_same_v<typename Decayed::value_type, char>) {
                saveString(head);
            }
            else {
                saveBinaryValue(head.data(),
                                head.size() *
                                    sizeof(typename Decayed::value_type));
            }
        }
        else if constexpr (std::is_same_v<Decayed, std::string_view>) {
            writeName();
            saveString(head);
        }
        else if constexpr (detail::is_specialization_of_v<Decayed,
                                                          base_class>) {
            using BaseT = typename Decayed::base_type;
            if constexpr (traits::has_minimal_output_v<BaseT,
                                                       CborOutputArchive>) {
                detail::dispatchOutput(*this, *head.base_ptr);
            }
            else {
                startNode();
                detail::dispatchOutput(*this, *head.base_ptr);
                finishNode();
            }
        }
        else {
            if constexpr (traits::has_minimal_output_v<Decayed,
                                                       CborOutputArchive>) {
                detail::dispatchOutput(*this, head);
            }
            else {
                startNode();
                detail::dispatchOutput(*this, head);
                finishNode();
            }
        }
    }

    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

// ============================================================================
// CborInputArchive
// ============================================================================
class CborInputArchive
{
public:
    using is_loading = std::true_type;
    using is_saving = std::false_type;

    CEREAL_EXPORT explicit CborInputArchive(std::istream &stream);
    CEREAL_EXPORT explicit CborInputArchive(std::span<std::byte const> data);
    CEREAL_EXPORT explicit CborInputArchive(std::span<std::uint8_t const> data);

    CEREAL_EXPORT ~CborInputArchive() noexcept;

    CborInputArchive(CborInputArchive const &) = delete;
    CborInputArchive &operator=(CborInputArchive const &) = delete;
    CborInputArchive(CborInputArchive &&) = delete;
    CborInputArchive &operator=(CborInputArchive &&) = delete;

    template <class... Types>
    CborInputArchive &operator()(Types &&...args)
    {
        (process(std::forward<Types>(args)), ...);
        return *this;
    }

    CEREAL_EXPORT void setIgnoreMissingKeys(bool ignore);
    CEREAL_EXPORT bool shouldIgnoreMissingKeys() const;

    CEREAL_EXPORT bool hasName(std::string_view name) const;
    bool hasName(char const *name) const
    {
        return name ? hasName(std::string_view(name)) : false;
    }

    template <class T>
    bool tryLoad(std::string_view name, T &value)
    {
        if (!hasName(name)) {
            return false;
        }
        setNextName(name);
        process(value);
        return true;
    }

    CEREAL_EXPORT void startNode();
    CEREAL_EXPORT void finishNode();

    CEREAL_EXPORT void setNextName(std::string_view name);
    CEREAL_EXPORT void setNextName(char const *name);
    CEREAL_EXPORT void clearNextName();

    // Primitive loaders return true when a value was loaded, false when skipped
    // because a missing key was ignored.
    CEREAL_EXPORT bool loadBool(bool &val);
    CEREAL_EXPORT bool loadInt(std::int64_t &val);
    CEREAL_EXPORT bool loadUint(std::uint64_t &val);
    CEREAL_EXPORT bool loadFloat(float &val);
    CEREAL_EXPORT bool loadDouble(double &val);
    CEREAL_EXPORT bool loadLongDouble(long double &val);
    CEREAL_EXPORT bool loadString(std::string &val);
    CEREAL_EXPORT bool loadNull();

    CEREAL_EXPORT void loadBinaryValue(void *data, std::size_t size);
    CEREAL_EXPORT void loadBinaryValue(void *data, std::size_t size,
                                       char const *name);

    CEREAL_EXPORT void loadSize(size_type &size);

    // Compatibility loadValue overloads
    void loadValue(bool &val) { loadBool(val); }
    void loadValue(float &val) { loadFloat(val); }
    void loadValue(double &val) { loadDouble(val); }
    void loadValue(long double &val) { loadLongDouble(val); }
    void loadValue(std::string &val) { loadString(val); }
    void loadValue(std::nullptr_t &) { loadNull(); }

    template <class T>
        requires(std::is_integral_v<T> && !std::is_same_v<T, bool>)
    void loadValue(T &val)
    {
        loadArithmetic(val);
    }

    template <class CharT, class Traits, class Alloc>
        requires(!std::is_same_v<CharT, char>)
    void loadValue(std::basic_string<CharT, Traits, Alloc> &val)
    {
        loadWideString(val);
    }

    //! @internal
    CEREAL_EXPORT std::shared_ptr<void> getSharedPointer(std::uint32_t id);

    //! @internal
    CEREAL_EXPORT void registerSharedPointer(std::uint32_t id,
                                             std::shared_ptr<void> ptr);

    //! @internal
    CEREAL_EXPORT std::string_view
    getPolymorphicName(std::uint32_t id) const;

    //! @internal
    CEREAL_EXPORT void registerPolymorphicName(std::uint32_t id,
                                               std::string_view name);

    //! @internal
    template <class T>
    std::uint32_t loadClassVersion()
    {
        std::type_index const type(typeid(T));
        std::uint32_t version = 0;
        if (lookupLoadedClassVersion(type, version)) {
            return version;
        }
        version = 0;
        process(make_nvp("cereal_class_version", version));
        storeLoadedClassVersion(type, version);
        return version;
    }

private:
    CEREAL_EXPORT std::span<std::byte const>
    acquireBinarySpan(std::vector<std::byte> &scratch, bool &found);

    CEREAL_EXPORT bool lookupLoadedClassVersion(std::type_index type,
                                                std::uint32_t &version) const;
    CEREAL_EXPORT void storeLoadedClassVersion(std::type_index type,
                                               std::uint32_t version);

    template <class T>
    void loadArithmetic(T &val)
    {
        if constexpr (std::is_same_v<T, bool>) {
            loadBool(val);
        }
        else if constexpr (std::is_same_v<T, float>) {
            loadFloat(val);
        }
        else if constexpr (std::is_same_v<T, double>) {
            loadDouble(val);
        }
        else if constexpr (std::is_same_v<T, long double>) {
            loadLongDouble(val);
        }
        else if constexpr (std::is_signed_v<T>) {
            std::int64_t tmp = 0;
            if (loadInt(tmp)) {
                val = static_cast<T>(tmp);
            }
        }
        else {
            std::uint64_t tmp = 0;
            if (loadUint(tmp)) {
                val = static_cast<T>(tmp);
            }
        }
    }

    template <class CharT, class Traits, class Alloc>
    void loadWideString(std::basic_string<CharT, Traits, Alloc> &val)
    {
        std::vector<std::byte> scratch;
        bool found = false;
        auto const bytes = acquireBinarySpan(scratch, found);
        if (!found) {
            return;
        }
        val.resize(bytes.size() / sizeof(CharT));
        if (!val.empty()) {
            std::memcpy(val.data(), bytes.data(),
                        val.size() * sizeof(CharT));
        }
    }

    template <class T>
    void process(T &&head)
    {
        using Decayed = std::remove_cvref_t<T>;

        if constexpr (detail::is_specialization_of_v<Decayed, NameValuePair>) {
            if (shouldIgnoreMissingKeys() && !hasName(head.name)) {
                return;
            }
            setNextName(head.name);
            process(head.value);
        }
        else if constexpr (detail::is_specialization_of_v<Decayed, SizeTag>) {
            std::uint64_t sz = 0;
            if (loadUint(sz)) {
                head.size = static_cast<size_type>(sz);
            }
        }
        else if constexpr (detail::is_specialization_of_v<Decayed, BinaryData>) {
            loadBinaryValue(head.data, static_cast<std::size_t>(head.size));
        }
        else if constexpr (std::is_null_pointer_v<Decayed>) {
            loadNull();
        }
        else if constexpr (std::is_arithmetic_v<Decayed>) {
            loadArithmetic(head);
        }
        else if constexpr (std::is_enum_v<Decayed>) {
            using Underlying = std::underlying_type_t<Decayed>;
            Underlying raw = static_cast<Underlying>(head);
            loadArithmetic(raw);
            head = static_cast<Decayed>(raw);
        }
        else if constexpr (detail::is_specialization_of_v<Decayed,
                                                          std::basic_string>) {
            if constexpr (std::is_same_v<typename Decayed::value_type, char>) {
                loadString(head);
            }
            else {
                loadWideString(head);
            }
        }
        else if constexpr (detail::is_specialization_of_v<Decayed,
                                                          base_class>) {
            using BaseT = typename Decayed::base_type;
            if constexpr (traits::has_minimal_input_v<BaseT,
                                                      CborInputArchive>) {
                detail::dispatchInput(*this, *head.base_ptr);
            }
            else {
                startNode();
                detail::dispatchInput(*this, *head.base_ptr);
                finishNode();
            }
        }
        else {
            if constexpr (traits::has_minimal_input_v<Decayed,
                                                      CborInputArchive>) {
                detail::dispatchInput(*this, head);
            }
            else {
                startNode();
                detail::dispatchInput(*this, head);
                finishNode();
            }
        }
    }

    struct Impl;
    std::unique_ptr<Impl> m_impl;
};
} // namespace cereal
