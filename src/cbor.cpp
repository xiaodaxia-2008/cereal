/**
 * Copyright © 2026 Zen Shawn. All rights reserved.
 *
 * @file cbor.cpp
 * @brief High-performance C++23 CBOR encoder and zero-copy cursor decoder.
 */
#include "cereal/archives/cbor.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <istream>
#include <limits>
#include <ostream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace cereal
{
namespace
{
inline constexpr std::size_t kMaxCborDepth = 512;

namespace major
{
inline constexpr std::uint8_t uint = 0;
inline constexpr std::uint8_t nint = 1;
inline constexpr std::uint8_t bstr = 2;
inline constexpr std::uint8_t tstr = 3;
inline constexpr std::uint8_t array = 4;
inline constexpr std::uint8_t map = 5;
inline constexpr std::uint8_t tag = 6;
inline constexpr std::uint8_t simple = 7;
} // namespace major

namespace info
{
inline constexpr std::uint8_t uint8_follows = 24;
inline constexpr std::uint8_t uint16_follows = 25;
inline constexpr std::uint8_t uint32_follows = 26;
inline constexpr std::uint8_t uint64_follows = 27;
inline constexpr std::uint8_t indefinite = 31;
} // namespace info

namespace simple
{
inline constexpr std::uint8_t false_value = 20;
inline constexpr std::uint8_t true_value = 21;
inline constexpr std::uint8_t null_value = 22;
inline constexpr std::uint8_t float16 = 25;
inline constexpr std::uint8_t float32 = 26;
inline constexpr std::uint8_t float64 = 27;
inline constexpr std::uint8_t break_code = 31;
} // namespace simple

struct TransparentStringHash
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

[[nodiscard]] constexpr std::uint8_t
initialByte(std::uint8_t majorType, std::uint8_t additionalInfo) noexcept
{
    return static_cast<std::uint8_t>((majorType << 5) |
                                     (additionalInfo & 0x1Fu));
}

[[nodiscard]] constexpr std::uint8_t getMajorType(std::uint8_t initial) noexcept
{
    return initial >> 5;
}

[[nodiscard]] constexpr std::uint8_t
getAdditionalInfo(std::uint8_t initial) noexcept
{
    return initial & 0x1Fu;
}

// RFC 8949 break stop code is 0xFF ((major 7 << 5) | 31). Legacy FiberArt
// CBOR archives emitted raw 0x1F (simple::break_code), which is reserved /
// invalid in RFC 8949 (major 0, additional 31), so accepting both on decode
// is unambiguous and preserves backward compatibility with legacy archives.
[[nodiscard]] constexpr bool isBreakCode(std::uint8_t byte) noexcept
{
    return byte == initialByte(major::simple, simple::break_code) ||
           byte == simple::break_code;
}

template <class UInt>
[[nodiscard]] constexpr UInt toBigEndian(UInt value) noexcept
{
    if constexpr (std::endian::native == std::endian::little) {
        return std::byteswap(value);
    }
    else {
        return value;
    }
}

template <class UInt>
[[nodiscard]] inline UInt readBe(std::uint8_t const *&it,
                                 std::uint8_t const *end)
{
    if (static_cast<std::size_t>(end - it) < sizeof(UInt)) {
        throw Exception("Unexpected end of CBOR data");
    }
    UInt value{};
    std::memcpy(&value, it, sizeof(UInt));
    it += sizeof(UInt);
    return toBigEndian(value);
}

[[nodiscard]] inline double decodeHalf(std::uint16_t half) noexcept
{
    int const sign = (half >> 15) & 1;
    int const exp = (half >> 10) & 0x1F;
    int const mant = half & 0x3FF;

    double val = 0.0;
    if (exp == 0) {
        val = std::ldexp(static_cast<double>(mant), -24);
    }
    else if (exp != 31) {
        val = std::ldexp(static_cast<double>(mant + 1024), exp - 25);
    }
    else {
        val = (mant == 0) ? std::numeric_limits<double>::infinity()
                          : std::numeric_limits<double>::quiet_NaN();
    }
    return sign ? -val : val;
}

inline std::byte *allocBytes(std::vector<std::byte> &buf, std::size_t count)
{
    std::size_t const oldSize = buf.size();
    std::size_t const newSize = oldSize + count;
    if (newSize > buf.capacity()) {
        std::size_t const grown =
            buf.capacity() == 0 ? std::size_t{128} : buf.capacity() * 2;
        buf.reserve(std::max(newSize, grown));
    }
    buf.resize(newSize);
    return buf.data() + oldSize;
}

inline void appendByte(std::vector<std::byte> &buf, std::uint8_t b)
{
    std::byte *dst = allocBytes(buf, 1);
    dst[0] = static_cast<std::byte>(b);
}

inline void appendBytes(std::vector<std::byte> &buf, void const *data,
                        std::size_t size)
{
    if (size == 0) {
        return;
    }
    std::byte *dst = allocBytes(buf, size);
    std::memcpy(dst, data, size);
}

inline void encodeArg(std::vector<std::byte> &buf, std::uint8_t majorType,
                      std::uint64_t value)
{
    if (value < 24) {
        appendByte(buf, initialByte(majorType, static_cast<std::uint8_t>(value)));
    }
    else if (value <= 0xFFu) {
        std::byte *dst = allocBytes(buf, 2);
        dst[0] = static_cast<std::byte>(
            initialByte(majorType, info::uint8_follows));
        dst[1] = static_cast<std::byte>(static_cast<std::uint8_t>(value));
    }
    else if (value <= 0xFFFFu) {
        std::byte *dst = allocBytes(buf, 3);
        dst[0] = static_cast<std::byte>(
            initialByte(majorType, info::uint16_follows));
        auto const be = toBigEndian(static_cast<std::uint16_t>(value));
        std::memcpy(dst + 1, &be, sizeof(be));
    }
    else if (value <= 0xFFFFFFFFu) {
        std::byte *dst = allocBytes(buf, 5);
        dst[0] = static_cast<std::byte>(
            initialByte(majorType, info::uint32_follows));
        auto const be = toBigEndian(static_cast<std::uint32_t>(value));
        std::memcpy(dst + 1, &be, sizeof(be));
    }
    else {
        std::byte *dst = allocBytes(buf, 9);
        dst[0] = static_cast<std::byte>(
            initialByte(majorType, info::uint64_follows));
        auto const be = toBigEndian(value);
        std::memcpy(dst + 1, &be, sizeof(be));
    }
}

[[nodiscard]] inline std::uint64_t decodeArg(std::uint8_t const *&it,
                                             std::uint8_t const *end,
                                             std::uint8_t additionalInfo)
{
    if (additionalInfo < 24) {
        return additionalInfo;
    }

    switch (additionalInfo) {
    case info::uint8_follows:
        if (it >= end) {
            throw Exception("Unexpected end of CBOR data");
        }
        return *it++;
    case info::uint16_follows:
        return readBe<std::uint16_t>(it, end);
    case info::uint32_follows:
        return readBe<std::uint32_t>(it, end);
    case info::uint64_follows:
        return readBe<std::uint64_t>(it, end);
    default:
        throw Exception("Invalid CBOR additional info");
    }
}

inline void skipTags(std::uint8_t const *&it, std::uint8_t const *end)
{
    std::size_t tagCount = 0;
    while (it < end && getMajorType(*it) == major::tag) {
        if (++tagCount > kMaxCborDepth) {
            throw Exception("CBOR tag nesting depth limit exceeded");
        }
        std::uint8_t const additional = getAdditionalInfo(*it++);
        (void)decodeArg(it, end, additional);
    }
}

inline void appendIndefiniteBytes(std::uint8_t const *&it,
                                  std::uint8_t const *end,
                                  std::vector<std::byte> &out)
{
    while (it < end) {
        if (isBreakCode(*it)) {
            ++it;
            return;
        }
        std::uint8_t const initial = *it++;
        if (getMajorType(initial) != major::bstr) {
            throw Exception("Expected byte string chunk in indefinite bstr");
        }
        std::uint8_t const additional = getAdditionalInfo(initial);
        if (additional == info::indefinite) {
            throw Exception("Nested indefinite byte string is invalid");
        }
        std::uint64_t const len = decodeArg(it, end, additional);
        if (len > static_cast<std::uint64_t>(end - it)) {
            throw Exception("Unexpected end of CBOR data");
        }
        std::size_t const oldSize = out.size();
        out.resize(oldSize + static_cast<std::size_t>(len));
        if (len > 0) {
            std::memcpy(out.data() + oldSize, it,
                        static_cast<std::size_t>(len));
            it += len;
        }
    }
    throw Exception("Unterminated indefinite CBOR byte string");
}

inline void appendIndefiniteText(std::uint8_t const *&it,
                                 std::uint8_t const *end, std::string &out)
{
    while (it < end) {
        if (isBreakCode(*it)) {
            ++it;
            return;
        }
        std::uint8_t const initial = *it++;
        if (getMajorType(initial) != major::tstr) {
            throw Exception("Expected text string chunk in indefinite tstr");
        }
        std::uint8_t const additional = getAdditionalInfo(initial);
        if (additional == info::indefinite) {
            throw Exception("Nested indefinite text string is invalid");
        }
        std::uint64_t const len = decodeArg(it, end, additional);
        if (len > static_cast<std::uint64_t>(end - it)) {
            throw Exception("Unexpected end of CBOR data");
        }
        out.append(reinterpret_cast<char const *>(it),
                   static_cast<std::size_t>(len));
        it += len;
    }
    throw Exception("Unterminated indefinite CBOR text string");
}

inline void skipCborItem(std::uint8_t const *&it, std::uint8_t const *end,
                         std::size_t depth)
{
    if (depth > kMaxCborDepth) {
        throw Exception("CBOR nesting depth limit exceeded");
    }
    skipTags(it, end);
    if (it >= end) {
        throw Exception("Unexpected end of CBOR data");
    }

    std::uint8_t const initial = *it++;
    std::uint8_t const majorType = getMajorType(initial);
    std::uint8_t const additional = getAdditionalInfo(initial);

    switch (majorType) {
    case major::uint:
    case major::nint:
        (void)decodeArg(it, end, additional);
        return;

    case major::bstr:
    case major::tstr:
        if (additional == info::indefinite) {
            while (it < end) {
                if (isBreakCode(*it)) {
                    ++it;
                    return;
                }
                std::uint8_t const chunkInitial = *it++;
                if (getMajorType(chunkInitial) != majorType) {
                    throw Exception("Mismatched chunk type in indefinite "
                                    "CBOR string");
                }
                std::uint8_t const chunkInfo = getAdditionalInfo(chunkInitial);
                if (chunkInfo == info::indefinite) {
                    throw Exception("Nested indefinite CBOR string is invalid");
                }
                std::uint64_t const len = decodeArg(it, end, chunkInfo);
                if (len > static_cast<std::uint64_t>(end - it)) {
                    throw Exception("Unexpected end of CBOR data");
                }
                it += len;
            }
            throw Exception("Unterminated indefinite CBOR string");
        }
        else {
            std::uint64_t const len = decodeArg(it, end, additional);
            if (len > static_cast<std::uint64_t>(end - it)) {
                throw Exception("Unexpected end of CBOR data");
            }
            it += len;
            return;
        }

    case major::array:
        if (additional == info::indefinite) {
            while (it < end) {
                if (isBreakCode(*it)) {
                    ++it;
                    return;
                }
                skipCborItem(it, end, depth + 1);
            }
            throw Exception("Unterminated indefinite CBOR array");
        }
        else {
            std::uint64_t const count = decodeArg(it, end, additional);
            for (std::uint64_t i = 0; i < count; ++i) {
                skipCborItem(it, end, depth + 1);
            }
            return;
        }

    case major::map:
        if (additional == info::indefinite) {
            while (it < end) {
                if (isBreakCode(*it)) {
                    ++it;
                    return;
                }
                skipCborItem(it, end, depth + 1);
                skipCborItem(it, end, depth + 1);
            }
            throw Exception("Unterminated indefinite CBOR map");
        }
        else {
            std::uint64_t const count = decodeArg(it, end, additional);
            for (std::uint64_t i = 0; i < count; ++i) {
                skipCborItem(it, end, depth + 1);
                skipCborItem(it, end, depth + 1);
            }
            return;
        }

    case major::simple:
        switch (additional) {
        case info::uint8_follows:
            if (it >= end) {
                throw Exception("Unexpected end of CBOR data");
            }
            ++it;
            return;
        case simple::float16:
            if (static_cast<std::size_t>(end - it) < 2) {
                throw Exception("Unexpected end of CBOR data");
            }
            it += 2;
            return;
        case simple::float32:
            if (static_cast<std::size_t>(end - it) < 4) {
                throw Exception("Unexpected end of CBOR data");
            }
            it += 4;
            return;
        case simple::float64:
            if (static_cast<std::size_t>(end - it) < 8) {
                throw Exception("Unexpected end of CBOR data");
            }
            it += 8;
            return;
        default:
            return;
        }

    default:
        throw Exception("Unknown CBOR major type");
    }
}

[[nodiscard]] inline std::vector<std::byte> readStreamAll(std::istream &stream)
{
    std::vector<std::byte> out;
    auto const startPos = stream.tellg();
    if (startPos != std::streampos(-1) && stream.seekg(0, std::ios::end)) {
        auto const endPos = stream.tellg();
        stream.seekg(startPos);
        if (endPos >= startPos) {
            auto const size = static_cast<std::size_t>(endPos - startPos);
            out.resize(size);
            if (size > 0) {
                stream.read(reinterpret_cast<char *>(out.data()),
                            static_cast<std::streamsize>(size));
                out.resize(static_cast<std::size_t>(stream.gcount()));
            }
            return out;
        }
    }

    stream.clear();
    std::array<char, 16384> chunk{};
    while (stream) {
        stream.read(chunk.data(), static_cast<std::streamsize>(chunk.size()));
        auto const n = static_cast<std::size_t>(stream.gcount());
        if (n > 0) {
            appendBytes(out, chunk.data(), n);
        }
    }
    return out;
}

[[nodiscard]] inline double readFloatingFromScalar(std::uint8_t const *&it,
                                                   std::uint8_t const *end)
{
    skipTags(it, end);
    if (it >= end) {
        throw Exception("Unexpected end of CBOR data");
    }
    std::uint8_t const initial = *it++;
    std::uint8_t const majorType = getMajorType(initial);
    std::uint8_t const additional = getAdditionalInfo(initial);

    switch (majorType) {
    case major::uint:
        return static_cast<double>(decodeArg(it, end, additional));
    case major::nint: {
        std::uint64_t const u = decodeArg(it, end, additional);
        if (u > static_cast<std::uint64_t>(
                    std::numeric_limits<std::int64_t>::max()))
        {
            return -1.0 - static_cast<double>(u);
        }
        return static_cast<double>(-1 - static_cast<std::int64_t>(u));
    }
    case major::simple:
        switch (additional) {
        case simple::float16:
            return decodeHalf(readBe<std::uint16_t>(it, end));
        case simple::float32:
            return static_cast<double>(
                std::bit_cast<float>(readBe<std::uint32_t>(it, end)));
        case simple::float64:
            return std::bit_cast<double>(readBe<std::uint64_t>(it, end));
        default:
            break;
        }
        break;
    default:
        break;
    }
    throw Exception("Expected numeric value in CBOR");
}
} // namespace

// ============================================================================
// CborOutputArchive::Impl
// ============================================================================
struct CborOutputArchive::Impl
{
    enum class NodeType : std::uint8_t
    {
        StartObject,
        InObject,
        StartArray,
        InArray,
        StartDefiniteArray,
        InDefiniteArray
    };

    struct Frame
    {
        NodeType type;
        std::uint32_t nameCounter = 0;
        std::uint64_t arrayCount = 0;
    };

    std::ostream *stream = nullptr;
    std::vector<std::byte> ownedBuffer;
    std::vector<std::byte> *buf = nullptr;

    std::vector<Frame> nodeStack;
    std::string_view nextName;
    bool hasNextName = false;

    std::unordered_map<void const *, std::uint32_t> sharedPointerMap;
    std::vector<std::shared_ptr<void const>> sharedPointerStorage;
    std::uint32_t currentPointerId = 1;

    std::unordered_map<std::string, std::uint32_t, TransparentStringHash,
                       std::equal_to<>>
        polymorphicTypeMap;
    std::uint32_t currentPolymorphicTypeId = 1;

    std::unordered_set<std::type_index> versionedTypes;

    void initCommon()
    {
        if (buf->capacity() < 4096) {
            buf->reserve(4096);
        }
        nodeStack.reserve(32);
        nodeStack.push_back({NodeType::StartObject, 0});
    }

    explicit Impl(std::ostream &os) : stream(&os), buf(&ownedBuffer)
    {
        initCommon();
    }

    explicit Impl(std::vector<std::byte> &external)
        : stream(nullptr), buf(&external)
    {
        initCommon();
    }

    void closeAllNodes()
    {
        while (!nodeStack.empty()) {
            switch (nodeStack.back().type) {
            case NodeType::InArray:
            case NodeType::InObject:
                appendByte(*buf,
                           initialByte(major::simple, simple::break_code));
                break;
            case NodeType::StartArray:
            case NodeType::StartDefiniteArray:
                appendByte(*buf, initialByte(major::array, 0));
                break;
            case NodeType::InDefiniteArray:
                break;
            case NodeType::StartObject:
                appendByte(*buf, initialByte(major::map, 0));
                break;
            }
            nodeStack.pop_back();
        }
    }

    void writeName()
    {
        Frame &frame = nodeStack.back();
        if (frame.type == NodeType::StartArray) {
            appendByte(*buf, initialByte(major::array, info::indefinite));
            frame.type = NodeType::InArray;
        }
        else if (frame.type == NodeType::StartDefiniteArray) {
            encodeArg(*buf, major::array, frame.arrayCount);
            frame.type = NodeType::InDefiniteArray;
        }
        else if (frame.type == NodeType::StartObject) {
            appendByte(*buf, initialByte(major::map, info::indefinite));
            frame.type = NodeType::InObject;
        }

        if (frame.type == NodeType::InArray ||
            frame.type == NodeType::InDefiniteArray)
        {
            hasNextName = false;
            nextName = {};
            return;
        }

        if (hasNextName) {
            encodeArg(*buf, major::tstr, nextName.size());
            appendBytes(*buf, nextName.data(), nextName.size());
            hasNextName = false;
            nextName = {};
        }
        else {
            char keyBuf[24];
            std::memcpy(keyBuf, "value", 5);
            auto [ptr, ec] =
                std::to_chars(keyBuf + 5, keyBuf + sizeof(keyBuf),
                              frame.nameCounter++);
            (void)ec;
            auto const len = static_cast<std::size_t>(ptr - keyBuf);
            encodeArg(*buf, major::tstr, len);
            appendBytes(*buf, keyBuf, len);
        }
    }
};

CborOutputArchive::CborOutputArchive(std::ostream &stream)
    : m_impl(std::make_unique<Impl>(stream))
{
}

CborOutputArchive::CborOutputArchive(std::vector<std::byte> &buffer)
    : m_impl(std::make_unique<Impl>(buffer))
{
}

CborOutputArchive::~CborOutputArchive() noexcept
{
    if (!m_impl) {
        return;
    }
    try {
        m_impl->closeAllNodes();
        if (m_impl->stream != nullptr && !m_impl->ownedBuffer.empty()) {
            m_impl->stream->write(
                reinterpret_cast<char const *>(m_impl->ownedBuffer.data()),
                static_cast<std::streamsize>(m_impl->ownedBuffer.size()));
        }
    }
    catch (...) {
    }
}

void CborOutputArchive::startNode()
{
    m_impl->writeName();
    m_impl->nodeStack.push_back({Impl::NodeType::StartObject, 0});
}

void CborOutputArchive::finishNode()
{
    auto &buf = *m_impl->buf;
    switch (m_impl->nodeStack.back().type) {
    case Impl::NodeType::StartArray:
    case Impl::NodeType::StartDefiniteArray:
        appendByte(buf, initialByte(major::array, 0));
        break;
    case Impl::NodeType::InDefiniteArray:
        break;
    case Impl::NodeType::StartObject:
        appendByte(buf, initialByte(major::map, 0));
        break;
    case Impl::NodeType::InArray:
    case Impl::NodeType::InObject:
        appendByte(buf, initialByte(major::simple, simple::break_code));
        break;
    }
    m_impl->nodeStack.pop_back();
}

void CborOutputArchive::makeArray()
{
    auto &frame = m_impl->nodeStack.back();
    if (frame.type == Impl::NodeType::StartObject) {
        frame.type = Impl::NodeType::StartArray;
    }
}

void CborOutputArchive::makeDefiniteArray(std::uint64_t count)
{
    auto &frame = m_impl->nodeStack.back();
    frame.type = Impl::NodeType::StartDefiniteArray;
    frame.arrayCount = count;
}

void CborOutputArchive::writeName()
{
    m_impl->writeName();
}

void CborOutputArchive::setNextName(std::string_view name)
{
    m_impl->nextName = name;
    m_impl->hasNextName = true;
}

void CborOutputArchive::setNextName(char const *name)
{
    if (name != nullptr) {
        m_impl->nextName = name;
        m_impl->hasNextName = true;
    }
    else {
        m_impl->nextName = {};
        m_impl->hasNextName = false;
    }
}

void CborOutputArchive::clearNextName()
{
    m_impl->nextName = {};
    m_impl->hasNextName = false;
}

void CborOutputArchive::saveBool(bool b)
{
    appendByte(*m_impl->buf,
               initialByte(major::simple,
                           b ? simple::true_value : simple::false_value));
}

void CborOutputArchive::saveInt(std::int64_t val)
{
    if (val >= 0) {
        encodeArg(*m_impl->buf, major::uint, static_cast<std::uint64_t>(val));
    }
    else {
        // Compute -1 - val without signed overflow for INT64_MIN.
        std::uint64_t const encoded =
            static_cast<std::uint64_t>(-(val + 1));
        encodeArg(*m_impl->buf, major::nint, encoded);
    }
}

void CborOutputArchive::saveUint(std::uint64_t val)
{
    encodeArg(*m_impl->buf, major::uint, val);
}

void CborOutputArchive::saveFloat(float f)
{
    auto const be = toBigEndian(std::bit_cast<std::uint32_t>(f));
    std::byte *dst = allocBytes(*m_impl->buf, 1 + sizeof(be));
    dst[0] = static_cast<std::byte>(initialByte(major::simple, simple::float32));
    std::memcpy(dst + 1, &be, sizeof(be));
}

void CborOutputArchive::saveDouble(double d)
{
    auto const be = toBigEndian(std::bit_cast<std::uint64_t>(d));
    std::byte *dst = allocBytes(*m_impl->buf, 1 + sizeof(be));
    dst[0] = static_cast<std::byte>(initialByte(major::simple, simple::float64));
    std::memcpy(dst + 1, &be, sizeof(be));
}

void CborOutputArchive::saveLongDouble(long double ld)
{
    if constexpr (sizeof(long double) == sizeof(double)) {
        saveDouble(static_cast<double>(ld));
    }
    else {
        char buf[64];
        auto [ptr, ec] = std::to_chars(
            buf, buf + sizeof(buf), ld, std::chars_format::general,
            std::numeric_limits<long double>::max_digits10);
        if (ec == std::errc{}) {
            saveString(std::string_view(buf, static_cast<std::size_t>(ptr - buf)));
        }
        else {
            saveDouble(static_cast<double>(ld));
        }
    }
}

void CborOutputArchive::saveString(std::string_view s)
{
    encodeArg(*m_impl->buf, major::tstr, s.size());
    appendBytes(*m_impl->buf, s.data(), s.size());
}

void CborOutputArchive::saveNull()
{
    appendByte(*m_impl->buf, initialByte(major::simple, simple::null_value));
}

void CborOutputArchive::saveBinaryValue(void const *data, std::size_t size)
{
    encodeArg(*m_impl->buf, major::bstr, size);
    appendBytes(*m_impl->buf, data, size);
}

void CborOutputArchive::saveBinaryValue(void const *data, std::size_t size,
                                        char const *name)
{
    if (name != nullptr) {
        setNextName(name);
    }
    m_impl->writeName();
    saveBinaryValue(data, size);
}

std::uint32_t CborOutputArchive::registerSharedPointer(
    std::shared_ptr<void const> const &sharedPointer)
{
    void const *addr = sharedPointer.get();
    if (addr == nullptr) {
        return 0;
    }

    auto [it, inserted] =
        m_impl->sharedPointerMap.try_emplace(addr, m_impl->currentPointerId);
    if (inserted) {
        ++m_impl->currentPointerId;
        // Keep a single owning copy per unique address to prevent address reuse
        // (CVE-2020-11105) without bumping refcounts on repeated references.
        m_impl->sharedPointerStorage.push_back(sharedPointer);
        return it->second | detail::msb_32bit;
    }
    return it->second;
}

std::uint32_t CborOutputArchive::registerPolymorphicType(char const *name)
{
    std::string_view const key = name ? std::string_view(name) : std::string_view{};
    auto it = m_impl->polymorphicTypeMap.find(key);
    if (it != m_impl->polymorphicTypeMap.end()) {
        return it->second;
    }
    std::uint32_t const polyId = m_impl->currentPolymorphicTypeId++;
    m_impl->polymorphicTypeMap.emplace(std::string(key), polyId);
    return polyId | detail::msb_32bit;
}

bool CborOutputArchive::markClassVersionSaved(std::type_index type)
{
    return m_impl->versionedTypes.insert(type).second;
}

// ============================================================================
// CborInputArchive::Impl (Zero-Copy Cursor + Lazy Map Index)
// ============================================================================
struct CborInputArchive::Impl
{
    enum class FrameKind : std::uint8_t
    {
        Map,
        Array,
        Missing
    };

    struct MapEntry
    {
        std::string_view key;
        std::uint8_t const *valPtr = nullptr;
    };

    struct Frame
    {
        FrameKind kind = FrameKind::Map;
        bool definite = true;
        bool indexed = false;
        bool hasPeeked = false;

        std::uint8_t const *contentStart = nullptr;
        std::uint8_t const *cursor = nullptr;
        std::uint8_t const *endPtr = nullptr;
        std::uint64_t remaining = 0;
        std::size_t consumedCount = 0;

        std::string_view peekedKey;
        std::uint8_t const *peekedValPtr = nullptr;

        std::vector<MapEntry> entries;
        std::size_t entryIndex = 0;
        std::deque<std::string> indefStrings;
    };

    std::vector<std::byte> ownedBuffer;
    std::uint8_t const *begin = nullptr;
    std::uint8_t const *end = nullptr;

    std::vector<Frame> stack;
    std::string_view nextName;
    bool hasNextName = false;
    bool ignoreMissingKeys = true;

    std::vector<std::shared_ptr<void>> sharedPointers;
    std::vector<std::string> polymorphicNames;
    std::unordered_map<std::type_index, std::uint32_t> versionedTypes;

    void initRoot()
    {
        if (begin >= end) {
            throw Exception("Unexpected end of CBOR data");
        }
        stack.reserve(32);
        std::uint8_t const *it = begin;
        skipTags(it, end);
        if (it >= end) {
            throw Exception("Unexpected end of CBOR data");
        }
        pushContainerAt(it);
    }

    explicit Impl(std::istream &stream)
        : ownedBuffer(readStreamAll(stream))
    {
        begin = reinterpret_cast<std::uint8_t const *>(ownedBuffer.data());
        end = begin + ownedBuffer.size();
        initRoot();
    }

    explicit Impl(std::span<std::byte const> data)
        : begin(reinterpret_cast<std::uint8_t const *>(data.data())),
          end(reinterpret_cast<std::uint8_t const *>(data.data()) + data.size())
    {
        initRoot();
    }

    void pushContainerAt(std::uint8_t const *valPtr)
    {
        if (stack.size() >= kMaxCborDepth) {
            throw Exception("CBOR nesting depth limit exceeded");
        }
        std::uint8_t const *it = valPtr;
        skipTags(it, end);
        if (it >= end) {
            throw Exception("Unexpected end of CBOR data");
        }

        std::uint8_t const initial = *it++;
        std::uint8_t const majorType = getMajorType(initial);
        std::uint8_t const additional = getAdditionalInfo(initial);

        Frame frame;
        if (majorType == major::map) {
            frame.kind = FrameKind::Map;
            if (additional == info::indefinite) {
                frame.definite = false;
            }
            else {
                frame.definite = true;
                frame.remaining = decodeArg(it, end, additional);
            }
            frame.contentStart = it;
            frame.cursor = it;
        }
        else if (majorType == major::array) {
            frame.kind = FrameKind::Array;
            if (additional == info::indefinite) {
                frame.definite = false;
            }
            else {
                frame.definite = true;
                frame.remaining = decodeArg(it, end, additional);
            }
            frame.contentStart = it;
            frame.cursor = it;
        }
        else {
            // Preserve compatibility with non-container values passed to
            // startNode (e.g., null placeholder for an empty struct).
            std::uint8_t const *skipIt = valPtr;
            skipCborItem(skipIt, end, stack.size());
            frame.kind = FrameKind::Map;
            frame.definite = true;
            frame.indexed = true;
            frame.contentStart = it;
            frame.cursor = skipIt;
            frame.endPtr = skipIt;
            frame.remaining = 0;
        }

        stack.push_back(std::move(frame));
    }

    std::string_view decodeTextKey(std::uint8_t const *&it, Frame &frame) const
    {
        skipTags(it, end);
        if (it >= end) {
            throw Exception("Unexpected end of CBOR data");
        }
        std::uint8_t const initial = *it++;
        if (getMajorType(initial) != major::tstr) {
            throw Exception("Expected text key in CBOR map");
        }
        std::uint8_t const additional = getAdditionalInfo(initial);
        if (additional == info::indefinite) {
            auto &storage = frame.indefStrings.emplace_back();
            appendIndefiniteText(it, end, storage);
            return storage;
        }
        std::uint64_t const len = decodeArg(it, end, additional);
        if (len > static_cast<std::uint64_t>(end - it)) {
            throw Exception("Unexpected end of CBOR data");
        }
        std::string_view const key(reinterpret_cast<char const *>(it),
                                   static_cast<std::size_t>(len));
        it += len;
        return key;
    }

    bool peekNextMapKey(Frame &frame) const
    {
        if (frame.hasPeeked) {
            return true;
        }
        if (frame.definite && frame.remaining == 0) {
            return false;
        }
        if (frame.cursor >= end) {
            throw Exception("Unexpected end of CBOR data");
        }
        if (!frame.definite && isBreakCode(*frame.cursor)) {
            return false;
        }

        std::uint8_t const *it = frame.cursor;
        frame.peekedKey = decodeTextKey(it, frame);
        frame.peekedValPtr = it;
        frame.hasPeeked = true;
        return true;
    }

    void ensureIndexed(Frame &frame) const
    {
        if (frame.indexed || frame.kind != FrameKind::Map) {
            return;
        }

        std::uint8_t const *it = frame.contentStart;
        frame.entries.clear();
        std::size_t const depth = stack.size();
        if (frame.definite) {
            std::uint64_t const total = frame.consumedCount + frame.remaining;
            frame.entries.reserve(static_cast<std::size_t>(total));
            for (std::uint64_t i = 0; i < total; ++i) {
                std::string_view const key = decodeTextKey(it, frame);
                std::uint8_t const *valPtr = it;
                skipCborItem(it, end, depth);
                frame.entries.push_back({key, valPtr});
            }
        }
        else {
            while (it < end) {
                if (isBreakCode(*it)) {
                    ++it;
                    frame.endPtr = it;
                    frame.indexed = true;
                    frame.hasPeeked = false;
                    frame.entryIndex = frame.consumedCount;
                    return;
                }
                std::string_view const key = decodeTextKey(it, frame);
                std::uint8_t const *valPtr = it;
                skipCborItem(it, end, depth);
                frame.entries.push_back({key, valPtr});
            }
            throw Exception("Unterminated indefinite CBOR map");
        }

        frame.endPtr = it;
        frame.indexed = true;
        frame.hasPeeked = false;
        frame.entryIndex = frame.consumedCount;
    }

    bool hasName(std::string_view name) const
    {
        if (stack.empty()) {
            return false;
        }
        Frame &frame = const_cast<Frame &>(stack.back());
        if (frame.kind != FrameKind::Map) {
            return false;
        }
        if (!frame.indexed) {
            if (peekNextMapKey(frame) && frame.peekedKey == name) {
                return true;
            }
            ensureIndexed(frame);
        }
        for (auto const &entry : frame.entries) {
            if (entry.key == name) {
                return true;
            }
        }
        return false;
    }

    bool prepareValue(std::uint8_t const *&valPtr)
    {
        Frame &frame = stack.back();
        bool const wantNamed = hasNextName;
        std::string_view const target = nextName;
        hasNextName = false;
        nextName = {};

        if (frame.kind == FrameKind::Missing) {
            return false;
        }

        if (frame.kind == FrameKind::Array) {
            if (frame.definite && frame.remaining == 0) {
                throw Exception("No more objects in CBOR input");
            }
            if (frame.cursor >= end) {
                throw Exception("Unexpected end of CBOR data");
            }
            if (!frame.definite && isBreakCode(*frame.cursor)) {
                throw Exception("No more objects in CBOR input");
            }
            valPtr = frame.cursor;
            return true;
        }

        // Map frame
        if (!frame.indexed) {
            if (!wantNamed) {
                if (!peekNextMapKey(frame)) {
                    throw Exception("No more objects in CBOR input");
                }
                valPtr = frame.peekedValPtr;
                return true;
            }
            if (peekNextMapKey(frame) && frame.peekedKey == target) {
                valPtr = frame.peekedValPtr;
                return true;
            }
            ensureIndexed(frame);
        }

        if (!wantNamed) {
            if (frame.entryIndex >= frame.entries.size()) {
                throw Exception("No more objects in CBOR input");
            }
            valPtr = frame.entries[frame.entryIndex].valPtr;
            return true;
        }

        if (frame.entryIndex < frame.entries.size() &&
            frame.entries[frame.entryIndex].key == target)
        {
            valPtr = frame.entries[frame.entryIndex].valPtr;
            return true;
        }

        for (std::size_t i = 0; i < frame.entries.size(); ++i) {
            if (frame.entries[i].key == target) {
                frame.entryIndex = i;
                valPtr = frame.entries[i].valPtr;
                return true;
            }
        }

        if (ignoreMissingKeys) {
            return false;
        }
        throw Exception("CBOR Parsing failed - provided NVP (" +
                        std::string(target) + ") not found");
    }

    void advanceParent(std::uint8_t const *afterVal)
    {
        Frame &frame = stack.back();
        if (frame.kind == FrameKind::Array) {
            frame.cursor = afterVal;
            if (frame.definite) {
                --frame.remaining;
            }
        }
        else if (frame.kind == FrameKind::Map) {
            if (!frame.indexed) {
                frame.cursor = afterVal;
                frame.hasPeeked = false;
                ++frame.consumedCount;
                if (frame.definite) {
                    --frame.remaining;
                }
            }
            else {
                ++frame.entryIndex;
            }
        }
    }

    std::uint8_t const *skipRemainingChild(Frame const &child) const
    {
        if (child.indexed) {
            return child.endPtr;
        }
        std::uint8_t const *it = child.cursor;
        std::size_t const depth = stack.size() + 1;

        if (child.kind == FrameKind::Map) {
            if (child.definite) {
                for (std::uint64_t i = 0; i < child.remaining; ++i) {
                    skipCborItem(it, end, depth);
                    skipCborItem(it, end, depth);
                }
                return it;
            }
            while (it < end) {
                if (isBreakCode(*it)) {
                    return it + 1;
                }
                skipCborItem(it, end, depth);
                skipCborItem(it, end, depth);
            }
            throw Exception("Unterminated indefinite CBOR map");
        }
        else if (child.kind == FrameKind::Array) {
            if (child.definite) {
                for (std::uint64_t i = 0; i < child.remaining; ++i) {
                    skipCborItem(it, end, depth);
                }
                return it;
            }
            while (it < end) {
                if (isBreakCode(*it)) {
                    return it + 1;
                }
                skipCborItem(it, end, depth);
            }
            throw Exception("Unterminated indefinite CBOR array");
        }
        return it;
    }
};

CborInputArchive::CborInputArchive(std::istream &stream)
    : m_impl(std::make_unique<Impl>(stream))
{
}

CborInputArchive::CborInputArchive(std::span<std::byte const> data)
    : m_impl(std::make_unique<Impl>(data))
{
}

CborInputArchive::CborInputArchive(std::span<std::uint8_t const> data)
    : m_impl(std::make_unique<Impl>(std::as_bytes(data)))
{
}

CborInputArchive::~CborInputArchive() noexcept = default;

void CborInputArchive::setIgnoreMissingKeys(bool ignore)
{
    m_impl->ignoreMissingKeys = ignore;
}

bool CborInputArchive::shouldIgnoreMissingKeys() const
{
    return m_impl->ignoreMissingKeys;
}

bool CborInputArchive::hasName(std::string_view name) const
{
    return m_impl->hasName(name);
}

void CborInputArchive::setNextName(std::string_view name)
{
    m_impl->nextName = name;
    m_impl->hasNextName = true;
}

void CborInputArchive::setNextName(char const *name)
{
    if (name != nullptr) {
        m_impl->nextName = name;
        m_impl->hasNextName = true;
    }
    else {
        m_impl->nextName = {};
        m_impl->hasNextName = false;
    }
}

void CborInputArchive::clearNextName()
{
    m_impl->nextName = {};
    m_impl->hasNextName = false;
}

void CborInputArchive::startNode()
{
    std::uint8_t const *valPtr = nullptr;
    if (!m_impl->prepareValue(valPtr)) {
        Impl::Frame missing;
        missing.kind = Impl::FrameKind::Missing;
        m_impl->stack.push_back(std::move(missing));
        return;
    }
    m_impl->pushContainerAt(valPtr);
}

void CborInputArchive::finishNode()
{
    Impl::Frame child = std::move(m_impl->stack.back());
    m_impl->stack.pop_back();
    if (child.kind == Impl::FrameKind::Missing) {
        return;
    }
    std::uint8_t const *childEnd = m_impl->skipRemainingChild(child);
    m_impl->advanceParent(childEnd);
}

bool CborInputArchive::loadBool(bool &val)
{
    std::uint8_t const *it = nullptr;
    if (!m_impl->prepareValue(it)) {
        return false;
    }
    skipTags(it, m_impl->end);
    if (it >= m_impl->end) {
        throw Exception("Unexpected end of CBOR data");
    }
    std::uint8_t const initial = *it++;
    if (initial == initialByte(major::simple, simple::true_value)) {
        val = true;
    }
    else if (initial == initialByte(major::simple, simple::false_value)) {
        val = false;
    }
    else {
        throw Exception("Expected boolean in CBOR");
    }
    m_impl->advanceParent(it);
    return true;
}

bool CborInputArchive::loadInt(std::int64_t &val)
{
    std::uint8_t const *it = nullptr;
    if (!m_impl->prepareValue(it)) {
        return false;
    }
    skipTags(it, m_impl->end);
    if (it >= m_impl->end) {
        throw Exception("Unexpected end of CBOR data");
    }
    std::uint8_t const initial = *it++;
    std::uint8_t const majorType = getMajorType(initial);
    std::uint8_t const additional = getAdditionalInfo(initial);

    if (majorType == major::uint) {
        std::uint64_t const u = decodeArg(it, m_impl->end, additional);
        if (u > static_cast<std::uint64_t>(
                    std::numeric_limits<std::int64_t>::max()))
        {
            throw Exception("CBOR uint value out of range for int64");
        }
        val = static_cast<std::int64_t>(u);
    }
    else if (majorType == major::nint) {
        std::uint64_t const u = decodeArg(it, m_impl->end, additional);
        if (u > static_cast<std::uint64_t>(
                    std::numeric_limits<std::int64_t>::max()))
        {
            throw Exception("CBOR nint value out of range for int64");
        }
        val = -1 - static_cast<std::int64_t>(u);
    }
    else if (majorType == major::simple && additional == simple::float16) {
        val = static_cast<std::int64_t>(
            decodeHalf(readBe<std::uint16_t>(it, m_impl->end)));
    }
    else if (majorType == major::simple && additional == simple::float32) {
        val = static_cast<std::int64_t>(
            std::bit_cast<float>(readBe<std::uint32_t>(it, m_impl->end)));
    }
    else if (majorType == major::simple && additional == simple::float64) {
        val = static_cast<std::int64_t>(
            std::bit_cast<double>(readBe<std::uint64_t>(it, m_impl->end)));
    }
    else {
        throw Exception("Expected numeric value in CBOR");
    }

    m_impl->advanceParent(it);
    return true;
}

bool CborInputArchive::loadUint(std::uint64_t &val)
{
    std::uint8_t const *it = nullptr;
    if (!m_impl->prepareValue(it)) {
        return false;
    }
    skipTags(it, m_impl->end);
    if (it >= m_impl->end) {
        throw Exception("Unexpected end of CBOR data");
    }
    std::uint8_t const initial = *it++;
    std::uint8_t const majorType = getMajorType(initial);
    std::uint8_t const additional = getAdditionalInfo(initial);

    if (majorType == major::uint) {
        val = decodeArg(it, m_impl->end, additional);
    }
    else if (majorType == major::nint) {
        throw Exception("CBOR negative value out of range for uint64");
    }
    else if (majorType == major::simple && additional == simple::float16) {
        val = static_cast<std::uint64_t>(
            decodeHalf(readBe<std::uint16_t>(it, m_impl->end)));
    }
    else if (majorType == major::simple && additional == simple::float32) {
        val = static_cast<std::uint64_t>(
            std::bit_cast<float>(readBe<std::uint32_t>(it, m_impl->end)));
    }
    else if (majorType == major::simple && additional == simple::float64) {
        val = static_cast<std::uint64_t>(
            std::bit_cast<double>(readBe<std::uint64_t>(it, m_impl->end)));
    }
    else {
        throw Exception("Expected numeric value in CBOR");
    }

    m_impl->advanceParent(it);
    return true;
}

bool CborInputArchive::loadFloat(float &val)
{
    std::uint8_t const *it = nullptr;
    if (!m_impl->prepareValue(it)) {
        return false;
    }
    val = static_cast<float>(readFloatingFromScalar(it, m_impl->end));
    m_impl->advanceParent(it);
    return true;
}

bool CborInputArchive::loadDouble(double &val)
{
    std::uint8_t const *it = nullptr;
    if (!m_impl->prepareValue(it)) {
        return false;
    }
    val = readFloatingFromScalar(it, m_impl->end);
    m_impl->advanceParent(it);
    return true;
}

bool CborInputArchive::loadLongDouble(long double &val)
{
    std::uint8_t const *it = nullptr;
    if (!m_impl->prepareValue(it)) {
        return false;
    }
    skipTags(it, m_impl->end);
    if (it >= m_impl->end) {
        throw Exception("Unexpected end of CBOR data");
    }
    if (getMajorType(*it) == major::tstr) {
        std::uint8_t const initial = *it++;
        std::uint8_t const additional = getAdditionalInfo(initial);
        std::string encoded;
        if (additional == info::indefinite) {
            appendIndefiniteText(it, m_impl->end, encoded);
        }
        else {
            std::uint64_t const len = decodeArg(it, m_impl->end, additional);
            if (len > static_cast<std::uint64_t>(m_impl->end - it)) {
                throw Exception("Unexpected end of CBOR data");
            }
            encoded.assign(reinterpret_cast<char const *>(it),
                           static_cast<std::size_t>(len));
            it += len;
        }
        val = std::stold(encoded);
    }
    else {
        val = static_cast<long double>(readFloatingFromScalar(it, m_impl->end));
    }
    m_impl->advanceParent(it);
    return true;
}

bool CborInputArchive::loadString(std::string &val)
{
    std::uint8_t const *it = nullptr;
    if (!m_impl->prepareValue(it)) {
        return false;
    }
    skipTags(it, m_impl->end);
    if (it >= m_impl->end) {
        throw Exception("Unexpected end of CBOR data");
    }
    std::uint8_t const initial = *it++;
    if (getMajorType(initial) != major::tstr) {
        throw Exception("Expected string in CBOR");
    }
    std::uint8_t const additional = getAdditionalInfo(initial);
    if (additional == info::indefinite) {
        val.clear();
        appendIndefiniteText(it, m_impl->end, val);
    }
    else {
        std::uint64_t const len = decodeArg(it, m_impl->end, additional);
        if (len > static_cast<std::uint64_t>(m_impl->end - it)) {
            throw Exception("Unexpected end of CBOR data");
        }
        val.assign(reinterpret_cast<char const *>(it),
                   static_cast<std::size_t>(len));
        it += len;
    }
    m_impl->advanceParent(it);
    return true;
}

bool CborInputArchive::loadNull()
{
    std::uint8_t const *it = nullptr;
    if (!m_impl->prepareValue(it)) {
        return false;
    }
    skipTags(it, m_impl->end);
    if (it >= m_impl->end ||
        *it++ != initialByte(major::simple, simple::null_value))
    {
        throw Exception("Expected null value in CBOR");
    }
    m_impl->advanceParent(it);
    return true;
}

std::span<std::byte const>
CborInputArchive::acquireBinarySpan(std::vector<std::byte> &scratch,
                                    bool &found)
{
    std::uint8_t const *it = nullptr;
    if (!m_impl->prepareValue(it)) {
        found = false;
        return {};
    }
    skipTags(it, m_impl->end);
    if (it >= m_impl->end) {
        throw Exception("Unexpected end of CBOR data");
    }
    std::uint8_t const initial = *it++;
    if (getMajorType(initial) != major::bstr) {
        throw Exception("Expected CBOR byte string for binary data");
    }
    std::uint8_t const additional = getAdditionalInfo(initial);
    std::span<std::byte const> result;
    if (additional == info::indefinite) {
        scratch.clear();
        appendIndefiniteBytes(it, m_impl->end, scratch);
        result = scratch;
    }
    else {
        std::uint64_t const len = decodeArg(it, m_impl->end, additional);
        if (len > static_cast<std::uint64_t>(m_impl->end - it)) {
            throw Exception("Unexpected end of CBOR data");
        }
        result = std::span<std::byte const>(
            reinterpret_cast<std::byte const *>(it),
            static_cast<std::size_t>(len));
        it += len;
    }
    m_impl->advanceParent(it);
    found = true;
    return result;
}

void CborInputArchive::loadBinaryValue(void *data, std::size_t size)
{
    std::vector<std::byte> scratch;
    bool found = false;
    auto const bytes = acquireBinarySpan(scratch, found);
    if (!found) {
        return;
    }
    if (bytes.size() != size) {
        throw Exception("Binary data size mismatch");
    }
    if (size > 0) {
        std::memcpy(data, bytes.data(), size);
    }
}

void CborInputArchive::loadBinaryValue(void *data, std::size_t size,
                                       char const *name)
{
    if (name != nullptr) {
        setNextName(name);
    }
    loadBinaryValue(data, size);
}

void CborInputArchive::loadSize(size_type &size)
{
    auto const &frame = m_impl->stack.back();
    if (frame.kind == Impl::FrameKind::Missing) {
        size = 0;
        return;
    }
    if (frame.kind == Impl::FrameKind::Array) {
        if (frame.definite) {
            size = static_cast<size_type>(frame.remaining);
            return;
        }
        std::uint8_t const *it = frame.cursor;
        std::uint64_t count = 0;
        while (it < m_impl->end) {
            if (isBreakCode(*it)) {
                size = static_cast<size_type>(count);
                return;
            }
            skipCborItem(it, m_impl->end, m_impl->stack.size() + 1);
            ++count;
        }
        throw Exception("Unterminated indefinite CBOR array");
    }

    if (frame.indexed) {
        size = static_cast<size_type>(frame.entries.size());
        return;
    }
    if (frame.definite) {
        size = static_cast<size_type>(frame.consumedCount + frame.remaining);
        return;
    }
    m_impl->ensureIndexed(const_cast<Impl::Frame &>(frame));
    size = static_cast<size_type>(frame.entries.size());
}

bool CborInputArchive::isNextBinary() const
{
    if (m_impl->stack.empty()) {
        return false;
    }
    auto &frame = const_cast<Impl::Frame &>(m_impl->stack.back());
    if (frame.kind == Impl::FrameKind::Missing) {
        return false;
    }

    std::uint8_t const *it = nullptr;
    if (frame.kind == Impl::FrameKind::Array) {
        if (frame.definite && frame.remaining == 0) {
            return false;
        }
        if (frame.cursor >= m_impl->end) {
            return false;
        }
        if (!frame.definite && isBreakCode(*frame.cursor)) {
            return false;
        }
        it = frame.cursor;
    }
    else {
        if (!frame.indexed) {
            if (m_impl->hasNextName) {
                if (m_impl->peekNextMapKey(frame) &&
                    frame.peekedKey == m_impl->nextName)
                {
                    it = frame.peekedValPtr;
                }
                else {
                    m_impl->ensureIndexed(frame);
                }
            }
            else {
                if (!m_impl->peekNextMapKey(frame)) {
                    return false;
                }
                it = frame.peekedValPtr;
            }
        }
        if (it == nullptr) {
            if (m_impl->hasNextName) {
                for (auto const &entry : frame.entries) {
                    if (entry.key == m_impl->nextName) {
                        it = entry.valPtr;
                        break;
                    }
                }
            }
            else if (frame.entryIndex < frame.entries.size()) {
                it = frame.entries[frame.entryIndex].valPtr;
            }
        }
    }

    if (it == nullptr) {
        return false;
    }
    skipTags(it, m_impl->end);
    return it < m_impl->end && getMajorType(*it) == major::bstr;
}

std::shared_ptr<void> CborInputArchive::getSharedPointer(std::uint32_t id)
{
    if (id == 0) {
        return {};
    }
    std::size_t const idx = static_cast<std::size_t>(id - 1u);
    if (idx >= m_impl->sharedPointers.size() || !m_impl->sharedPointers[idx]) {
        throw Exception(
            "Error while trying to deserialize a smart pointer. Could not find "
            "id " +
            std::to_string(id));
    }
    return m_impl->sharedPointers[idx];
}

void CborInputArchive::registerSharedPointer(std::uint32_t id,
                                             std::shared_ptr<void> ptr)
{
    std::uint32_t const strippedId = id & ~detail::msb_32bit;
    if (strippedId == 0) {
        return;
    }
    std::size_t const idx = static_cast<std::size_t>(strippedId - 1u);
    if (idx >= m_impl->sharedPointers.size()) {
        m_impl->sharedPointers.resize(idx + 1);
    }
    m_impl->sharedPointers[idx] = std::move(ptr);
}

std::string_view
CborInputArchive::getPolymorphicName(std::uint32_t id) const
{
    if (id == 0) {
        throw Exception("Error while trying to deserialize a polymorphic "
                        "pointer. Could not find type id 0");
    }
    std::size_t const idx = static_cast<std::size_t>(id - 1u);
    if (idx >= m_impl->polymorphicNames.size() ||
        m_impl->polymorphicNames[idx].empty())
    {
        throw Exception("Error while trying to deserialize a polymorphic "
                        "pointer. Could not find type id " +
                        std::to_string(id));
    }
    return m_impl->polymorphicNames[idx];
}

void CborInputArchive::registerPolymorphicName(std::uint32_t id,
                                               std::string_view name)
{
    std::uint32_t const strippedId = id & ~detail::msb_32bit;
    if (strippedId == 0) {
        return;
    }
    std::size_t const idx = static_cast<std::size_t>(strippedId - 1u);
    if (idx >= m_impl->polymorphicNames.size()) {
        m_impl->polymorphicNames.resize(idx + 1);
    }
    m_impl->polymorphicNames[idx].assign(name);
}

bool CborInputArchive::lookupLoadedClassVersion(std::type_index type,
                                                std::uint32_t &version) const
{
    auto const it = m_impl->versionedTypes.find(type);
    if (it == m_impl->versionedTypes.end()) {
        return false;
    }
    version = it->second;
    return true;
}

void CborInputArchive::storeLoadedClassVersion(std::type_index type,
                                               std::uint32_t version)
{
    m_impl->versionedTypes[type] = version;
}
} // namespace cereal
