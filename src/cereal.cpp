#include "cereal/details/binding_map.hpp"
#include "cereal/details/static_object.hpp"

#include "cereal/archives/cbor.hpp"

namespace cereal
{
namespace detail
{

template <class T>
T &StaticObject<T>::createShared()
{
    static T t;
    return t;
}

template PolymorphicCasters &StaticObject<PolymorphicCasters>::createShared();

template PolymorphicAliases &StaticObject<PolymorphicAliases>::createShared();

template Versions &StaticObject<Versions>::createShared();

template OutputBindingMap<CborOutputArchive> &
StaticObject<OutputBindingMap<CborOutputArchive>>::createShared();

template InputBindingMap<CborInputArchive> &
StaticObject<InputBindingMap<CborInputArchive>>::createShared();
} // namespace detail
} // namespace cereal
