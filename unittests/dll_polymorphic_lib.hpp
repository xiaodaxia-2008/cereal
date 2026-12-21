#pragma once

#include <cereal/fwd.hpp>

#include <cstdint>
#include <memory>
#include <string>

#if defined(_WIN32)
#if defined(dll_polymorphic_lib_EXPORTS)
#define DLL_POLY_EXPORT __declspec(dllexport)
#else
#define DLL_POLY_EXPORT __declspec(dllimport)
#endif
#else
#define DLL_POLY_EXPORT __attribute__((visibility("default")))
#endif

namespace dlltest
{
class DLL_POLY_EXPORT Base : public std::enable_shared_from_this<Base>
{
public:
    Base() = default;
    explicit Base(int id);
    virtual ~Base() = default;

    virtual std::string kind() const = 0;
    int id() const { return m_id; }

    void save(cereal::CborOutputArchive &ar) const;
    void load(cereal::CborInputArchive &ar);

protected:
    int m_id = 0;
};

class DLL_POLY_EXPORT Mid : public Base
{
public:
    Mid() = default;
    Mid(int id, int midVal);

    void save(cereal::CborOutputArchive &ar) const;
    void load(cereal::CborInputArchive &ar);

    int midVal() const { return m_midVal; }

protected:
    int m_midVal = 0;
};

class DLL_POLY_EXPORT Leaf : public Mid
{
public:
    Leaf() = default;
    Leaf(int id, int midVal, std::string name);

    std::string kind() const override;

    void save(cereal::CborOutputArchive &ar) const;
    void load(cereal::CborInputArchive &ar);

    std::string const &name() const { return m_name; }

private:
    std::string m_name;
};

DLL_POLY_EXPORT std::shared_ptr<Base> makeLeaf(int id, int midVal,
                                               std::string name);

// Non-polymorphic class declared using only <cereal/fwd.hpp>, with
// CEREAL_CLASS_VERSION defined exclusively in dll_polymorphic_lib.cpp.
class DLL_POLY_EXPORT VersionedFwdOnly
{
public:
    VersionedFwdOnly() = default;
    explicit VersionedFwdOnly(int val);

    int value() const { return m_value; }
    std::uint32_t seenVersion() const { return m_seenVersion; }

    void save(cereal::CborOutputArchive &ar, std::uint32_t version) const;
    void load(cereal::CborInputArchive &ar, std::uint32_t version);

private:
    int m_value = 0;
    std::uint32_t m_seenVersion = 0;
};
} // namespace dlltest
