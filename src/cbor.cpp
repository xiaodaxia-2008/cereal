/**
 * CBOR archive implementation taken from cereal/archives/cbor.hpp.
 * Copyright (c) 2026 Zen Shawn. All rights reserved.
 * Distributed under the cereal license. See LICENSE.
 */
#include "cereal/archives/cbor.hpp"

namespace cereal
{
namespace detail
{
namespace cbor
{
namespace major
{
inline constexpr uint8_t uint = 0;   // Unsigned integer
inline constexpr uint8_t nint = 1;   // Negative integer
inline constexpr uint8_t bstr = 2;   // Byte string
inline constexpr uint8_t tstr = 3;   // Text string
inline constexpr uint8_t array = 4;  // Array of data items
inline constexpr uint8_t map = 5;    // Map of key-value pairs
inline constexpr uint8_t tag = 6;    // Semantic tag
inline constexpr uint8_t simple = 7; // Simple value or float
} // namespace major

namespace info
{
inline constexpr uint8_t uint8_follows = 24; // 1-byte argument follows
inline constexpr uint8_t uint16_follows =
    25; // 2-byte argument follows (big-endian)
inline constexpr uint8_t uint32_follows =
    26; // 4-byte argument follows (big-endian)
inline constexpr uint8_t uint64_follows =
    27; // 8-byte argument follows (big-endian)
inline constexpr uint8_t indefinite = 31; // Indefinite length
} // namespace info

namespace simple
{
inline constexpr uint8_t false_value = 20;
inline constexpr uint8_t true_value = 21;
inline constexpr uint8_t null_value = 22;
inline constexpr uint8_t float16 = 25; // IEEE 754 half-precision (16-bit)
inline constexpr uint8_t float32 = 26; // IEEE 754 single-precision (32-bit)
inline constexpr uint8_t float64 = 27; // IEEE 754 double-precision (64-bit)
inline constexpr uint8_t break_code =
    31; // "break" stop code for indefinite containers
} // namespace simple

[[nodiscard]] constexpr uint8_t initial_byte(uint8_t major_type,
                                             uint8_t additional_info) noexcept
{
    return static_cast<uint8_t>((major_type << 5) | (additional_info & 0x1f));
}

[[nodiscard]] constexpr uint8_t get_major_type(uint8_t initial) noexcept
{
    return initial >> 5;
}

[[nodiscard]] constexpr uint8_t get_additional_info(uint8_t initial) noexcept
{
    return initial & 0x1f;
}

[[nodiscard]] inline double decode_half(uint16_t half) noexcept
{
    const int sign = (half >> 15) & 1;
    const int exp = (half >> 10) & 0x1f;
    const int mant = half & 0x3ff;

    double val;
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
} // namespace cbor

// Low-level buffer dumping helpers
inline void dumpByte(uint8_t byte, std::string &buffer, size_t &pos)
{
    if (pos >= buffer.size()) {
        buffer.resize(buffer.size() == 0 ? 128 : buffer.size() * 2);
    }
    buffer[pos] = static_cast<char>(byte);
    ++pos;
}

inline void dumpBe16(uint16_t val, std::string &buffer, size_t &pos)
{
    dumpByte(static_cast<uint8_t>(val >> 8), buffer, pos);
    dumpByte(static_cast<uint8_t>(val), buffer, pos);
}

inline void dumpBe32(uint32_t val, std::string &buffer, size_t &pos)
{
    dumpByte(static_cast<uint8_t>(val >> 24), buffer, pos);
    dumpByte(static_cast<uint8_t>(val >> 16), buffer, pos);
    dumpByte(static_cast<uint8_t>(val >> 8), buffer, pos);
    dumpByte(static_cast<uint8_t>(val), buffer, pos);
}

inline void dumpBe64(uint64_t val, std::string &buffer, size_t &pos)
{
    dumpByte(static_cast<uint8_t>(val >> 56), buffer, pos);
    dumpByte(static_cast<uint8_t>(val >> 48), buffer, pos);
    dumpByte(static_cast<uint8_t>(val >> 40), buffer, pos);
    dumpByte(static_cast<uint8_t>(val >> 32), buffer, pos);
    dumpByte(static_cast<uint8_t>(val >> 24), buffer, pos);
    dumpByte(static_cast<uint8_t>(val >> 16), buffer, pos);
    dumpByte(static_cast<uint8_t>(val >> 8), buffer, pos);
    dumpByte(static_cast<uint8_t>(val), buffer, pos);
}

inline void encodeArg(uint8_t major_type, uint64_t value, std::string &buffer,
                      size_t &pos)
{
    using namespace cbor;

    if (value < 24) {
        dumpByte(initial_byte(major_type, static_cast<uint8_t>(value)), buffer,
                 pos);
    }
    else if (value <= 0xFF) {
        dumpByte(initial_byte(major_type, info::uint8_follows), buffer, pos);
        dumpByte(static_cast<uint8_t>(value), buffer, pos);
    }
    else if (value <= 0xFFFF) {
        dumpByte(initial_byte(major_type, info::uint16_follows), buffer, pos);
        dumpBe16(static_cast<uint16_t>(value), buffer, pos);
    }
    else if (value <= 0xFFFFFFFF) {
        dumpByte(initial_byte(major_type, info::uint32_follows), buffer, pos);
        dumpBe32(static_cast<uint32_t>(value), buffer, pos);
    }
    else {
        dumpByte(initial_byte(major_type, info::uint64_follows), buffer, pos);
        dumpBe64(value, buffer, pos);
    }
}

inline uint16_t readBe16(const uint8_t *&it, const uint8_t *end)
{
    if (it + 2 > end) {
        throw Exception("Unexpected end of CBOR data");
    }
    uint16_t val =
        (static_cast<uint16_t>(it[0]) << 8) | static_cast<uint16_t>(it[1]);
    it += 2;
    return val;
}

inline uint32_t readBe32(const uint8_t *&it, const uint8_t *end)
{
    if (it + 4 > end) {
        throw Exception("Unexpected end of CBOR data");
    }
    uint32_t val = (static_cast<uint32_t>(it[0]) << 24) |
                   (static_cast<uint32_t>(it[1]) << 16) |
                   (static_cast<uint32_t>(it[2]) << 8) |
                   static_cast<uint32_t>(it[3]);
    it += 4;
    return val;
}

inline uint64_t readBe64(const uint8_t *&it, const uint8_t *end)
{
    if (it + 8 > end) {
        throw Exception("Unexpected end of CBOR data");
    }
    uint64_t val = (static_cast<uint64_t>(it[0]) << 56) |
                   (static_cast<uint64_t>(it[1]) << 48) |
                   (static_cast<uint64_t>(it[2]) << 40) |
                   (static_cast<uint64_t>(it[3]) << 32) |
                   (static_cast<uint64_t>(it[4]) << 24) |
                   (static_cast<uint64_t>(it[5]) << 16) |
                   (static_cast<uint64_t>(it[6]) << 8) |
                   static_cast<uint64_t>(it[7]);
    it += 8;
    return val;
}

inline uint64_t decodeArg(const uint8_t *&it, const uint8_t *end,
                          uint8_t additionalInfo)
{
    using namespace cbor;

    if (additionalInfo < 24) {
        return additionalInfo;
    }

    switch (additionalInfo) {
    case info::uint8_follows: {
        if (it >= end) {
            throw Exception("Unexpected end of CBOR data");
        }
        return *it++;
    }
    case info::uint16_follows:
        return readBe16(it, end);
    case info::uint32_follows:
        return readBe32(it, end);
    case info::uint64_follows:
        return readBe64(it, end);
    default:
        throw Exception("Invalid CBOR additional info");
    }
}

CborNode parseCborNode(const uint8_t *&it, const uint8_t *end);

inline std::vector<uint8_t> parseIndefiniteBstr(const uint8_t *&it,
                                                const uint8_t *end)
{
    using namespace cbor;
    std::vector<uint8_t> result;

    while (it < end) {
        if (*it == simple::break_code) {
            ++it;
            break;
        }
        uint8_t initial = *it++;
        uint8_t major = get_major_type(initial);
        uint8_t info = get_additional_info(initial);

        if (major != major::bstr) {
            throw Exception("Expected byte string chunk in indefinite bstr");
        }

        uint64_t len = decodeArg(it, end, info);
        if (it + len > end) {
            throw Exception("Unexpected end of CBOR data");
        }
        result.insert(result.end(), it, it + len);
        it += len;
    }
    return result;
}

inline std::string parseIndefiniteTstr(const uint8_t *&it, const uint8_t *end)
{
    using namespace cbor;
    std::string result;

    while (it < end) {
        if (*it == simple::break_code) {
            ++it;
            break;
        }
        uint8_t initial = *it++;
        uint8_t major = get_major_type(initial);
        uint8_t info = get_additional_info(initial);

        if (major != major::tstr) {
            throw Exception("Expected text string chunk in indefinite tstr");
        }

        uint64_t len = decodeArg(it, end, info);
        if (it + len > end) {
            throw Exception("Unexpected end of CBOR data");
        }
        result.append(reinterpret_cast<const char *>(it), len);
        it += len;
    }
    return result;
}

inline CborNode parseCborNode(const uint8_t *&it, const uint8_t *end)
{
    using namespace cbor;

    if (it >= end) {
        throw Exception("Unexpected end of CBOR data");
    }

    uint8_t initial = *it++;
    uint8_t majorType = get_major_type(initial);
    uint8_t additionalInfo = get_additional_info(initial);

    switch (majorType) {
    case major::uint: {
        uint64_t val = decodeArg(it, end, additionalInfo);
        if (val <= static_cast<uint64_t>(std::numeric_limits<int64_t>::max())) {
            CborNode n;
            n.type = CborNode::Int;
            n.i = static_cast<int64_t>(val);
            return n;
        }
        else {
            CborNode n;
            n.type = CborNode::Uint;
            n.u = val;
            return n;
        }
    }
    case major::nint: {
        uint64_t val = decodeArg(it, end, additionalInfo);
        CborNode n;
        n.type = CborNode::Int;
        n.i = -1 - static_cast<int64_t>(val);
        return n;
    }
    case major::bstr: {
        if (additionalInfo == info::indefinite) {
            return CborNode(parseIndefiniteBstr(it, end));
        }
        uint64_t len = decodeArg(it, end, additionalInfo);
        if (it + len > end) {
            throw Exception("Unexpected end of CBOR data");
        }
        std::vector<uint8_t> bytes(it, it + len);
        it += len;
        return CborNode(std::move(bytes));
    }
    case major::tstr: {
        if (additionalInfo == info::indefinite) {
            return CborNode(parseIndefiniteTstr(it, end));
        }
        uint64_t len = decodeArg(it, end, additionalInfo);
        if (it + len > end) {
            throw Exception("Unexpected end of CBOR data");
        }
        std::string s(reinterpret_cast<const char *>(it), len);
        it += len;
        return CborNode(std::move(s));
    }
    case major::array: {
        if (additionalInfo == info::indefinite) {
            CborNode n;
            n.type = CborNode::Array;
            while (it < end) {
                if (*it == simple::break_code) {
                    ++it;
                    break;
                }
                n.arr.push_back(parseCborNode(it, end));
            }
            return n;
        }
        uint64_t count = decodeArg(it, end, additionalInfo);
        CborNode n;
        n.type = CborNode::Array;
        n.arr.reserve(static_cast<size_t>(count));
        for (uint64_t i = 0; i < count; ++i) {
            n.arr.push_back(parseCborNode(it, end));
        }
        return n;
    }
    case major::map: {
        if (additionalInfo == info::indefinite) {
            CborNode n;
            n.type = CborNode::Map;
            while (it < end) {
                if (*it == simple::break_code) {
                    ++it;
                    break;
                }
                CborNode keyNode = parseCborNode(it, end);
                if (keyNode.type != CborNode::Text) {
                    throw Exception("Expected text key in CBOR map");
                }
                CborNode valNode = parseCborNode(it, end);
                n.obj.emplace_back(std::move(keyNode.s), std::move(valNode));
            }
            return n;
        }
        uint64_t count = decodeArg(it, end, additionalInfo);
        CborNode n;
        n.type = CborNode::Map;
        n.obj.reserve(static_cast<size_t>(count));
        for (uint64_t i = 0; i < count; ++i) {
            CborNode keyNode = parseCborNode(it, end);
            if (keyNode.type != CborNode::Text) {
                throw Exception("Expected text key in CBOR map");
            }
            CborNode valNode = parseCborNode(it, end);
            n.obj.emplace_back(std::move(keyNode.s), std::move(valNode));
        }
        return n;
    }
    case major::tag: {
        uint64_t tagVal = decodeArg(it, end, additionalInfo);
        (void)tagVal;
        return parseCborNode(it, end);
    }
    case major::simple: {
        switch (additionalInfo) {
        case simple::false_value:
            return CborNode(false);
        case simple::true_value:
            return CborNode(true);
        case simple::null_value:
            return CborNode();
        case simple::float16: {
            uint16_t half = readBe16(it, end);
            CborNode n;
            n.type = CborNode::Float;
            n.d = decode_half(half);
            return n;
        }
        case simple::float32: {
            uint32_t bits = readBe32(it, end);
            float f;
            std::memcpy(&f, &bits, 4);
            CborNode n;
            n.type = CborNode::Float;
            n.d = static_cast<double>(f);
            return n;
        }
        case simple::float64: {
            uint64_t bits = readBe64(it, end);
            double d;
            std::memcpy(&d, &bits, 8);
            CborNode n;
            n.type = CborNode::Float;
            n.d = d;
            return n;
        }
        default:
            throw Exception("Unsupported CBOR simple value");
        }
    }
    default:
        throw Exception("Unknown CBOR major type");
    }
}

inline CborNode parseCbor(const std::string &buffer)
{
    const auto *it = reinterpret_cast<const uint8_t *>(buffer.data());
    const auto *end = it + buffer.size();
    return parseCborNode(it, end);
}

} // namespace detail

void CborOutputArchive::saveInt(int64_t val)
{
    using namespace detail::cbor;
    if (val >= 0) {
        detail::encodeArg(major::uint, static_cast<uint64_t>(val), itsBuffer,
                          itsPos);
    }
    else {
        detail::encodeArg(major::nint, static_cast<uint64_t>(-1 - val),
                          itsBuffer, itsPos);
    }
}

void CborOutputArchive::saveUint(uint64_t val)
{
    detail::encodeArg(detail::cbor::major::uint, val, itsBuffer, itsPos);
}

CborOutputArchive::CborOutputArchive(std::ostream &stream, Options const &)
    : OutputArchive<CborOutputArchive>(this), itsStream(stream),
      itsNextName(nullptr), itsPos(0)
{
    itsBuffer.reserve(4096);
    itsNodeStack.push(NodeType::StartObject);
    itsNameCounter.push(0);
}

CborOutputArchive::~CborOutputArchive() CEREAL_NOEXCEPT
{
    using namespace detail::cbor;
    while (!itsNodeStack.empty()) {
        auto &top = itsNodeStack.top();
        switch (top) {
        case NodeType::InArray:
        case NodeType::InObject:
            detail::dumpByte(simple::break_code, itsBuffer, itsPos);
            break;
        case NodeType::StartArray:
            detail::dumpByte(initial_byte(major::array, 0), itsBuffer, itsPos);
            break;
        case NodeType::StartObject:
            detail::dumpByte(initial_byte(major::map, 0), itsBuffer, itsPos);
            break;
        }
        itsNodeStack.pop();
        if (!itsNameCounter.empty()) {
            itsNameCounter.pop();
        }
    }
    itsStream.write(itsBuffer.data(), itsBuffer.size());
}

void CborOutputArchive::saveBinaryValue(const void *data, size_t size)
{
    detail::encodeArg(detail::cbor::major::bstr, size, itsBuffer, itsPos);
    if (size > 0) {
        ensureCapacity(size);
        std::memcpy(&itsBuffer[itsPos], data, size);
        itsPos += size;
    }
}

void CborOutputArchive::saveBinaryValue(const void *data, size_t size,
                                        const char *name)
{
    if (name) {
        setNextName(name);
    }
    writeName();
    saveBinaryValue(data, size);
}

void CborOutputArchive::startNode()
{
    writeName();
    itsNodeStack.push(NodeType::StartObject);
    itsNameCounter.push(0);
}

void CborOutputArchive::finishNode()
{
    using namespace detail::cbor;

    switch (itsNodeStack.top()) {
    case NodeType::StartArray:
        detail::dumpByte(initial_byte(major::array, 0), itsBuffer, itsPos);
        break;
    case NodeType::StartObject:
        detail::dumpByte(initial_byte(major::map, 0), itsBuffer, itsPos);
        break;
    case NodeType::InArray:
    case NodeType::InObject:
        detail::dumpByte(simple::break_code, itsBuffer, itsPos);
        break;
    }

    itsNodeStack.pop();
    itsNameCounter.pop();
}

void CborOutputArchive::saveValue(bool b)
{
    using namespace detail::cbor;
    detail::dumpByte(initial_byte(major::simple,
                                  b ? simple::true_value : simple::false_value),
                     itsBuffer, itsPos);
}

void CborOutputArchive::saveValue(int i)
{
    saveInt(static_cast<int64_t>(i));
}

void CborOutputArchive::saveValue(unsigned u)
{
    saveUint(static_cast<uint64_t>(u));
}

void CborOutputArchive::saveValue(int64_t i64)
{
    saveInt(i64);
}

void CborOutputArchive::saveValue(uint64_t u64)
{
    saveUint(u64);
}

void CborOutputArchive::saveValue(double d)
{
    using namespace detail::cbor;
    uint64_t bits;
    std::memcpy(&bits, &d, 8);
    detail::dumpByte(initial_byte(major::simple, simple::float64), itsBuffer,
                     itsPos);
    detail::dumpBe64(bits, itsBuffer, itsPos);
}

void CborOutputArchive::saveValue(std::string const &s)
{
    detail::encodeArg(detail::cbor::major::tstr, s.size(), itsBuffer, itsPos);
    if (!s.empty()) {
        ensureCapacity(s.size());
        std::memcpy(&itsBuffer[itsPos], s.data(), s.size());
        itsPos += s.size();
    }
}

void CborOutputArchive::saveValue(char const *s)
{
    saveValue(std::string(s));
}

void CborOutputArchive::saveValue(std::nullptr_t)
{
    using namespace detail::cbor;
    detail::dumpByte(initial_byte(major::simple, simple::null_value), itsBuffer,
                     itsPos);
}

void CborOutputArchive::writeName()
{
    using namespace detail::cbor;
    NodeType &nodeType = itsNodeStack.top();

    if (nodeType == NodeType::StartArray) {
        detail::dumpByte(initial_byte(major::array, info::indefinite),
                         itsBuffer, itsPos);
        nodeType = NodeType::InArray;
    }
    else if (nodeType == NodeType::StartObject) {
        detail::dumpByte(initial_byte(major::map, info::indefinite), itsBuffer,
                         itsPos);
        nodeType = NodeType::InObject;
    }

    if (nodeType == NodeType::InArray) {
        return;
    }

    if (itsNextName != nullptr) {
        size_t len = std::strlen(itsNextName);
        detail::encodeArg(major::tstr, len, itsBuffer, itsPos);
        if (len > 0) {
            ensureCapacity(len);
            std::memcpy(&itsBuffer[itsPos], itsNextName, len);
            itsPos += len;
        }
        itsNextName = nullptr;
    }
    else {
        std::string name =
            "value" + std::to_string(itsNameCounter.top()++) + "\0";
        size_t len = name.size();
        detail::encodeArg(major::tstr, len, itsBuffer, itsPos);
        ensureCapacity(len);
        std::memcpy(&itsBuffer[itsPos], name.data(), len);
        itsPos += len;
    }
}

void CborOutputArchive::makeArray()
{
    itsNodeStack.top() = NodeType::StartArray;
}

void CborOutputArchive::ensureCapacity(size_t additional)
{
    size_t required = itsPos + additional;
    if (required > itsBuffer.size()) {
        itsBuffer.resize(required);
    }
}

CborInputArchive::CborInputArchive(std::istream &stream)
    : InputArchive<CborInputArchive>(this), itsNextName(nullptr),
      itsKeyNotFound(false)
{
    std::string buffer(std::istreambuf_iterator<char>(stream), {});
    itsRoot = detail::parseCbor(buffer);

    if (itsRoot.type == detail::CborNode::Array) {
        itsIteratorStack.emplace_back(&itsRoot, Iterator::ArrayTag{});
    }
    else {
        itsIteratorStack.emplace_back(&itsRoot, Iterator::ObjectTag{});
    }
}

bool CborInputArchive::hasName(const char *name) const
{
    if (name && !itsIteratorStack.empty()) {
        auto const actualName = itsIteratorStack.back().name();
        if (actualName && std::strcmp(name, actualName) == 0) {
            return true;
        }
        return itsIteratorStack.back().hasName(name);
    }
    return false;
}

void CborInputArchive::loadBinaryValue(void *data, size_t size)
{
    search();
    if (itsKeyNotFound) {
        itsKeyNotFound = false;
        return;
    }

    auto &val = itsIteratorStack.back().value();
    if (val.type != detail::CborNode::Bytes) {
        throw Exception("Expected CBOR byte string for binary data");
    }
    if (val.bin.size() != size) {
        throw Exception("Binary data size mismatch");
    }

    std::memcpy(data, val.bin.data(), size);
    ++itsIteratorStack.back();
    itsNextName = nullptr;
}

void CborInputArchive::loadBinaryValue(void *data, size_t size,
                                       const char *name)
{
    if (name) {
        itsNextName = name;
    }
    loadBinaryValue(data, size);
}

void CborInputArchive::search()
{
    if (itsIteratorStack.back().isMissing()) {
        itsKeyNotFound = true;
        itsNextName = nullptr;
        return;
    }

    auto localNextName = itsNextName;
    itsNextName = nullptr;

    if (localNextName) {
        auto const actualName = itsIteratorStack.back().name();

        if (!actualName || std::strcmp(localNextName, actualName) != 0) {
            if (!itsIteratorStack.back().search(localNextName)) {
                if (m_ignoreMissingKeys) {
                    itsKeyNotFound = true;
                }
                else {
                    throw Exception("CBOR Parsing failed - provided NVP (" +
                                    std::string(localNextName) + ") not found");
                }
            }
        }
    }
}

void CborInputArchive::startNode()
{
    search();

    if (itsKeyNotFound) {
        itsIteratorStack.emplace_back(nullptr, Iterator::MissingTag{});
        itsKeyNotFound = false;
        return;
    }

    auto &current = itsIteratorStack.back().mutableValue();
    if (current.type == detail::CborNode::Array) {
        itsIteratorStack.emplace_back(&current, Iterator::ArrayTag{});
    }
    else {
        itsIteratorStack.emplace_back(&current, Iterator::ObjectTag{});
    }
}

void CborInputArchive::finishNode()
{
    bool wasMissing = itsIteratorStack.back().isMissing();
    itsIteratorStack.pop_back();
    if (!wasMissing) {
        ++itsIteratorStack.back();
    }
}

void CborInputArchive::loadValue(bool &val)
{
    search();
    if (itsKeyNotFound) {
        itsKeyNotFound = false;
        return;
    }
    auto &v = itsIteratorStack.back().value();
    if (v.type != detail::CborNode::Bool) {
        throw Exception("Expected boolean in CBOR");
    }
    val = v.b;
    ++itsIteratorStack.back();
}

void CborInputArchive::loadValue(int64_t &val)
{
    search();
    if (itsKeyNotFound) {
        itsKeyNotFound = false;
        return;
    }
    val = readInt();
    ++itsIteratorStack.back();
}

void CborInputArchive::loadValue(uint64_t &val)
{
    search();
    if (itsKeyNotFound) {
        itsKeyNotFound = false;
        return;
    }
    val = readUint();
    ++itsIteratorStack.back();
}

void CborInputArchive::loadValue(float &val)
{
    search();
    if (itsKeyNotFound) {
        itsKeyNotFound = false;
        return;
    }
    val = static_cast<float>(readNumber());
    ++itsIteratorStack.back();
}

void CborInputArchive::loadValue(double &val)
{
    search();
    if (itsKeyNotFound) {
        itsKeyNotFound = false;
        return;
    }
    val = readNumber();
    ++itsIteratorStack.back();
}

void CborInputArchive::loadValue(std::string &val)
{
    search();
    if (itsKeyNotFound) {
        itsKeyNotFound = false;
        return;
    }
    auto &v = itsIteratorStack.back().value();
    if (v.type != detail::CborNode::Text) {
        throw Exception("Expected string in CBOR");
    }
    val = v.s;
    ++itsIteratorStack.back();
}

void CborInputArchive::loadValue(std::nullptr_t &)
{
    search();
    if (itsKeyNotFound) {
        itsKeyNotFound = false;
        return;
    }
    if (!itsIteratorStack.back().value().isNull()) {
        throw Exception("Expected null value in CBOR");
    }
    ++itsIteratorStack.back();
}

double CborInputArchive::readNumber()
{
    auto &v = itsIteratorStack.back().value();
    switch (v.type) {
    case detail::CborNode::Int:
        return static_cast<double>(v.i);
    case detail::CborNode::Uint:
        return static_cast<double>(v.u);
    case detail::CborNode::Float:
        return v.d;
    default:
        throw Exception("Expected numeric value in CBOR");
    }
}

int64_t CborInputArchive::readInt()
{
    auto &v = itsIteratorStack.back().value();
    switch (v.type) {
    case detail::CborNode::Int:
        return v.i;
    case detail::CborNode::Uint:
        if (v.u > static_cast<uint64_t>(std::numeric_limits<int64_t>::max())) {
            throw Exception("CBOR uint value out of range for int64");
        }
        return static_cast<int64_t>(v.u);
    case detail::CborNode::Float:
        return static_cast<int64_t>(v.d);
    default:
        throw Exception("Expected numeric value in CBOR");
    }
}

uint64_t CborInputArchive::readUint()
{
    auto &v = itsIteratorStack.back().value();
    switch (v.type) {
    case detail::CborNode::Int:
        if (v.i < 0) {
            throw Exception("CBOR negative value out of range for uint64");
        }
        return static_cast<uint64_t>(v.i);
    case detail::CborNode::Uint:
        return v.u;
    case detail::CborNode::Float:
        return static_cast<uint64_t>(v.d);
    default:
        throw Exception("Expected numeric value in CBOR");
    }
}

void CborInputArchive::loadSize(size_type &size)
{
    if (itsIteratorStack.back().isMissing()) {
        size = 0;
        return;
    }
    size = static_cast<size_type>(itsIteratorStack.back().size());
}
} // namespace cereal
