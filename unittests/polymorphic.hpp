#ifndef CEREAL_TEST_POLYMORPHIC_H_
#define CEREAL_TEST_POLYMORPHIC_H_
#include "common.hpp"

#if CEREAL_THREAD_SAFE
#include <future>
#include <mutex>
#endif

// Single inheritance: PolyBase -> PolyDerived
struct PolyBase
{
  PolyBase() = default;
  PolyBase(int xx, float yy) : x(xx), y(yy) {}
  virtual ~PolyBase() = default;

  int x = 0;
  float y = 0.0f;

  template <class Archive>
  void serialize(Archive &ar)
  {
    ar(x, y);
  }

  virtual void foo() = 0;

  bool operator==(PolyBase const &other) const
  {
    return x == other.x && std::abs(y - other.y) < 1e-5f;
  }
};

struct PolyDerived : PolyBase
{
  PolyDerived() = default;
  PolyDerived(int xx, float yy, bool aa, double bb)
      : PolyBase(xx, yy), a(aa), b(bb) {}
  ~PolyDerived() override = default;

  bool a = false;
  double b = 0.0;

  template <class Archive>
  void serialize(Archive &ar)
  {
    ar(cereal::base_class<PolyBase>(this), a, b);
  }

  bool operator==(PolyDerived const &other) const
  {
    return PolyBase::operator==(other) && a == other.a &&
           std::abs(b - other.b) < 1e-5;
  }

  void foo() override {}
};

CEREAL_REGISTER_TYPE(PolyDerived)

// Multi-level inheritance: PolyGrandBase -> PolyMidBase -> PolyLeaf
struct PolyGrandBase
{
  virtual ~PolyGrandBase() = default;
  virtual int id() const = 0;
  long w = 0;

  template <class Archive>
  void serialize(Archive &ar)
  {
    ar(w);
  }
};

struct PolyMidBase : PolyGrandBase
{
  int x = 0;

  template <class Archive>
  void serialize(Archive &ar)
  {
    ar(cereal::base_class<PolyGrandBase>(this), x);
  }
};

struct PolyLeaf : PolyMidBase
{
  PolyLeaf() = default;
  PolyLeaf(long ww, int xx, std::string zz) : z(std::move(zz))
  {
    w = ww;
    x = xx;
  }

  std::string z;

  int id() const override { return x; }

  template <class Archive>
  void serialize(Archive &ar)
  {
    ar(cereal::base_class<PolyMidBase>(this), z);
  }

  bool operator==(PolyLeaf const &other) const
  {
    return w == other.w && x == other.x && z == other.z;
  }
};

CEREAL_REGISTER_TYPE(PolyLeaf)
CEREAL_REGISTER_POLYMORPHIC_RELATION(PolyGrandBase, PolyMidBase)
CEREAL_REGISTER_POLYMORPHIC_RELATION(PolyMidBase, PolyLeaf)

// Multiple non-virtual inheritance + shared_ptr deduplication across bases
struct PolyMI1
{
  virtual ~PolyMI1() = default;
  virtual int getA() const = 0;
  int a = 0;

  template <class Archive>
  void serialize(Archive &ar)
  {
    ar(a);
  }
};

struct PolyMI2
{
  virtual ~PolyMI2() = default;
  virtual double getB() const = 0;
  double b = 0.0;

  template <class Archive>
  void serialize(Archive &ar)
  {
    ar(b);
  }
};

struct PolyMIDerived : PolyMI1, PolyMI2
{
  PolyMIDerived() = default;
  PolyMIDerived(int aa, double bb, std::string cc) : c(std::move(cc))
  {
    a = aa;
    b = bb;
  }

  std::string c;

  int getA() const override { return a; }
  double getB() const override { return b; }

  template <class Archive>
  void serialize(Archive &ar)
  {
    ar(cereal::base_class<PolyMI1>(this),
       cereal::base_class<PolyMI2>(this),
       c);
  }

  bool operator==(PolyMIDerived const &other) const
  {
    return a == other.a && std::abs(b - other.b) < 1e-5 && c == other.c;
  }
};

CEREAL_REGISTER_TYPE(PolyMIDerived)

// enable_shared_from_this (verifies aliasing shared_ptr avoids UB)
struct PolyESFT : std::enable_shared_from_this<PolyESFT>
{
  virtual ~PolyESFT() = default;
  virtual void ping() = 0;
};

struct PolyDerivedESFT : PolyESFT
{
  PolyDerivedESFT() = default;
  explicit PolyDerivedESFT(int xx) : x(xx) {}

  int x = 0;
  std::vector<std::shared_ptr<PolyESFT>> children;

  void ping() override {}

  template <class Archive>
  void serialize(Archive &ar)
  {
    ar(x, children);
  }

  bool operator==(PolyDerivedESFT const &other) const
  {
    if (x != other.x || children.size() != other.children.size()) {
      return false;
    }
    for (size_t i = 0; i < children.size(); ++i) {
      auto const *lhs = dynamic_cast<PolyDerivedESFT const *>(children[i].get());
      auto const *rhs =
          dynamic_cast<PolyDerivedESFT const *>(other.children[i].get());
      if (!lhs || !rhs || !(*lhs == *rhs)) {
        return false;
      }
    }
    return true;
  }
};

CEREAL_REGISTER_TYPE(PolyDerivedESFT)
CEREAL_REGISTER_POLYMORPHIC_RELATION(PolyESFT, PolyDerivedESFT)

// Type name & alias
struct PolyAliasBase
{
  virtual ~PolyAliasBase() = default;
  virtual void foo() = 0;
};

struct PolyAliasNew : PolyAliasBase
{
  PolyAliasNew() = default;
  explicit PolyAliasNew(int v) : value(v) {}

  void foo() override {}

  template <class Archive>
  void serialize(Archive &ar)
  {
    ar(value);
  }

  int value = 0;
};

CEREAL_REGISTER_TYPE_WITH_NAME(PolyAliasNew, "PolyAliasNew")
CEREAL_REGISTER_TYPE_ALIAS(PolyAliasNew, "PolyAliasOld")
CEREAL_REGISTER_POLYMORPHIC_RELATION(PolyAliasBase, PolyAliasNew)

inline std::ostream &operator<<(std::ostream &os, PolyDerived const &s)
{
  return os << "[x: " << s.x << " y: " << s.y << " a: " << s.a << " b: " << s.b
            << "]";
}

inline std::ostream &operator<<(std::ostream &os, PolyLeaf const &s)
{
  return os << "[w: " << s.w << " x: " << s.x << " z: " << s.z << "]";
}

inline std::ostream &operator<<(std::ostream &os, PolyMIDerived const &s)
{
  return os << "[a: " << s.a << " b: " << s.b << " c: " << s.c << "]";
}

inline std::ostream &operator<<(std::ostream &os, PolyDerivedESFT const &s)
{
  return os << "[x: " << s.x << " children: " << s.children.size() << "]";
}

template <class IArchive, class OArchive>
inline void test_polymorphic()
{
  std::random_device rd;
  std::mt19937 gen(rd());

#if CEREAL_THREAD_SAFE
  static std::mutex testMutex;
#endif

  auto rngB = [&]() { return random_value<int>(gen) % 2 == 0; };
  auto rngI = [&]() { return random_value<int>(gen); };
  auto rngL = [&]() { return random_value<long>(gen); };
  auto rngF = [&]() { return random_value<float>(gen); };
  auto rngD = [&]() { return random_value<double>(gen); };

  for (int ii = 0; ii < 50; ++ii) {
    std::shared_ptr<PolyBase> o_shared =
        std::make_shared<PolyDerived>(rngI(), rngF(), rngB(), rngD());
    std::shared_ptr<PolyBase const> o_sharedC =
        std::make_shared<PolyDerived const>(rngI(), rngF(), rngB(), rngD());
    std::shared_ptr<PolyBase> o_null;

    std::weak_ptr<PolyBase> o_weak = o_shared;
    std::weak_ptr<PolyBase const> o_weakC = o_sharedC;

    // Exact-type fast path (msb2_32bit)
    auto o_exact =
        std::make_shared<PolyDerived>(rngI(), rngF(), rngB(), rngD());

    // Multi-level inheritance
    std::shared_ptr<PolyGrandBase> o_leaf =
        std::make_shared<PolyLeaf>(rngL(), rngI(), random_basic_string<char>(gen));
    std::weak_ptr<PolyGrandBase> o_weakLeaf = o_leaf;

    // Multiple non-virtual inheritance + cross-base deduplication
    auto o_mi = std::make_shared<PolyMIDerived>(
        rngI(), rngD(), random_basic_string<char>(gen));
    std::shared_ptr<PolyMI1> o_mi1 = o_mi;
    std::shared_ptr<PolyMI2> o_mi2 = o_mi;

    // enable_shared_from_this
    auto esftDerived = std::make_shared<PolyDerivedESFT>(rngI());
    esftDerived->children.emplace_back(std::make_shared<PolyDerivedESFT>(rngI()));
    std::shared_ptr<PolyESFT> o_esft = esftDerived;
    std::shared_ptr<PolyESFT const> o_esftC =
        std::make_shared<PolyDerivedESFT const>(rngI());

    std::ostringstream os;
    {
      OArchive oar(os);
      oar(o_shared, o_sharedC, o_null);
      oar(o_weak, o_weakC);
      oar(o_exact);
      oar(o_leaf, o_weakLeaf);
      oar(o_mi1, o_mi2, o_mi);
      oar(o_esft, o_esftC);
    }

    // Verify saving did NOT corrupt enable_shared_from_this on originals.
    auto origSelf = o_esft->shared_from_this();
    auto origSelfC = o_esftC->shared_from_this();

    decltype(o_shared) i_shared;
    decltype(o_sharedC) i_sharedC;
    decltype(o_null) i_null;
    decltype(o_weak) i_weak;
    decltype(o_weakC) i_weakC;
    decltype(o_exact) i_exact;
    decltype(o_leaf) i_leaf;
    decltype(o_weakLeaf) i_weakLeaf;
    decltype(o_mi1) i_mi1;
    decltype(o_mi2) i_mi2;
    decltype(o_mi) i_mi;
    decltype(o_esft) i_esft;
    decltype(o_esftC) i_esftC;

    std::istringstream is(os.str());
    {
      IArchive iar(is);
      iar(i_shared, i_sharedC, i_null);
      iar(i_weak, i_weakC);
      iar(i_exact);
      iar(i_leaf, i_weakLeaf);
      iar(i_mi1, i_mi2, i_mi);
      iar(i_esft, i_esftC);
    }

    auto i_locked = i_weak.lock();
    auto i_lockedC = i_weakC.lock();
    auto i_lockedLeaf = i_weakLeaf.lock();
    auto loadedSelf = i_esft->shared_from_this();
    auto loadedSelfC = i_esftC->shared_from_this();

#if CEREAL_THREAD_SAFE
    std::lock_guard<std::mutex> lock(testMutex);
#endif

    CHECK(origSelf.get() == o_esft.get());
    CHECK(origSelfC.get() == o_esftC.get());

    CHECK_UNARY_FALSE(i_null);
    CHECK(i_shared.get() == i_locked.get());
    CHECK_EQ(*dynamic_cast<PolyDerived *>(i_shared.get()),
             *dynamic_cast<PolyDerived *>(o_shared.get()));
    CHECK(i_sharedC.get() == i_lockedC.get());
    CHECK_EQ(*dynamic_cast<PolyDerived const *>(i_sharedC.get()),
             *dynamic_cast<PolyDerived const *>(o_sharedC.get()));
    CHECK_EQ(*i_exact, *o_exact);

    CHECK(i_leaf.get() == i_lockedLeaf.get());
    CHECK_EQ(*dynamic_cast<PolyLeaf *>(i_leaf.get()),
             *dynamic_cast<PolyLeaf *>(o_leaf.get()));

    CHECK(static_cast<PolyMI1 *>(i_mi.get()) == i_mi1.get());
    CHECK(static_cast<PolyMI2 *>(i_mi.get()) == i_mi2.get());
    CHECK_EQ(*i_mi, *o_mi);

    CHECK(loadedSelf.get() == i_esft.get());
    CHECK(loadedSelfC.get() == i_esftC.get());
    CHECK_EQ(*dynamic_cast<PolyDerivedESFT *>(i_esft.get()),
             *dynamic_cast<PolyDerivedESFT *>(o_esft.get()));
    CHECK_EQ(*dynamic_cast<PolyDerivedESFT const *>(i_esftC.get()),
             *dynamic_cast<PolyDerivedESFT const *>(o_esftC.get()));
  }
}

#if CEREAL_THREAD_SAFE
template <class IArchive, class OArchive>
inline void test_polymorphic_threading()
{
  std::vector<std::future<bool>> pool;
  for (size_t i = 0; i < 32; ++i) {
    pool.emplace_back(std::async(std::launch::async, []() {
      test_polymorphic<IArchive, OArchive>();
      return true;
    }));
  }
  for (auto &future : pool) {
    CHECK_UNARY(future.get());
  }
}
#endif // CEREAL_THREAD_SAFE

template <class IArchive, class OArchive>
void test_polymorphic_alias()
{
  std::stringstream canonicalStream;
  {
    OArchive oar(canonicalStream);
    std::shared_ptr<PolyAliasBase> ptr = std::make_shared<PolyAliasNew>(42);
    oar(ptr);
  }

  auto legacyData = canonicalStream.str();
  std::string const canonicalName = "PolyAliasNew";
  std::string const legacyName = "PolyAliasOld";
  REQUIRE(canonicalName.size() == legacyName.size());

  auto const namePosition = legacyData.find(canonicalName);
  REQUIRE(namePosition != std::string::npos);
  legacyData.replace(namePosition, canonicalName.size(), legacyName);

  std::shared_ptr<PolyAliasBase> loaded;
  {
    std::stringstream legacyStream(legacyData);
    IArchive iar(legacyStream);
    iar(loaded);
  }

  auto const loadedAlias = std::dynamic_pointer_cast<PolyAliasNew>(loaded);
  REQUIRE(loadedAlias);
  CHECK(loadedAlias->value == 42);

  std::stringstream resavedStream;
  {
    OArchive oar(resavedStream);
    oar(loaded);
  }

  auto const resavedData = resavedStream.str();
  CHECK(resavedData.find(canonicalName) != std::string::npos);
  CHECK(resavedData.find(legacyName) == std::string::npos);
}

#endif // CEREAL_TEST_POLYMORPHIC_H_
