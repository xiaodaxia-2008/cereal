/**
 * Copyright © 2026 Zen Shawn. All rights reserved.
 *
 * @file CborArchive.hpp
 * @author Zen Shawn
 * @email xiaozisheng2008@hotmail.com
 * @date 16:50:00, June 04, 2026
 */
#ifndef CEREAL_ARCHIVES_CBOR_HPP_
#define CEREAL_ARCHIVES_CBOR_HPP_

#include "cereal/cereal.hpp"
#include "cereal/details/util.hpp"
#include "cereal/export.hpp"

#include <cmath>
#include <cstring>
#include <istream>
#include <limits>
#include <memory>
#include <ostream>
#include <sstream>
#include <stack>
#include <string>
#include <valarray>
#include <vector>

namespace cereal
{
namespace detail
{

// ============================================================================
// CBOR low-level constants and helper functions
// ============================================================================
struct CborNode
{
    enum Type : uint8_t
    {
        Null,
        Bool,
        Int,
        Uint,
        Float,
        Text,
        Bytes,
        Array,
        Map
    };

    Type type = Null;

    bool b = false;
    int64_t i = 0;
    uint64_t u = 0;
    double d = 0.0;
    std::string s;
    std::vector<uint8_t> bin;

    std::vector<CborNode> arr;
    std::vector<std::pair<std::string, CborNode>> obj;

    CborNode() = default;

    explicit CborNode(bool v) : type(Bool), b(v)
    {
    }

    explicit CborNode(int64_t v) : type(Int), i(v)
    {
    }

    explicit CborNode(uint64_t v) : type(Uint), u(v)
    {
    }

    explicit CborNode(double v) : type(Float), d(v)
    {
    }

    explicit CborNode(std::string v) : type(Text), s(std::move(v))
    {
    }

    explicit CborNode(std::vector<uint8_t> v) : type(Bytes), bin(std::move(v))
    {
    }

    bool isNull() const
    {
        return type == Null;
    }
};

// Read shift-based big endian values
} // namespace detail

// ============================================================================
// CborOutputArchive
// ============================================================================
class CborOutputArchive : public OutputArchive<CborOutputArchive>
{
    enum class NodeType
    {
        StartObject,
        InObject,
        StartArray,
        InArray
    };

public:
    class Options
    {
    public:
        static Options Default()
        {
            return Options();
        }

    private:
        friend class CborOutputArchive;
    };

    CEREAL_EXPORT CborOutputArchive(std::ostream &stream,
                                    Options const & = Options::Default());

    CEREAL_EXPORT ~CborOutputArchive() CEREAL_NOEXCEPT;

    CEREAL_EXPORT void saveBinaryValue(const void *data, size_t size);

    CEREAL_EXPORT void saveBinaryValue(const void *data, size_t size,
                                       const char *name);

    CEREAL_EXPORT void startNode();

    CEREAL_EXPORT void finishNode();

    void setNextName(const char *name)
    {
        itsNextName = name;
    }

    CEREAL_EXPORT void saveValue(bool b);

    CEREAL_EXPORT void saveValue(int i);

    CEREAL_EXPORT void saveValue(unsigned u);

    CEREAL_EXPORT void saveValue(int64_t i64);

    CEREAL_EXPORT void saveValue(uint64_t u64);

    CEREAL_EXPORT void saveValue(double d);

    CEREAL_EXPORT void saveValue(std::string const &s);

    template <class CharT, class Traits, class Alloc>
        requires(!std::is_same_v<CharT, char>)
    void saveValue(std::basic_string<CharT, Traits, Alloc> const &s)
    {
        saveBinaryValue(s.data(), s.size() * sizeof(CharT));
    }

    CEREAL_EXPORT void saveValue(char const *s);

    CEREAL_EXPORT void saveValue(std::nullptr_t);

    template <class T>
    inline typename std::enable_if<!std::is_same<T, int64_t>::value &&
                                       std::is_same<T, long long>::value,
                                   void>::type
    saveValue(T val)
    {
        saveInt(static_cast<int64_t>(val));
    }

    template <class T>
    inline
        typename std::enable_if<!std::is_same<T, uint64_t>::value &&
                                    std::is_same<T, unsigned long long>::value,
                                void>::type
        saveValue(T val)
    {
        saveUint(static_cast<uint64_t>(val));
    }

private:
    CEREAL_EXPORT void saveInt(int64_t val);

    CEREAL_EXPORT void saveUint(uint64_t val);

    template <class T,
              traits::EnableIf<sizeof(T) == sizeof(std::int32_t),
                               std::is_signed<T>::value> = traits::sfinae>
    inline void saveLong(T l)
    {
        saveValue(static_cast<std::int32_t>(l));
    }

    template <class T,
              traits::EnableIf<sizeof(T) != sizeof(std::int32_t),
                               std::is_signed<T>::value> = traits::sfinae>
    inline void saveLong(T l)
    {
        saveValue(static_cast<std::int64_t>(l));
    }

    template <class T,
              traits::EnableIf<sizeof(T) == sizeof(std::int32_t),
                               std::is_unsigned<T>::value> = traits::sfinae>
    inline void saveLong(T lu)
    {
        saveValue(static_cast<std::uint32_t>(lu));
    }

    template <class T,
              traits::EnableIf<sizeof(T) != sizeof(std::int32_t),
                               std::is_unsigned<T>::value> = traits::sfinae>
    inline void saveLong(T lu)
    {
        saveValue(static_cast<std::uint64_t>(lu));
    }

public:
#if defined(_MSC_VER) && _MSC_VER < 1916
    void saveValue(unsigned long lu)
    {
        saveLong(lu);
    };
#else
    template <class T, traits::EnableIf<std::is_same<T, long>::value,
                                        !std::is_same<T, int>::value,
                                        !std::is_same<T, std::int64_t>::value> =
                           traits::sfinae>
    inline void saveValue(T t)
    {
        saveLong(t);
    }

    template <class T,
              traits::EnableIf<std::is_same<T, unsigned long>::value,
                               !std::is_same<T, unsigned>::value,
                               !std::is_same<T, std::uint64_t>::value> =
                  traits::sfinae>
    inline void saveValue(T t)
    {
        saveLong(t);
    }
#endif

    template <class T,
              traits::EnableIf<
                  std::is_arithmetic<T>::value, !std::is_same<T, long>::value,
                  !std::is_same<T, unsigned long>::value,
                  !std::is_same<T, std::int64_t>::value,
                  !std::is_same<T, std::uint64_t>::value,
                  !std::is_same<T, long long>::value,
                  !std::is_same<T, unsigned long long>::value,
                  (sizeof(T) >= sizeof(long double) ||
                   sizeof(T) >= sizeof(long long))> = traits::sfinae>
    inline void saveValue(T const &t)
    {
        std::stringstream ss;
        ss.precision(std::numeric_limits<long double>::max_digits10);
        ss << t;
        saveValue(ss.str());
    }

    CEREAL_EXPORT void writeName();

    CEREAL_EXPORT void makeArray();

private:
    CEREAL_EXPORT void ensureCapacity(size_t additional);

    std::ostream &itsStream;
    std::string itsBuffer;
    size_t itsPos;
    std::stack<NodeType> itsNodeStack;
    std::stack<uint32_t> itsNameCounter;
    char const *itsNextName;
};

// ============================================================================
// CborInputArchive
// ============================================================================
class CborInputArchive : public InputArchive<CborInputArchive>
{
public:
    CEREAL_EXPORT CborInputArchive(std::istream &stream);

    ~CborInputArchive() CEREAL_NOEXCEPT = default;

    //! Configures how missing keys are handled during deserialization.
    /*! The default policy is to silently ignore keys present in the
        serialized type but missing from the CBOR input (the corresponding
        member keeps its default value). Pass @c false to make a missing key
        throw a cereal::Exception instead.
        @param ignore If true (the default), silently skip missing keys */
    void setIgnoreMissingKeys(bool ignore)
    {
        m_ignoreMissingKeys = ignore;
    }

    //! Returns the current "ignore missing keys" policy.
    bool shouldIgnoreMissingKeys() const
    {
        return m_ignoreMissingKeys;
    }

    //! Returns true if the given key exists in the current CBOR map node.
    //! Used to implement ignore-missing-key behaviour for NVPs.
    CEREAL_EXPORT bool hasName(const char *name) const;

    CEREAL_EXPORT void loadBinaryValue(void *data, size_t size);

    CEREAL_EXPORT void loadBinaryValue(void *data, size_t size,
                                       const char *name);

    class Iterator
    {
    public:
        struct ObjectTag
        {
        };

        struct ArrayTag
        {
        };

        struct MissingTag
        {
        };

        Iterator()
            : itsParent(nullptr), itsIndex(0), itsSize(0), itsIsMissing(false)
        {
        }

        Iterator(detail::CborNode *parent, ObjectTag)
            : itsParent(parent), itsIndex(0), itsIsMissing(false)
        {
            if (parent->type == detail::CborNode::Map) {
                itsKeys.reserve(parent->obj.size());
                for (auto &[k, v] : parent->obj) {
                    itsKeys.push_back(k);
                }
                itsSize = itsKeys.size();
            }
        }

        Iterator(detail::CborNode *parent, ArrayTag)
            : itsParent(parent), itsIndex(0), itsIsMissing(false)
        {
            if (parent->type == detail::CborNode::Array) {
                itsSize = parent->arr.size();
            }
        }

        Iterator(std::nullptr_t, MissingTag)
            : itsParent(nullptr), itsIndex(0), itsSize(0), itsIsMissing(true)
        {
        }

        bool isMissing() const
        {
            return itsIsMissing;
        }

        size_t size() const
        {
            return itsSize;
        }

        Iterator &operator++()
        {
            if (itsIsMissing) {
                return *this;
            }
            ++itsIndex;
            return *this;
        }

        const detail::CborNode &value() const
        {
            if (itsIsMissing) {
                static const detail::CborNode dummyNode;
                return dummyNode;
            }
            if (itsIndex >= itsSize) {
                throw Exception("No more objects in CBOR input");
            }

            if (itsParent->type == detail::CborNode::Array) {
                return itsParent->arr[itsIndex];
            }
            else {
                return itsParent->obj[itsIndex].second;
            }
        }

        detail::CborNode &mutableValue()
        {
            if (itsIsMissing) {
                static detail::CborNode dummyNode;
                return dummyNode;
            }
            if (itsIndex >= itsSize) {
                throw Exception("No more objects in CBOR input");
            }

            if (itsParent->type == detail::CborNode::Array) {
                return itsParent->arr[itsIndex];
            }
            else {
                return itsParent->obj[itsIndex].second;
            }
        }

        const char *name() const
        {
            if (itsIsMissing) {
                return nullptr;
            }
            if (itsParent->type == detail::CborNode::Map &&
                itsIndex < itsKeys.size())
            {
                return itsKeys[itsIndex].c_str();
            }
            return nullptr;
        }

        inline bool search(const char *searchName)
        {
            if (itsIsMissing) {
                return false;
            }
            if (itsParent->type == detail::CborNode::Map) {
                const auto len = std::strlen(searchName);
                for (size_t i = 0; i < itsKeys.size(); ++i) {
                    const auto &key = itsKeys[i];
                    if (key.size() == len &&
                        std::strncmp(searchName, key.data(), len) == 0)
                    {
                        itsIndex = i;
                        return true;
                    }
                }
            }
            return false;
        }

        inline bool hasName(const char *searchName) const
        {
            if (itsIsMissing) {
                return false;
            }
            if (itsParent->type == detail::CborNode::Map) {
                const auto len = std::strlen(searchName);
                for (const auto &key : itsKeys) {
                    if (key.size() == len &&
                        std::strncmp(searchName, key.data(), len) == 0)
                    {
                        return true;
                    }
                }
            }
            return false;
        }

    private:
        detail::CborNode *itsParent;
        std::vector<std::string> itsKeys;
        size_t itsIndex;
        size_t itsSize;
        bool itsIsMissing;
    };

    CEREAL_EXPORT void search();

    CEREAL_EXPORT void startNode();

    CEREAL_EXPORT void finishNode();

    const char *getNodeName() const
    {
        return itsIteratorStack.back().name();
    }

    void setNextName(const char *name)
    {
        itsNextName = name;
    }

    template <class T,
              traits::EnableIf<std::is_signed<T>::value,
                               sizeof(T) < sizeof(int64_t)> = traits::sfinae>
    inline void loadValue(T &val)
    {
        search();
        if (itsKeyNotFound) {
            itsKeyNotFound = false;
            return;
        }
        val = static_cast<T>(readNumber());
        ++itsIteratorStack.back();
    }

    template <class T,
              traits::EnableIf<std::is_unsigned<T>::value,
                               sizeof(T) < sizeof(uint64_t),
                               !std::is_same<bool, T>::value> = traits::sfinae>
    inline void loadValue(T &val)
    {
        search();
        if (itsKeyNotFound) {
            itsKeyNotFound = false;
            return;
        }
        val = static_cast<T>(readNumber());
        ++itsIteratorStack.back();
    }

    CEREAL_EXPORT void loadValue(bool &val);

    CEREAL_EXPORT void loadValue(int64_t &val);

    CEREAL_EXPORT void loadValue(uint64_t &val);

    CEREAL_EXPORT void loadValue(float &val);

    CEREAL_EXPORT void loadValue(double &val);

    CEREAL_EXPORT void loadValue(std::string &val);

    template <class CharT, class Traits, class Alloc,
              typename std::enable_if<!std::is_same<CharT, char>::value,
                                      int>::type = 0>
    void loadValue(std::basic_string<CharT, Traits, Alloc> &val)
    {
        search();
        if (itsKeyNotFound) {
            itsKeyNotFound = false;
            return;
        }
        auto &v = itsIteratorStack.back().value();
        if (v.type != detail::CborNode::Bytes) {
            throw Exception("Expected CBOR byte string for wide string");
        }
        val.resize(v.bin.size() / sizeof(CharT));
        if (v.bin.size() > 0) {
            std::memcpy(const_cast<CharT *>(val.data()), v.bin.data(),
                        v.bin.size());
        }
        ++itsIteratorStack.back();
    }

    CEREAL_EXPORT void loadValue(std::nullptr_t &);

    template <class T>
    inline typename std::enable_if<!std::is_same<T, int64_t>::value &&
                                       std::is_same<T, long long>::value,
                                   void>::type
    loadValue(T &val)
    {
        search();
        if (itsKeyNotFound) {
            itsKeyNotFound = false;
            return;
        }
        val = static_cast<T>(readInt());
        ++itsIteratorStack.back();
    }

    template <class T>
    inline
        typename std::enable_if<!std::is_same<T, uint64_t>::value &&
                                    std::is_same<T, unsigned long long>::value,
                                void>::type
        loadValue(T &val)
    {
        search();
        if (itsKeyNotFound) {
            itsKeyNotFound = false;
            return;
        }
        val = static_cast<T>(readUint());
        ++itsIteratorStack.back();
    }

#ifndef _MSC_VER
private:
    template <class T>
    inline typename std::enable_if<sizeof(T) == sizeof(std::int32_t) &&
                                       std::is_signed<T>::value,
                                   void>::type
    loadLong(T &l)
    {
        loadValue(reinterpret_cast<std::int32_t &>(l));
    }

    template <class T>
    inline typename std::enable_if<sizeof(T) == sizeof(std::int64_t) &&
                                       std::is_signed<T>::value,
                                   void>::type
    loadLong(T &l)
    {
        loadValue(reinterpret_cast<std::int64_t &>(l));
    }

    template <class T>
    inline typename std::enable_if<sizeof(T) == sizeof(std::uint32_t) &&
                                       !std::is_signed<T>::value,
                                   void>::type
    loadLong(T &lu)
    {
        loadValue(reinterpret_cast<std::uint32_t &>(lu));
    }

    template <class T>
    inline typename std::enable_if<sizeof(T) == sizeof(std::uint64_t) &&
                                       !std::is_signed<T>::value,
                                   void>::type
    loadLong(T &lu)
    {
        loadValue(reinterpret_cast<std::uint64_t &>(lu));
    }

public:
    template <class T>
    inline typename std::enable_if<std::is_same<T, long>::value &&
                                       sizeof(T) >= sizeof(std::int64_t) &&
                                       !std::is_same<T, std::int64_t>::value,
                                   void>::type
    loadValue(T &t)
    {
        loadLong(t);
    }

    template <class T>
    inline typename std::enable_if<std::is_same<T, unsigned long>::value &&
                                       sizeof(T) >= sizeof(std::uint64_t) &&
                                       !std::is_same<T, std::uint64_t>::value,
                                   void>::type
    loadValue(T &t)
    {
        loadLong(t);
    }
#endif

private:
    CEREAL_EXPORT double readNumber();

    CEREAL_EXPORT int64_t readInt();

    CEREAL_EXPORT uint64_t readUint();

    void stringToNumber(std::string const &str, long long &val)
    {
        val = std::stoll(str);
    }

    void stringToNumber(std::string const &str, unsigned long long &val)
    {
        val = std::stoull(str);
    }

    void stringToNumber(std::string const &str, long double &val)
    {
        val = std::stold(str);
    }

public:
    template <class T,
              traits::EnableIf<
                  std::is_arithmetic<T>::value, !std::is_same<T, long>::value,
                  !std::is_same<T, unsigned long>::value,
                  !std::is_same<T, std::int64_t>::value,
                  !std::is_same<T, std::uint64_t>::value,
                  !std::is_same<T, long long>::value,
                  !std::is_same<T, unsigned long long>::value,
                  (sizeof(T) >= sizeof(long double) ||
                   sizeof(T) >= sizeof(long long))> = traits::sfinae>
    inline void loadValue(T &val)
    {
        search();
        if (itsKeyNotFound) {
            itsKeyNotFound = false;
            return;
        }
        std::string encoded;
        loadValue(encoded);
        stringToNumber(encoded, val);
    }

    CEREAL_EXPORT void loadSize(size_type &size);

private:
    const char *itsNextName;
    detail::CborNode itsRoot;
    std::vector<Iterator> itsIteratorStack;
    bool itsKeyNotFound;
    bool m_ignoreMissingKeys =
        true; //!< If true, silently skip missing keys (default preserves prior
              //!< "ignore" semantics)
};

// ============================================================================
// Prologues/Epilogues for CborArchive
// ============================================================================
template <class T>
inline void prologue(CborOutputArchive &, NameValuePair<T> const &)
{
}

template <class T>
inline void prologue(CborInputArchive &, NameValuePair<T> const &)
{
}

template <class T>
inline void epilogue(CborOutputArchive &, NameValuePair<T> const &)
{
}

template <class T>
inline void epilogue(CborInputArchive &, NameValuePair<T> const &)
{
}

template <class T>
inline void prologue(CborOutputArchive &, DeferredData<T> const &)
{
}

template <class T>
inline void prologue(CborInputArchive &, DeferredData<T> const &)
{
}

template <class T>
inline void epilogue(CborOutputArchive &, DeferredData<T> const &)
{
}

template <class T>
inline void epilogue(CborInputArchive &, DeferredData<T> const &)
{
}

template <class T>
inline void prologue(CborOutputArchive &ar, SizeTag<T> const &)
{
    ar.makeArray();
}

template <class T>
inline void prologue(CborInputArchive &, SizeTag<T> const &)
{
}

template <class T>
inline void epilogue(CborOutputArchive &, SizeTag<T> const &)
{
}

template <class T>
inline void epilogue(CborInputArchive &, SizeTag<T> const &)
{
}

template <class T,
          traits::EnableIf<!std::is_arithmetic<T>::value,
                           !traits::has_minimal_base_class_serialization<
                               T, traits::has_minimal_output_serialization,
                               CborOutputArchive>::value,
                           !traits::has_minimal_output_serialization<
                               T, CborOutputArchive>::value> = traits::sfinae>
inline void prologue(CborOutputArchive &ar, T const &)
{
    ar.startNode();
}

template <class T,
          traits::EnableIf<!std::is_arithmetic<T>::value,
                           !traits::has_minimal_base_class_serialization<
                               T, traits::has_minimal_input_serialization,
                               CborInputArchive>::value,
                           !traits::has_minimal_input_serialization<
                               T, CborInputArchive>::value> = traits::sfinae>
inline void prologue(CborInputArchive &ar, T const &)
{
    ar.startNode();
}

template <class T,
          traits::EnableIf<!std::is_arithmetic<T>::value,
                           !traits::has_minimal_base_class_serialization<
                               T, traits::has_minimal_output_serialization,
                               CborOutputArchive>::value,
                           !traits::has_minimal_output_serialization<
                               T, CborOutputArchive>::value> = traits::sfinae>
inline void epilogue(CborOutputArchive &ar, T const &)
{
    ar.finishNode();
}

template <class T,
          traits::EnableIf<!std::is_arithmetic<T>::value,
                           !traits::has_minimal_base_class_serialization<
                               T, traits::has_minimal_input_serialization,
                               CborInputArchive>::value,
                           !traits::has_minimal_input_serialization<
                               T, CborInputArchive>::value> = traits::sfinae>
inline void epilogue(CborInputArchive &ar, T const &)
{
    ar.finishNode();
}

inline void prologue(CborOutputArchive &ar, std::nullptr_t const &)
{
    ar.writeName();
}

inline void prologue(CborInputArchive &, std::nullptr_t const &)
{
}

inline void epilogue(CborOutputArchive &, std::nullptr_t const &)
{
}

inline void epilogue(CborInputArchive &, std::nullptr_t const &)
{
}

template <class T,
          traits::EnableIf<std::is_arithmetic<T>::value> = traits::sfinae>
inline void prologue(CborOutputArchive &ar, T const &)
{
    ar.writeName();
}

template <class T,
          traits::EnableIf<std::is_arithmetic<T>::value> = traits::sfinae>
inline void prologue(CborInputArchive &, T const &)
{
}

template <class T,
          traits::EnableIf<std::is_arithmetic<T>::value> = traits::sfinae>
inline void epilogue(CborOutputArchive &, T const &)
{
}

template <class T,
          traits::EnableIf<std::is_arithmetic<T>::value> = traits::sfinae>
inline void epilogue(CborInputArchive &, T const &)
{
}

template <class CharT, class Traits, class Alloc>
inline void prologue(CborOutputArchive &ar,
                     std::basic_string<CharT, Traits, Alloc> const &)
{
    ar.writeName();
}

template <class CharT, class Traits, class Alloc>
inline void prologue(CborInputArchive &,
                     std::basic_string<CharT, Traits, Alloc> const &)
{
}

template <class CharT, class Traits, class Alloc>
inline void epilogue(CborOutputArchive &,
                     std::basic_string<CharT, Traits, Alloc> const &)
{
}

template <class CharT, class Traits, class Alloc>
inline void epilogue(CborInputArchive &,
                     std::basic_string<CharT, Traits, Alloc> const &)
{
}

// ============================================================================
// Prologue / Epilogue for BinaryData
// These override the generic non-arithmetic catch-all so that BinaryData is
// treated as a leaf value (byte string), not as a map/array node.
// ============================================================================
template <class T>
inline void prologue(CborOutputArchive &ar, BinaryData<T> const &)
{
    ar.writeName();
}

template <class T>
inline void prologue(CborInputArchive &, BinaryData<T> const &)
{
}

template <class T>
inline void epilogue(CborOutputArchive &, BinaryData<T> const &)
{
}

template <class T>
inline void epilogue(CborInputArchive &, BinaryData<T> const &)
{
}

// ============================================================================
// Cereal Serialization functions
// ============================================================================
template <class T>
inline void CEREAL_SAVE_FUNCTION_NAME(CborOutputArchive &ar,
                                      NameValuePair<T> const &t)
{
    ar.setNextName(t.name);
    ar(t.value);
}

template <class T>
inline void CEREAL_LOAD_FUNCTION_NAME(CborInputArchive &ar, NameValuePair<T> &t)
{
    // Skip completely when ignoring missing keys and the key is absent -
    // leave t.value untouched.  When the user has opted into throwing on
    // missing keys, fall through and let search() raise.
    if (ar.shouldIgnoreMissingKeys() && !ar.hasName(t.name)) {
        return;
    }
    ar.setNextName(t.name);
    ar(t.value);
}

inline void CEREAL_SAVE_FUNCTION_NAME(CborOutputArchive &ar,
                                      std::nullptr_t const &t)
{
    ar.saveValue(t);
}

inline void CEREAL_LOAD_FUNCTION_NAME(CborInputArchive &ar, std::nullptr_t &t)
{
    ar.loadValue(t);
}

//! Save raw binary data as a CBOR byte string.
template <class T>
inline void CEREAL_SAVE_FUNCTION_NAME(CborOutputArchive &ar,
                                      BinaryData<T> const &bd)
{
    ar.saveBinaryValue(bd.data, static_cast<size_t>(bd.size));
}

//! Load raw binary data from a CBOR byte string.
template <class T>
inline void CEREAL_LOAD_FUNCTION_NAME(CborInputArchive &ar, BinaryData<T> &bd)
{
    ar.loadBinaryValue(bd.data, static_cast<size_t>(bd.size));
}

template <class T,
          traits::EnableIf<std::is_arithmetic<T>::value> = traits::sfinae>
inline void CEREAL_SAVE_FUNCTION_NAME(CborOutputArchive &ar, T const &t)
{
    ar.saveValue(t);
}

template <class T,
          traits::EnableIf<std::is_arithmetic<T>::value> = traits::sfinae>
inline void CEREAL_LOAD_FUNCTION_NAME(CborInputArchive &ar, T &t)
{
    ar.loadValue(t);
}

template <class CharT, class Traits, class Alloc>
inline void
CEREAL_SAVE_FUNCTION_NAME(CborOutputArchive &ar,
                          std::basic_string<CharT, Traits, Alloc> const &str)
{
    ar.saveValue(str);
}

template <class CharT, class Traits, class Alloc>
inline void
CEREAL_LOAD_FUNCTION_NAME(CborInputArchive &ar,
                          std::basic_string<CharT, Traits, Alloc> &str)
{
    ar.loadValue(str);
}

template <class T>
inline void CEREAL_SAVE_FUNCTION_NAME(CborOutputArchive &ar,
                                      SizeTag<T> const &st)
{
    if constexpr (traits::is_output_serializable<BinaryData<T>,
                                                 CborOutputArchive>::value)
    {
        ar.writeName();
        ar.saveValue(static_cast<uint64_t>(st.size));
    }
}

template <class T>
inline void CEREAL_LOAD_FUNCTION_NAME(CborInputArchive &ar, SizeTag<T> &st)
{
    if constexpr (traits::is_input_serializable<BinaryData<T>,
                                                CborInputArchive>::value)
    {
        uint64_t size;
        ar.loadValue(size);
        st.size = static_cast<size_type>(size);
    }
    else {
        ar.loadSize(st.size);
    }
}

} // namespace cereal

CEREAL_REGISTER_ARCHIVE(cereal::CborInputArchive)
CEREAL_REGISTER_ARCHIVE(cereal::CborOutputArchive)
CEREAL_SETUP_ARCHIVE_TRAITS(cereal::CborInputArchive, cereal::CborOutputArchive)
#endif // CEREAL_ARCHIVES_CBOR_HPP_
