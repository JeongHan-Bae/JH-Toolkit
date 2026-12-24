#define TINY_TEST_MAIN
#include "jh/test/tiny_test/tiny_test.hpp"

namespace test::tiny_test {
    using namespace jh::test::tiny_test;
} // namespace test::tiny_test

#include <array>
#include <string>
#include <string_view>
#include <sstream>
#include <stdexcept>
#include <type_traits>

#include "jh/metax/lookup_map.h"
#include "jh/pods/string_view.h"
#include "jh/pods/array.h"
#include "jh/metax/t_str.h"
#include "jh/metax/hash.h"


/// @brief Compile-time Hash Wrapper for POD
template<jh::meta::c_hash Algo = jh::meta::c_hash::fnv1a64>
struct brute_hash {
    template<jh::pod::pod_like T>
    constexpr size_t operator()(const T &t) const noexcept {
        auto bytes = std::bit_cast<std::array<uint8_t, sizeof(T)>>(t);
        return jh::meta::hash(Algo, bytes.data(), bytes.size());
    }
};

struct throwing_lookup_key {
    inline static bool throw_on_copy = false;
    inline static bool throw_on_equal = false;
    int value;

    throwing_lookup_key() noexcept : value(0) {}
    explicit throwing_lookup_key(const int current) noexcept : value(current) {}
    throwing_lookup_key(const throwing_lookup_key &other) : value(other.value) {
        if (throw_on_copy) throw std::runtime_error("lookup key copy failed");
    }
    throwing_lookup_key &operator=(const throwing_lookup_key &other) {
        if (throw_on_copy) throw std::runtime_error("lookup key assignment failed");
        value = other.value;
        return *this;
    }
    friend bool operator==(const throwing_lookup_key &lhs, const throwing_lookup_key &rhs) {
        if (throw_on_equal) throw std::runtime_error("lookup key comparison failed");
        return lhs.value == rhs.value;
    }
};

struct int_hash_nothrow {
    std::size_t operator()(const int value) const noexcept { return static_cast<std::size_t>(value); }
};

struct int_hash_throwing {
    inline static bool throw_on_hash = false;
    std::size_t operator()(const int value) const {
        if (throw_on_hash) throw std::runtime_error("lookup hash failed");
        return static_cast<std::size_t>(value);
    }
};

struct key_hash_nothrow {
    std::size_t operator()(const throwing_lookup_key &key) const noexcept {
        return static_cast<std::size_t>(key.value);
    }
};


namespace test {
void tiny_test_case_1() {
    using namespace std::literals;

    constexpr auto map = jh::meta::make_lookup_map(
        std::array{
            std::pair{"red"sv, 1},
            std::pair{"green"sv, 2},
            std::pair{"blue"sv, 3},
        },
        -1);
    jh::test::tiny_test::expect(static_cast<bool>((map[jh::immutable_str("blue")] == 3)), "map[jh::immutable_str<>(\"blue\")] == 3");
    jh::test::tiny_test::expect(map[jh::immutable_str<true>("blue")] == 3, "trim policy key is accepted");
    jh::test::tiny_test::expect(map[jh::immutable_str<false>("blue")] == 3, "raw policy key is accepted");

}
} // namespace test
template<>
struct jh::test::tiny_test::test<"lookup_map accepts immutable_str runtime keys">
    : jh::test::tiny_test::test_definition<"lookup_map accepts immutable_str runtime keys", &::test::tiny_test_case_1> {};
template<>
struct jh::test::tiny_test::session<"test module test_lookup_map case 1">
    : jh::test::tiny_test::session_definition<
          "test module test_lookup_map case 1", jh::test::tiny_test::test<"lookup_map accepts immutable_str runtime keys">
      > {};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_lookup_map case 1"> registration_1{};
} // namespace test



namespace test {
void tiny_test_case_2() {
    using namespace std::literals;
    using jh::pod::string_view;
    using namespace jh::pod::literals;

    constexpr auto color_map = jh::meta::make_lookup_map(
            std::array{
                    std::pair{"red"sv,   1},
                    std::pair{"green"sv, 2},
                    std::pair{"blue"sv,  3},
            },
            -1
    );

    struct T { const char* k; int v; };
    T list[] = {
            {"red", 1},
            {"green", 2},
            {"blue", 3},
            {"purple", -1}
    };

    for (auto &t : list) {
        jh::pod::string_view ks{t.k, std::strlen(t.k)};
        jh::test::tiny_test::expect(static_cast<bool>((color_map[ks] == t.v)), "color_map[ks] == t.v");
    }

}
} // namespace test
template<>
struct jh::test::tiny_test::test<" Compile-Time Construction with Runtime Verification">
    : jh::test::tiny_test::test_definition<" Compile-Time Construction with Runtime Verification", &::test::tiny_test_case_2> {};
template<>
struct jh::test::tiny_test::session<"test module test_lookup_map case 2">
    : jh::test::tiny_test::session_definition<
          "test module test_lookup_map case 2", jh::test::tiny_test::test<" Compile-Time Construction with Runtime Verification">
      > {};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_lookup_map case 2"> registration_2{};
} // namespace test



namespace test {
void tiny_test_case_3() {
    using namespace std::literals;

    auto m = jh::meta::lookup_map{
            std::array{
                    std::pair{"red"sv,   1},
                    std::pair{"green"sv, 2},
                    std::pair{"blue"sv,  3},
            },
            -1
    };

    struct T { std::string k; int v; };
    T list[] = {
            {"red", 1},
            {"green", 2},
            {"blue", 3},
            {"purple", -1}
    };

    for (auto &t : list) {
        std::string_view v = t.k;
        jh::test::tiny_test::expect(static_cast<bool>((m[v] == t.v)), "m[v] == t.v");
    }

}
} // namespace test
template<>
struct jh::test::tiny_test::test<"Runtime Construction (CTAD) with Runtime Verification">
    : jh::test::tiny_test::test_definition<"Runtime Construction (CTAD) with Runtime Verification", &::test::tiny_test_case_3> {};
template<>
struct jh::test::tiny_test::session<"test module test_lookup_map case 3">
    : jh::test::tiny_test::session_definition<
          "test module test_lookup_map case 3", jh::test::tiny_test::test<"Runtime Construction (CTAD) with Runtime Verification">
      > {};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_lookup_map case 3"> registration_3{};
} // namespace test



namespace test {
void tiny_test_case_4() {
    using namespace std::literals;

    constexpr auto map = jh::meta::make_lookup_map(
        std::array{
            std::pair{"red"sv, 1},
            std::pair{"green"sv, 2},
            std::pair{"blue"sv, 3},
        },
        -1);

    const std::string purple{"purple"};
    jh::test::tiny_test::expect(static_cast<bool>((map[jh::meta::TStr{"green"}] == 2)), "map[jh::meta::TStr{\"green\"}] == 2");
    jh::test::tiny_test::expect(static_cast<bool>((map[purple] == -1)), "map[purple] == -1");

}
} // namespace test
template<>
struct jh::test::tiny_test::test<"lookup_map accepts runtime TStr and std::string keys">
    : jh::test::tiny_test::test_definition<"lookup_map accepts runtime TStr and std::string keys", &::test::tiny_test_case_4> {};
template<>
struct jh::test::tiny_test::session<"test module test_lookup_map case 4">
    : jh::test::tiny_test::session_definition<
          "test module test_lookup_map case 4", jh::test::tiny_test::test<"lookup_map accepts runtime TStr and std::string keys">
      > {};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_lookup_map case 4"> registration_4{};
} // namespace test



namespace test {
void tiny_test_case_5() {
    using namespace std::literals;

    constexpr auto m = jh::meta::make_lookup_map(
            std::array{
                    std::pair{"red"sv,   1},
                    std::pair{"green"sv, 2},
                    std::pair{"blue"sv,  3}
            },
            -1
    );

    std::ostringstream out;

    struct T { const char* k; int v; };
    T list[] = {
            {"red", 1},
            {"green", 2},
            {"blue", 3},
            {"purple", -1}
    };

    for (auto &t : list) {
        int value = m[std::string_view(t.k)];
        out << t.k << " -> " << value << "\n";
    }

    jh::test::tiny_test::expect(static_cast<bool>((out.str() ==
            "red -> 1\n"
            "green -> 2\n"
            "blue -> 3\n"
            "purple -> -1\n")), "out.str() ==\n            \"red -> 1\\n\"\n            \"green -> 2\\n\"\n            \"blue -> 3\\n\"\n            \"purple -> -1\\n\"");

}
} // namespace test
template<>
struct jh::test::tiny_test::test<"Simulated output with ostringstream">
    : jh::test::tiny_test::test_definition<"Simulated output with ostringstream", &::test::tiny_test_case_5> {};
template<>
struct jh::test::tiny_test::session<"test module test_lookup_map case 5">
    : jh::test::tiny_test::session_definition<
          "test module test_lookup_map case 5", jh::test::tiny_test::test<"Simulated output with ostringstream">
      > {};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_lookup_map case 5"> registration_5{};
} // namespace test



namespace test {
void tiny_test_case_6() {
    using jh::pod::array;

    constexpr auto m = jh::meta::lookup_map(
            std::array{
                    std::pair{array<char, 6>{"red"},   1},
                    std::pair{array<char, 6>{"green"}, 2},
                    std::pair{array<char, 6>{"blue"},  3},
            },
            -2,
            brute_hash<>{}
    );

    jh::test::tiny_test::expect(static_cast<bool>((m[array<char, 6>{"red"}] == 1)), "m[array<char, 6>{\"red\"}] == 1");
    jh::test::tiny_test::expect(static_cast<bool>((m[array<char, 6>{"green"}] == 2)), "m[array<char, 6>{\"green\"}] == 2");
    jh::test::tiny_test::expect(static_cast<bool>((m[array<char, 6>{"blue"}] == 3)), "m[array<char, 6>{\"blue\"}] == 3");
    jh::test::tiny_test::expect(static_cast<bool>((m[array<char, 6>{"xxxxx"}] == -2)), "m[array<char, 6>{\"xxxxx\"}] == -2");

}
} // namespace test
template<>
struct jh::test::tiny_test::test<"POD array key with brute hash">
    : jh::test::tiny_test::test_definition<"POD array key with brute hash", &::test::tiny_test_case_6> {};
template<>
struct jh::test::tiny_test::session<"test module test_lookup_map case 6">
    : jh::test::tiny_test::session_definition<
          "test module test_lookup_map case 6", jh::test::tiny_test::test<"POD array key with brute hash">
      > {};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_lookup_map case 6"> registration_6{};
} // namespace test

static_assert(noexcept(std::declval<const jh::meta::lookup_map<int, int, 1, int_hash_nothrow> &>()[1]));
static_assert(!noexcept(std::declval<const jh::meta::lookup_map<int, int, 1, int_hash_throwing> &>()[1]));
static_assert(!noexcept(std::declval<const jh::meta::lookup_map<
        throwing_lookup_key, int, 1, key_hash_nothrow> &>()[std::declval<const throwing_lookup_key &>()]));

namespace test {
    void lookup_map_propagates_conditional_lookup_exceptions() {
        using hash_map = jh::meta::lookup_map<int, int, 1, int_hash_throwing>;
        const std::array hash_entries{std::pair{1, 10}};
        const hash_map hashed{hash_entries, -1, int_hash_throwing{}};
        int_hash_throwing::throw_on_hash = true;
        jh::test::tiny_test::expect_throw<std::runtime_error>(
                [&] { static_cast<void>(hashed[1]); },
                "throwing hash exception propagates from lookup");
        int_hash_throwing::throw_on_hash = false;

        using key_map = jh::meta::lookup_map<throwing_lookup_key, int, 1, key_hash_nothrow>;
        const std::array key_entries{std::pair{throwing_lookup_key{2}, 20}};
        const key_map keyed{key_entries, -1, key_hash_nothrow{}};
        const throwing_lookup_key query{2};

        throwing_lookup_key::throw_on_copy = true;
        jh::test::tiny_test::expect_throw<std::runtime_error>(
                [&] { static_cast<void>(keyed[query]); },
                "throwing canonical conversion copy propagates from lookup");
        throwing_lookup_key::throw_on_copy = false;

        throwing_lookup_key::throw_on_equal = true;
        jh::test::tiny_test::expect_throw<std::runtime_error>(
                [&] { static_cast<void>(keyed[query]); },
                "throwing equality exception propagates from lookup");
        throwing_lookup_key::throw_on_equal = false;

        const jh::meta::lookup_map<int, int, 1, int_hash_nothrow> nothrow_map{
                std::array{std::pair{3, 30}}, -1, int_hash_nothrow{}};
        jh::test::tiny_test::expect(nothrow_map[3] == 30,
                                    "nothrow lookup remains usable");
    }
} // namespace test
template<>
struct jh::test::tiny_test::test<"lookup_map propagates conditional operation exceptions">
    : jh::test::tiny_test::test_definition<
          "lookup_map propagates conditional operation exceptions",
          &::test::lookup_map_propagates_conditional_lookup_exceptions> {};
template<>
struct jh::test::tiny_test::session<"test module test_lookup_map case 7">
    : jh::test::tiny_test::session_definition<
          "test module test_lookup_map case 7",
          jh::test::tiny_test::test<"lookup_map propagates conditional operation exceptions">> {};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_lookup_map case 7"> registration_7{};
} // namespace test

