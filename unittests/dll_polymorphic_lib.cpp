#include "dll_polymorphic_lib.hpp"

#include <cereal/archives/cbor.hpp>
#include <cereal/types/base_class.hpp>
#include <cereal/types/memory.hpp>
#include <cereal/types/polymorphic.hpp>
#include <cereal/types/string.hpp>

namespace dlltest
{
Base::Base(int id) : m_id(id) {}

void Base::save(cereal::CborOutputArchive &ar) const
{
    ar(cereal::make_nvp("id", m_id));
}

void Base::load(cereal::CborInputArchive &ar)
{
    ar(cereal::make_nvp("id", m_id));
}

Mid::Mid(int id, int midVal) : Base(id), m_midVal(midVal) {}

void Mid::save(cereal::CborOutputArchive &ar) const
{
    ar(cereal::make_nvp("base", cereal::base_class<Base>(this)),
       cereal::make_nvp("midVal", m_midVal));
}

void Mid::load(cereal::CborInputArchive &ar)
{
    ar(cereal::make_nvp("base", cereal::base_class<Base>(this)),
       cereal::make_nvp("midVal", m_midVal));
}

Leaf::Leaf(int id, int midVal, std::string name)
    : Mid(id, midVal), m_name(std::move(name))
{
}

std::string Leaf::kind() const
{
    return "Leaf";
}

void Leaf::save(cereal::CborOutputArchive &ar) const
{
    ar(cereal::make_nvp("mid", cereal::base_class<Mid>(this)),
       cereal::make_nvp("name", m_name));
}

void Leaf::load(cereal::CborInputArchive &ar)
{
    ar(cereal::make_nvp("mid", cereal::base_class<Mid>(this)),
       cereal::make_nvp("name", m_name));
}

std::shared_ptr<Base> makeLeaf(int id, int midVal, std::string name)
{
    return std::make_shared<Leaf>(id, midVal, std::move(name));
}
} // namespace dlltest

CEREAL_REGISTER_TYPE_WITH_NAME(dlltest::Leaf, "dlltest::LeafNew")
CEREAL_REGISTER_TYPE_ALIAS(dlltest::Leaf, "dlltest::LeafOld")
CEREAL_REGISTER_POLYMORPHIC_RELATION(dlltest::Base, dlltest::Mid)
CEREAL_REGISTER_POLYMORPHIC_RELATION(dlltest::Mid, dlltest::Leaf)
