/**
 * Copyright © 2026 Zen Shawn. All rights reserved.
 *
 * @file cereal.cpp
 * @brief Centralized thread-safe registries for polymorphic casting, type
 * bindings, aliases, and class versions.
 */
#include "cereal/details/helpers.hpp"
#include "cereal/details/polymorphic_impl.hpp"
#include "cereal/details/util.hpp"

#include <limits>
#include <map>
#include <mutex>
#include <shared_mutex>
#include <stack>
#include <string>
#include <string_view>
#include <typeindex>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace cereal::detail
{
namespace
{
struct StringHash
{
    using is_transparent = void;

    std::size_t operator()(std::string_view sv) const noexcept
    {
        return std::hash<std::string_view>{}(sv);
    }

    std::size_t operator()(std::string const &s) const noexcept
    {
        return std::hash<std::string_view>{}(s);
    }

    std::size_t operator()(char const *s) const noexcept
    {
        return std::hash<std::string_view>{}(s);
    }
};

struct CasterRegistry
{
    using DerivedMap =
        std::unordered_map<std::type_index,
                           std::vector<PolymorphicCaster const *>>;

    std::shared_mutex mutex;
    std::unordered_map<std::type_index, DerivedMap> map;
    std::multimap<std::type_index, std::type_index> reverseMap;
};

struct BindingRegistry
{
    std::shared_mutex mutex;
    std::unordered_map<std::type_index, PolySaveFn> outputMap;
    std::unordered_map<std::string, PolyLoadFn, StringHash, std::equal_to<>>
        inputMap;
    std::unordered_map<std::string, std::string, StringHash, std::equal_to<>>
        aliasMap;
};

struct VersionRegistry
{
    std::shared_mutex mutex;
    std::unordered_map<std::type_index, std::uint32_t> map;
};

CasterRegistry &casterRegistry()
{
    static CasterRegistry instance;
    return instance;
}

BindingRegistry &bindingRegistry()
{
    static BindingRegistry instance;
    return instance;
}

VersionRegistry &versionRegistry()
{
    static VersionRegistry instance;
    return instance;
}

#if CEREAL_THREAD_SAFE
using ReadLock = std::shared_lock<std::shared_mutex>;
using WriteLock = std::unique_lock<std::shared_mutex>;
#else
struct NoopLock
{
    explicit NoopLock(std::shared_mutex &) noexcept {}
};
using ReadLock = NoopLock;
using WriteLock = NoopLock;
#endif

[[noreturn]] void throwUnregisteredCast(char const *op,
                                        std::type_index baseType,
                                        std::type_index derivedType)
{
    throw Exception(
        std::string("Trying to ") + op +
        " a registered polymorphic type with an unregistered polymorphic "
        "cast.\nCould not find a path to a base class (" +
        util::demangle(baseType.name()) +
        ") for type: " + util::demangle(derivedType.name()) +
        "\nMake sure you either serialize the base class via cereal::base_class "
        "or manually register the association with "
        "CEREAL_REGISTER_POLYMORPHIC_RELATION.");
}

std::vector<PolymorphicCaster const *> const *
lookupCasterChainLocked(CasterRegistry const &reg, std::type_index baseType,
                        std::type_index derivedType)
{
    auto const baseIt = reg.map.find(baseType);
    if (baseIt == reg.map.end()) {
        return nullptr;
    }
    auto const derivedIt = baseIt->second.find(derivedType);
    if (derivedIt == baseIt->second.end()) {
        return nullptr;
    }
    return &derivedIt->second;
}
} // namespace

void registerClassVersion(std::type_index type, std::uint32_t version)
{
    auto &reg = versionRegistry();
    WriteLock lock(reg.mutex);
    reg.map.emplace(type, version);
}

std::uint32_t lookupClassVersion(std::type_index type,
                                 std::uint32_t defaultVersion)
{
    auto &reg = versionRegistry();
    ReadLock lock(reg.mutex);
    auto const it = reg.map.find(type);
    return it != reg.map.end() ? it->second : defaultVersion;
}

void registerPolymorphicCaster(std::type_index baseKey,
                               std::type_index derivedKey,
                               PolymorphicCaster const *caster)
{
    auto &reg = casterRegistry();
    WriteLock lock(reg.mutex);

    auto &directVec = reg.map[baseKey][derivedKey];
    if (directVec.size() == 1 && directVec.front() == caster) {
        return;
    }
    directVec.clear();
    directVec.push_back(caster);
    reg.reverseMap.emplace(derivedKey, baseKey);

    auto checkRelation = [&](std::type_index parentInfo,
                             std::type_index childInfo)
        -> std::pair<std::size_t,
                     std::vector<PolymorphicCaster const *> const *> {
        auto const *path = lookupCasterChainLocked(reg, parentInfo, childInfo);
        if (path != nullptr) {
            return {path->size(), path};
        }
        return {(std::numeric_limits<std::size_t>::max)(), nullptr};
    };

    std::stack<std::type_index> parentStack;
    std::vector<std::type_index> dirtySet;
    std::unordered_set<std::type_index> processedParents;

    auto isDirty = [&](std::type_index c) {
        for (auto const &item : dirtySet) {
            if (item == c) {
                return true;
            }
        }
        return false;
    };

    parentStack.push(baseKey);
    dirtySet.push_back(derivedKey);

    while (!parentStack.empty()) {
        using Relations = std::unordered_multimap<
            std::type_index,
            std::pair<std::type_index, std::vector<PolymorphicCaster const *>>>;
        Relations unregisteredRelations;

        std::type_index const parent = parentStack.top();
        parentStack.pop();

        for (auto const &[child, unusedVec] : reg.map[parent]) {
            (void)unusedVec;
            if (!isDirty(child) || reg.map.count(child) == 0) {
                continue;
            }
            auto const parentChildPath = checkRelation(parent, child);

            for (auto const &[finalChild, unusedFinal] : reg.map[child]) {
                (void)unusedFinal;
                auto const parentFinalPath = checkRelation(parent, finalChild);
                auto const childFinalPath = checkRelation(child, finalChild);
                std::size_t const newLength = 1u + parentChildPath.first;

                if (newLength >= parentFinalPath.first) {
                    continue;
                }

                std::vector<PolymorphicCaster const *> path =
                    *parentChildPath.second;
                path.insert(path.end(), childFinalPath.second->begin(),
                            childFinalPath.second->end());

                auto [first, last] = unregisteredRelations.equal_range(parent);
                auto it = first;
                for (; it != last; ++it) {
                    if (it->second.first == finalChild) {
                        break;
                    }
                }
                if (it != last) {
                    if (it->second.second.size() <= newLength) {
                        continue;
                    }
                    it->second.second = std::move(path);
                }
                else {
                    unregisteredRelations.emplace(
                        parent, std::pair{finalChild, std::move(path)});
                }
            }
        }

        for (auto const &[p, rel] : unregisteredRelations) {
            reg.map[p][rel.first] = rel.second;
            reg.reverseMap.emplace(rel.first, p);
        }

        dirtySet.push_back(parent);

        auto [pFirst, pLast] = reg.reverseMap.equal_range(parent);
        for (auto pIt = pFirst; pIt != pLast; ++pIt) {
            std::type_index const pParent = pIt->second;
            if (processedParents.insert(pParent).second) {
                parentStack.push(pParent);
            }
        }
    }
}

void const *downcastPolymorphic(void const *ptr, std::type_index baseType,
                                std::type_index derivedType)
{
    if (baseType == derivedType) {
        return ptr;
    }

    auto &reg = casterRegistry();
    ReadLock lock(reg.mutex);
    auto const *mapping = lookupCasterChainLocked(reg, baseType, derivedType);
    if (mapping == nullptr) {
        throwUnregisteredCast("save", baseType, derivedType);
    }

    void const *cur = ptr;
    for (auto const *caster : *mapping) {
        cur = caster->downcast(cur);
    }
    return cur;
}

std::shared_ptr<void> upcastPolymorphicShared(std::shared_ptr<void> const &ptr,
                                              std::type_index baseType,
                                              std::type_index derivedType)
{
    if (baseType == derivedType) {
        return ptr;
    }

    auto &reg = casterRegistry();
    ReadLock lock(reg.mutex);
    auto const *mapping = lookupCasterChainLocked(reg, baseType, derivedType);
    if (mapping == nullptr) {
        throwUnregisteredCast("load", baseType, derivedType);
    }

    std::shared_ptr<void> cur = ptr;
    for (auto it = mapping->rbegin(); it != mapping->rend(); ++it) {
        cur = (*it)->upcast(cur);
    }
    return cur;
}

void registerPolymorphicType(std::type_index type, std::string_view name,
                             PolySaveFn saveFn, PolyLoadFn loadFn)
{
    auto &reg = bindingRegistry();
    WriteLock lock(reg.mutex);
    if (saveFn != nullptr) {
        reg.outputMap.try_emplace(type, saveFn);
    }
    if (loadFn != nullptr) {
        reg.inputMap.try_emplace(std::string(name), loadFn);
    }
}

void registerPolymorphicAlias(std::string_view alias,
                              std::string_view canonicalName)
{
    auto &reg = bindingRegistry();
    WriteLock lock(reg.mutex);
    reg.aliasMap.try_emplace(std::string(alias), std::string(canonicalName));
}

PolySaveFn findPolymorphicSaver(std::type_index dynamicType)
{
    auto &reg = bindingRegistry();
    ReadLock lock(reg.mutex);
    auto const it = reg.outputMap.find(dynamicType);
    if (it == reg.outputMap.end() || it->second == nullptr) {
        throw Exception(
            "Trying to save an unregistered polymorphic type (" +
            util::demangle(dynamicType.name()) +
            ").\nMake sure your type is registered with CEREAL_REGISTER_TYPE.");
    }
    return it->second;
}

PolyLoadFn resolvePolymorphicLoader(CborInputArchive &ar, std::uint32_t nameid)
{
    std::string loadedName;
    std::string_view lookupName;
    if (nameid & msb_32bit) {
        ar(make_nvp("polymorphic_name", loadedName));
        ar.registerPolymorphicName(nameid, loadedName);
        lookupName = loadedName;
    }
    else {
        lookupName = ar.getPolymorphicName(nameid);
    }

    auto &reg = bindingRegistry();
    ReadLock lock(reg.mutex);
    auto it = reg.inputMap.find(lookupName);
    if (it == reg.inputMap.end()) {
        auto const aliasIt = reg.aliasMap.find(lookupName);
        if (aliasIt != reg.aliasMap.end()) {
            it = reg.inputMap.find(aliasIt->second);
        }
    }
    if (it == reg.inputMap.end() || it->second == nullptr) {
        throw Exception(
            "Trying to load an unregistered polymorphic type (" +
            std::string(lookupName) +
            ").\nMake sure your type is registered with CEREAL_REGISTER_TYPE.");
    }
    return it->second;
}

void writePolymorphicMetadata(CborOutputArchive &ar, char const *name)
{
    std::uint32_t const id = ar.registerPolymorphicType(name);
    ar(make_nvp("polymorphic_id", id));
    if (id & msb_32bit) {
        std::string_view const nameView =
            name ? std::string_view(name) : std::string_view{};
        ar(make_nvp("polymorphic_name", nameView));
    }
}
} // namespace cereal::detail
