#define TINY_TEST_MAIN

#include "jh/test/tiny_test/tiny_test.hpp"

namespace test::tiny_test {
    using namespace jh::test::tiny_test;
} // namespace test::tiny_test

#include <vector>
#include <string>
#include <sstream>
#include <vector>
#include <string>
#include <type_traits>
#include <set>
#include <list>
#include <deque>
#include <stack>
#include <memory_resource>
#include <array>
#include <limits>
#include <stdexcept>
#include "jh/views"
#include "jh/pod"
#include "jh/macros/platform.h"
#include "jh/runtime_arr"
#include "jh/ranges_ext"

// ------------------------------
//  local helper types
// ------------------------------
namespace test {

    struct DummyIter {
        int i = 0;

        int operator*() const { return i; }

        DummyIter &operator++() {
            ++i;
            return *this;
        }

        DummyIter operator++(int) {
            auto tmp = *this;
            ++i;
            return tmp;
        }

        bool operator==(const DummyIter &other) const { return i == other.i; }
    };

    struct MySeq {
        static DummyIter begin() { return DummyIter{0}; }

        static DummyIter end() { return DummyIter{5}; }
    };

    struct AdlIncrementIterator {
        using value_type = int;
        const int *current = nullptr;

        const int &operator*() const { return *current; }

        AdlIncrementIterator operator++(int) {
            auto previous = *this;
            ++*this;
            return previous;
        }

        friend AdlIncrementIterator &operator++(AdlIncrementIterator &it) {
            ++it.current;
            return it;
        }

        friend bool operator==(AdlIncrementIterator lhs, AdlIncrementIterator rhs) {
            return lhs.current == rhs.current;
        }
    };

    struct AdlIncrementSequence {
        int values[2]{31, 32};

        AdlIncrementIterator begin() const { return {values}; }

        AdlIncrementIterator end() const { return {values + 2}; }
    };

    struct MoveOnlyInputIterator {
        using value_type = int;
        const int *current = nullptr;

        MoveOnlyInputIterator() = default;

        explicit MoveOnlyInputIterator(const int *value) : current(value) {}

        MoveOnlyInputIterator(const MoveOnlyInputIterator &) = delete;

        MoveOnlyInputIterator &operator=(const MoveOnlyInputIterator &) = delete;

        MoveOnlyInputIterator(MoveOnlyInputIterator &&) noexcept = default;

        MoveOnlyInputIterator &operator=(MoveOnlyInputIterator &&) noexcept = default;

        const int &operator*() const { return *current; }

        MoveOnlyInputIterator &operator++() {
            ++current;
            return *this;
        }

        MoveOnlyInputIterator operator++(int) {
            MoveOnlyInputIterator previous(std::move(*this));
            ++current;
            return previous;
        }

        friend bool operator==(const MoveOnlyInputIterator &lhs, const MoveOnlyInputIterator &rhs) {
            return lhs.current == rhs.current;
        }
    };

    struct MoveOnlySentinel {
        const int *last = nullptr;

        friend bool operator==(const MoveOnlyInputIterator &it, MoveOnlySentinel end) {
            return it.current == end.last;
        }

        friend bool operator==(MoveOnlySentinel end, const MoveOnlyInputIterator &it) {
            return it == end;
        }
    };

    struct MoveOnlyInputSequence {
        int values[2]{41, 42};

        MoveOnlyInputIterator begin() const { return MoveOnlyInputIterator{values}; }

        MoveOnlySentinel end() const { return {values + 2}; }
    };

    struct MoveOnlyVisIterator {
        using value_type = int;
        using difference_type = std::ptrdiff_t;
        using iterator_concept = std::input_iterator_tag;
        const int *current = nullptr;

        MoveOnlyVisIterator() = default;

        explicit MoveOnlyVisIterator(const int *value) : current(value) {}

        MoveOnlyVisIterator(const MoveOnlyVisIterator &) = delete;

        MoveOnlyVisIterator &operator=(const MoveOnlyVisIterator &) = delete;

        MoveOnlyVisIterator(MoveOnlyVisIterator &&) noexcept = default;

        MoveOnlyVisIterator &operator=(MoveOnlyVisIterator &&) noexcept = default;

        const int &operator*() const { return *current; }

        MoveOnlyVisIterator &operator++() {
            ++current;
            return *this;
        }

        MoveOnlyVisIterator operator++(int) {
            MoveOnlyVisIterator previous(std::move(*this));
            ++current;
            return previous;
        }

        friend bool operator==(const MoveOnlyVisIterator &lhs, const MoveOnlyVisIterator &rhs) {
            return lhs.current == rhs.current;
        }
    };

    struct MoveOnlyVisSentinel {
        const int *last = nullptr;

        friend bool operator==(const MoveOnlyVisIterator &it, MoveOnlyVisSentinel end) {
            return it.current == end.last;
        }

        friend bool operator==(MoveOnlyVisSentinel end, const MoveOnlyVisIterator &it) {
            return it == end;
        }
    };

    struct MoveOnlyVisRange {
        const int *first = nullptr;
        const int *last = nullptr;

        MoveOnlyVisIterator begin() const { return MoveOnlyVisIterator{first}; }

        MoveOnlyVisSentinel end() const { return {last}; }
    };

    struct integer_identity {
        int operator()(const int &value) const { return value; }
    };

    struct DummyWriteIter {
        int i = 0;
        int *target = nullptr;

        int &operator*() const noexcept { return *target; }

        DummyWriteIter &operator++() noexcept {
            ++target;
            ++i;
            return *this;
        }

        DummyWriteIter operator++(int) noexcept {
            auto tmp = *this;
            ++*this;
            return tmp;
        }

        bool operator==(const DummyWriteIter &other) const noexcept { return target == other.target; }
    };

    struct MyWritableSeq {
        int buf[5]{};

        DummyWriteIter begin() noexcept { return {0, buf}; }

        DummyWriteIter end() noexcept { return {5, buf + 5}; }

        [[nodiscard]] DummyWriteIter begin() const noexcept { return {0, const_cast<int *>(buf)}; }

        [[nodiscard]] DummyWriteIter end() const noexcept { return {5, const_cast<int *>(buf + 5)}; }
    };
} // namespace test

// =======================================================
//  enumerate tests
// =======================================================

/// @brief test for non-standard read sequence

namespace test {
    void tiny_test_case_1() {
        using test::MySeq;

        const MySeq s{};
        std::ostringstream out;
        for (auto [i, x]: jh::views::enumerate(s, 100)) {
            out << i << ":" << x << " ";
        }

        jh::test::tiny_test::expect(static_cast<bool>((out.str() == "100:0 101:1 102:2 103:3 104:4 ")),
                                    "out.str() == \"100:0 101:1 102:2 103:3 104:4 \"");

    }
} // namespace test
template<>
struct jh::test::tiny_test::test<"enumerate read only seq">
        : jh::test::tiny_test::test_definition<"enumerate read only seq", &::test::tiny_test_case_1> {
};
template<>
struct jh::test::tiny_test::session<"test module test_ranges case 1">
        : jh::test::tiny_test::session_definition<
                "test module test_ranges case 1", jh::test::tiny_test::test<"enumerate read only seq">
        > {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_ranges case 1"> registration_1{};
} // namespace test


/// @brief test for non-standard write sequence

namespace test {
    void tiny_test_case_2() {
        using test::MyWritableSeq;

        MyWritableSeq seq{};
        for (auto [i, x]: jh::views::enumerate(seq, 100)) {
            x = static_cast<int>(i * 10);
        }

        std::ostringstream out;
        for (auto [i, x]: jh::views::enumerate(seq, 100)) {
            out << i << ":" << x << " ";
        }

        jh::test::tiny_test::expect(static_cast<bool>((out.str() == "100:1000 101:1010 102:1020 103:1030 104:1040 ")),
                                    "out.str() == \"100:1000 101:1010 102:1020 103:1030 104:1040 \"");

    }
} // namespace test
template<>
struct jh::test::tiny_test::test<"enumerate write then read">
        : jh::test::tiny_test::test_definition<"enumerate write then read", &::test::tiny_test_case_2> {
};
template<>
struct jh::test::tiny_test::session<"test module test_ranges case 2">
        : jh::test::tiny_test::session_definition<
                "test module test_ranges case 2", jh::test::tiny_test::test<"enumerate write then read">
        > {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_ranges case 2"> registration_2{};
} // namespace test


/// @brief test for immovable range

namespace test {
    void tiny_test_case_3() {
        jh::runtime_arr<int> arr(3);
        jh::test::tiny_test::expect(static_cast<bool>((arr.size() == 3)), "arr.size() == 3");
        for (auto [i, x]: jh::views::enumerate(arr, 0)) {
            x = static_cast<int>(i + 1);
        }

        std::ostringstream out;
        for (auto [i, x]: jh::views::enumerate(arr, 0)) {
            out << i << ":" << x << " ";
        }

        jh::test::tiny_test::expect(static_cast<bool>((out.str() == "0:1 1:2 2:3 ")), "out.str() == \"0:1 1:2 2:3 \"");

    }
} // namespace test
template<>
struct jh::test::tiny_test::test<"enumerate immovable seq">
        : jh::test::tiny_test::test_definition<"enumerate immovable seq", &::test::tiny_test_case_3> {
};
template<>
struct jh::test::tiny_test::session<"test module test_ranges case 3">
        : jh::test::tiny_test::session_definition<
                "test module test_ranges case 3", jh::test::tiny_test::test<"enumerate immovable seq">
        > {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_ranges case 3"> registration_3{};
} // namespace test



// =======================================================
//  zip tests (from old suite)
// =======================================================

namespace test {
    void tiny_test_case_4() {
        jh::pod::array<int, 4> nums = {1, 2, 3, 4};
        std::vector<std::string> words = {"one", "two", "three", "four"};

        const auto zipped = jh::views::zip(nums, words);
        std::size_t i = 0;
        for (const auto &[a, b]: zipped) {
            jh::test::tiny_test::expect(static_cast<bool>((a == nums[i])), "a == nums[i]");
            jh::test::tiny_test::expect(static_cast<bool>((b == words[i])), "b == words[i]");
            ++i;
        }
        jh::test::tiny_test::expect(static_cast<bool>((i == nums.size())), "i == nums.size()");

    }
} // namespace test
template<>
struct jh::test::tiny_test::test<"zip two seq">
        : jh::test::tiny_test::test_definition<"zip two seq", &::test::tiny_test_case_4> {
};
template<>
struct jh::test::tiny_test::session<"test module test_ranges case 4">
        : jh::test::tiny_test::session_definition<
                "test module test_ranges case 4", jh::test::tiny_test::test<"zip two seq">
        > {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_ranges case 4"> registration_4{};
} // namespace test



namespace test {
    void tiny_test_case_5() {
        const jh::pod::array<int, 5> a = {1, 2, 3, 4, 5};
        constexpr jh::pod::array<int, 3> b = {10, 20, 30};

        const auto zipped = jh::views::zip(a, b);
        const std::vector<std::pair<int, int>> expect = {{1, 10},
                                                         {2, 20},
                                                         {3, 30}};

        std::size_t i = 0;
        for (auto p: zipped) {
            jh::test::tiny_test::expect(static_cast<bool>((p.get<0>() == expect[i].first)),
                                        "p.get<0>() == expect[i].first");
            jh::test::tiny_test::expect(static_cast<bool>((p.get<1>() == expect[i].second)),
                                        "p.get<1>() == expect[i].second");
            ++i;
        }
        jh::test::tiny_test::expect(static_cast<bool>((i == expect.size())), "i == expect.size()");

    }
} // namespace test
template<>
struct jh::test::tiny_test::test<"zip trunc to shorter">
        : jh::test::tiny_test::test_definition<"zip trunc to shorter", &::test::tiny_test_case_5> {
};
template<>
struct jh::test::tiny_test::session<"test module test_ranges case 5">
        : jh::test::tiny_test::session_definition<
                "test module test_ranges case 5", jh::test::tiny_test::test<"zip trunc to shorter">
        > {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_ranges case 5"> registration_5{};
} // namespace test


/// @brief test for multi-sequence zip (diff lengths)

namespace test {
    void tiny_test_case_6() {
        jh::pod::array<int, 5> nums = {10, 20, 30, 40, 50};
        const std::vector<std::string> words = {"ten", "twenty", "thirty"};
        std::vector<double> doubles = {1.1, 2.2, 3.3, 4.4};
        auto index = std::views::iota(0);

        const auto zipped = jh::views::zip(index, nums, words, doubles);

        std::vector<int> seen_idx;
        std::size_t i = 0;
        for (auto [idx, n, w, d]: zipped) {
            seen_idx.push_back(idx);
            jh::test::tiny_test::expect(static_cast<bool>((idx == static_cast<int>(i))), "idx == static_cast<int>(i)");
            jh::test::tiny_test::expect(static_cast<bool>((n == nums[i])), "n == nums[i]");
            jh::test::tiny_test::expect(static_cast<bool>((w == words[i])), "w == words[i]");
            jh::test::tiny_test::expect(static_cast<bool>((d == doubles[i])), "d == doubles[i]");
            ++i;
        }

        jh::test::tiny_test::expect(static_cast<bool>((i == 3)), "i == 3");
        jh::test::tiny_test::expect(static_cast<bool>((seen_idx.size() == 3)), "seen_idx.size() == 3");
        jh::test::tiny_test::expect(static_cast<bool>((seen_idx == std::vector<int>{0, 1, 2})),
                                    "seen_idx == std::vector<int>{0, 1, 2}");

    }
} // namespace test
template<>
struct jh::test::tiny_test::test<"zip multi trunc">
        : jh::test::tiny_test::test_definition<"zip multi trunc", &::test::tiny_test_case_6> {
};
template<>
struct jh::test::tiny_test::session<"test module test_ranges case 6">
        : jh::test::tiny_test::session_definition<
                "test module test_ranges case 6", jh::test::tiny_test::test<"zip multi trunc">
        > {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_ranges case 6"> registration_6{};
} // namespace test


/// @brief Combined test for enumerate + zip adaptors using pipe syntax.
/// @details
/// Verifies that chained view adaptors correctly produce nested tuples:
/// - `enumerate` yields `(index, element)`
/// - `zip` packs multiple ranges into tuple-of-tuples

namespace test {
    void tiny_test_case_7() {
        // ------------------------------------------------------
        // Setup input sequences
        // ------------------------------------------------------
        jh::runtime_arr<int> numbers(5);
        jh::runtime_arr<std::string> words(5);

        // Initialize numbers: 10, 20, 30, 40, 50
        for (auto [i, x]: numbers | jh::views::enumerate(1)) {
            x = static_cast<int>(i * 10);
        }

        // Initialize words
        words[0] = "ten";
        words[1] = "twenty";
        words[2] = "thirty";
        words[3] = "forty";
        words[4] = "fifty";

        // ------------------------------------------------------
        // Pipeline: enumerate + zip
        // ------------------------------------------------------
        std::ostringstream out;

        // Note:
        // `numbers | enumerate(100) | zip(words)` produces elements of type:
        //   std::tuple< std::tuple<index, value>, word >
        for (auto [pair, word]: numbers
                                | jh::views::enumerate(100)
                                | jh::views::zip(words)) {
            auto [idx, num] = pair;
            out << "(" << idx << "," << num << "," << word << ") ";
        }

        jh::test::tiny_test::expect(static_cast<bool>((out.str() ==
                                                       "(100,10,ten) (101,20,twenty) (102,30,thirty) (103,40,forty) (104,50,fifty) ")),
                                    "out.str() ==\n            \"(100,10,ten) (101,20,twenty) (102,30,thirty) (103,40,forty) (104,50,fifty) \"");

        // ------------------------------------------------------
        // Direct chained adaptors (non-pipe)
        // ------------------------------------------------------
        // Equivalent structure: zip( enumerate(numbers, 200), words )
        const auto combined = jh::views::zip(
                jh::views::enumerate(numbers, 200),
                words
        );

        std::ostringstream out2;
        for (auto [pair, word]: combined) {
            auto [idx, num] = pair;
            out2 << "[" << idx << ":" << num << ":" << word << "] ";
        }

        jh::test::tiny_test::expect(static_cast<bool>((out2.str() ==
                                                       "[200:10:ten] [201:20:twenty] [202:30:thirty] [203:40:forty] [204:50:fifty] ")),
                                    "out2.str() ==\n            \"[200:10:ten] [201:20:twenty] [202:30:thirty] [203:40:forty] [204:50:fifty] \"");

    }
} // namespace test
template<>
struct jh::test::tiny_test::test<"enumerate and zip combined with pipes">
        : jh::test::tiny_test::test_definition<"enumerate and zip combined with pipes", &::test::tiny_test_case_7> {
};
template<>
struct jh::test::tiny_test::session<"test module test_ranges case 7">
        : jh::test::tiny_test::session_definition<
                "test module test_ranges case 7", jh::test::tiny_test::test<"enumerate and zip combined with pipes">
        > {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_ranges case 7"> registration_7{};
} // namespace test


/// @brief Complex pipeline test: zip with four sequences of different lengths.
/// @details
/// Demonstrates correct short-circuiting and structured binding when
/// combining multiple adaptors with different container lengths.
/// The resulting range should terminate at the shortest underlying range.

namespace test {
    void tiny_test_case_8() {
        // ------------------------------------------------------
        // Setup input sequences
        // ------------------------------------------------------
        jh::runtime_arr<int> ids(5);
        jh::runtime_arr<std::string> words(4);
        std::vector<double> prices = {1.1, 2.2, 3.3};
        std::vector<char> grades = {'A', 'B', 'C', 'D', 'E'};

        // Fill ids: 10, 20, 30, 40, 50
        for (auto [i, x]: ids | jh::views::enumerate(1)) {
            x = static_cast<int>(i * 10);
        }

        // Fill words
        words[0] = "apple";
        words[1] = "banana";
        words[2] = "carrot";
        words[3] = "durian";

        // ------------------------------------------------------
        // Pipeline composition:
        // ids | enumerate(100) | zip(words, prices, grades)
        // ------------------------------------------------------
        std::ostringstream out;

        for (auto [pair, word, price, grade]:
                ids
                | jh::views::enumerate(100)
                | jh::views::zip_pipe(words, prices, grades)) {
            auto [idx, id] = pair;
            out << "(" << idx << "," << id << "," << word
                << "," << price << "," << grade << ") ";
        }

        // The shortest input is `prices` (3 elements)
        // Only 3 iterations expected.
        jh::test::tiny_test::expect(static_cast<bool>((out.str() ==
                                                       "(100,10,apple,1.1,A) "
                                                       "(101,20,banana,2.2,B) "
                                                       "(102,30,carrot,3.3,C) ")),
                                    "out.str() ==\n            \"(100,10,apple,1.1,A) \"\n            \"(101,20,banana,2.2,B) \"\n            \"(102,30,carrot,3.3,C) \"");

    }
} // namespace test
template<>
struct jh::test::tiny_test::test<"zip multiple sequences with pipes">
        : jh::test::tiny_test::test_definition<"zip multiple sequences with pipes", &::test::tiny_test_case_8> {
};
template<>
struct jh::test::tiny_test::session<"test module test_ranges case 8">
        : jh::test::tiny_test::session_definition<
                "test module test_ranges case 8", jh::test::tiny_test::test<"zip multiple sequences with pipes">
        > {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_ranges case 8"> registration_8{};
} // namespace test



namespace test {
    void tiny_test_case_9() {
        jh::runtime_arr<int> arr(3);
        for (auto [i, x]: arr | jh::ranges::views::enumerate(1)) {
            x = static_cast<int>(i * 10);
        }

        std::ostringstream out;
        for (auto x: arr | jh::ranges::adapt() | std::views::all) {
            out << x << " ";
        }
        // check arr can be adapted and streamed correctly
        // (non-copyable ranges are normally reject by std::views::all)

        jh::test::tiny_test::expect(static_cast<bool>((out.str() == "10 20 30 ")), "out.str() == \"10 20 30 \"");

    }
} // namespace test
template<>
struct jh::test::tiny_test::test<"adapt runtime_arr streamable">
        : jh::test::tiny_test::test_definition<"adapt runtime_arr streamable", &::test::tiny_test_case_9> {
};
template<>
struct jh::test::tiny_test::session<"test module test_ranges case 9">
        : jh::test::tiny_test::session_definition<
                "test module test_ranges case 9", jh::test::tiny_test::test<"adapt runtime_arr streamable">
        > {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_ranges case 9"> registration_9{};
} // namespace test



namespace test {
    void tiny_test_case_10() {
        jh::runtime_arr<int> ids(3);
        jh::runtime_arr<std::string> names(3);

        for (auto [i, x]: ids | jh::ranges::views::enumerate(1))
            x = static_cast<int>(i * 10);
        names[0] = "Alice";
        names[1] = "Bob";
        names[2] = "Carol";

        auto zipped =
                ids | jh::ranges::views::enumerate(100) | jh::ranges::views::zip_pipe(names);

        // flatten the nested tuples into single-level tuples
        std::ostringstream out;
        for (auto e: zipped | jh::ranges::views::flatten()) {
            auto [i, v, n] = e;
            out << "(" << i << "," << v << "," << n << ") ";
        }

        jh::test::tiny_test::expect(static_cast<bool>((out.str() == "(100,10,Alice) (101,20,Bob) (102,30,Carol) ")),
                                    "out.str() == \"(100,10,Alice) (101,20,Bob) (102,30,Carol) \"");

    }
} // namespace test
template<>
struct jh::test::tiny_test::test<"flatten after enumerate+zip_pipe">
        : jh::test::tiny_test::test_definition<"flatten after enumerate+zip_pipe", &::test::tiny_test_case_10> {
};
template<>
struct jh::test::tiny_test::session<"test module test_ranges case 10">
        : jh::test::tiny_test::session_definition<
                "test module test_ranges case 10", jh::test::tiny_test::test<"flatten after enumerate+zip_pipe">
        > {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_ranges case 10"> registration_10{};
} // namespace test



namespace test {
    void tiny_test_case_11() {
        jh::runtime_arr<int> arr(3);
        for (auto [i, x]: arr | jh::ranges::views::enumerate(1))
            x = static_cast<int>(i * 10);

        // direct call
        auto r1 = jh::ranges::adapt(arr);
        std::ostringstream out1;
        for (auto x: r1) out1 << x << " ";

        // pipe form
#if IS_GCC
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdangling-reference"
#endif // guard: suppress GCC dangling-reference warning for this test
        std::ostringstream out2;
        for (auto x: arr | jh::ranges::adapt()) out2 << x << " ";
#if IS_GCC
#pragma GCC diagnostic pop
#endif // guard: restore GCC diagnostics after the ranges test
        jh::test::tiny_test::expect(static_cast<bool>((out1.str() == out2.str())), "out1.str() == out2.str()");
        jh::test::tiny_test::expect(static_cast<bool>((out1.str() == "10 20 30 ")), "out1.str() == \"10 20 30 \"");

    }
} // namespace test
template<>
struct jh::test::tiny_test::test<"adapt: direct call vs pipe form equivalence">
        : jh::test::tiny_test::test_definition<"adapt: direct call vs pipe form equivalence", &::test::tiny_test_case_11> {
};
template<>
struct jh::test::tiny_test::session<"test module test_ranges case 11">
        : jh::test::tiny_test::session_definition<
                "test module test_ranges case 11", jh::test::tiny_test::test<"adapt: direct call vs pipe form equivalence">
        > {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_ranges case 11"> registration_11{};
} // namespace test



namespace test {
    void tiny_test_case_12() {
        jh::runtime_arr<int> arr(0);

        auto direct = jh::ranges::adapt(arr);
        auto pipe = arr | jh::ranges::adapt();

        jh::test::tiny_test::expect(static_cast<bool>((std::ranges::empty(direct))), "std::ranges::empty(direct)");
        jh::test::tiny_test::expect(static_cast<bool>((std::ranges::empty(pipe))), "std::ranges::empty(pipe)");

        std::ostringstream out;
        for (auto x: pipe)
            out << x;

        jh::test::tiny_test::expect(static_cast<bool>((out.str().empty())), "out.str().empty()");

    }
} // namespace test
template<>
struct jh::test::tiny_test::test<"adapt empty runtime_arr stays empty">
        : jh::test::tiny_test::test_definition<"adapt empty runtime_arr stays empty", &::test::tiny_test_case_12> {
};
template<>
struct jh::test::tiny_test::session<"test module test_ranges case 12">
        : jh::test::tiny_test::session_definition<
                "test module test_ranges case 12", jh::test::tiny_test::test<"adapt empty runtime_arr stays empty">
        > {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_ranges case 12"> registration_12{};
} // namespace test



namespace test {
    void tiny_test_case_13() {
        jh::runtime_arr<int> a(3);
        jh::runtime_arr<std::string> b(3);

        for (auto [i, x]: a | jh::ranges::views::enumerate(1))
            x = static_cast<int>(i * 10);
        b[0] = "A";
        b[1] = "B";
        b[2] = "C";

        // Build zipped enumerate view
        auto zipped = jh::ranges::views::zip(
                jh::ranges::views::enumerate(a, 100),
                b
        );

        // direct flatten
        std::ostringstream out1;
        for (auto e: jh::ranges::views::flatten(zipped)) {
            auto [i, v, s] = e;
            out1 << "(" << i << "," << v << "," << s << ") ";
        }

        // pipe flatten
        std::ostringstream out2;
        for (auto e: zipped | jh::ranges::views::flatten()) {
            auto [i, v, s] = e;
            out2 << "(" << i << "," << v << "," << s << ") ";
        }

        jh::test::tiny_test::expect(static_cast<bool>((out1.str() == out2.str())), "out1.str() == out2.str()");
        jh::test::tiny_test::expect(static_cast<bool>((out1.str() == "(100,10,A) (101,20,B) (102,30,C) ")),
                                    "out1.str() == \"(100,10,A) (101,20,B) (102,30,C) \"");

    }
} // namespace test
template<>
struct jh::test::tiny_test::test<"flatten: direct call vs pipe form equivalence">
        : jh::test::tiny_test::test_definition<"flatten: direct call vs pipe form equivalence", &::test::tiny_test_case_13> {
};
template<>
struct jh::test::tiny_test::session<"test module test_ranges case 13">
        : jh::test::tiny_test::session_definition<
                "test module test_ranges case 13", jh::test::tiny_test::test<"flatten: direct call vs pipe form equivalence">
        > {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_ranges case 13"> registration_13{};
} // namespace test



namespace test {
    void tiny_test_case_14() {
        jh::runtime_arr<int> ids(3);
        jh::runtime_arr<std::string> names(3);
        jh::runtime_arr arrays = {
                jh::pod::array{{10, 20, 30}},
                jh::pod::array{{40, 50, 60}},
                jh::pod::array{{70, 80, 90}}
        };
        for (auto [i, x]: ids | jh::ranges::views::enumerate(1))
            x = static_cast<int>(i * 10);
        names[0] = "A";
        names[1] = "B";
        names[2] = "C";

        // inner enumerate for duplication
        auto inner = ids | jh::ranges::views::enumerate(10);

        // deep nested: ( (i,v), name, (j,v2) )
        auto zipped =
                ids | jh::ranges::views::enumerate(100)
                | jh::ranges::views::zip_pipe(names, inner, arrays);

        std::ostringstream out;
        for (auto e: zipped | jh::ranges::views::flatten()) {
            auto [i, v, n, j, v2, a0, a1, a2] = e;
            out << "(" << i << "," << v << "," << n << "," << j << ","
                << v2 << "," << a0 << "," << a1 << "," << a2 << ") ";
        }

        jh::test::tiny_test::expect(static_cast<bool>((out.str() ==
                                                       "(100,10,A,10,10,10,20,30) (101,20,B,11,20,40,50,60) (102,30,C,12,30,70,80,90) ")),
                                    "out.str() ==\n            \"(100,10,A,10,10,10,20,30) (101,20,B,11,20,40,50,60) (102,30,C,12,30,70,80,90) \"");

    }
} // namespace test
template<>
struct jh::test::tiny_test::test<"flatten deep nested enumerate+zip_pipe">
        : jh::test::tiny_test::test_definition<"flatten deep nested enumerate+zip_pipe", &::test::tiny_test_case_14> {
};
template<>
struct jh::test::tiny_test::session<"test module test_ranges case 14">
        : jh::test::tiny_test::session_definition<
                "test module test_ranges case 14", jh::test::tiny_test::test<"flatten deep nested enumerate+zip_pipe">
        > {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_ranges case 14"> registration_14{};
} // namespace test



namespace test {
    void tiny_test_case_15() {
        std::vector<int> ids{1, 2, 3};
        std::vector<std::string> names;
        std::vector<double> weights{1.0, 2.0, 3.0};

        std::size_t zipped_count = 0;
        for (auto e: ids | jh::ranges::views::zip_pipe(names, weights)) {
            (void) e;
            ++zipped_count;
        }

        std::size_t flattened_count = 0;
        for (auto e: (ids | jh::ranges::views::zip_pipe(names, weights))
                     | jh::ranges::views::flatten()) {
            (void) e;
            ++flattened_count;
        }

        jh::test::tiny_test::expect(static_cast<bool>((zipped_count == 0)), "zipped_count == 0");
        jh::test::tiny_test::expect(static_cast<bool>((flattened_count == 0)), "flattened_count == 0");

    }
} // namespace test
template<>
struct jh::test::tiny_test::test<"zip_pipe truncates to empty when one range is empty">
        : jh::test::tiny_test::test_definition<"zip_pipe truncates to empty when one range is empty", &::test::tiny_test_case_15> {
};
template<>
struct jh::test::tiny_test::session<"test module test_ranges case 15">
        : jh::test::tiny_test::session_definition<
                "test module test_ranges case 15", jh::test::tiny_test::test<"zip_pipe truncates to empty when one range is empty">
        > {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_ranges case 15"> registration_15{};
} // namespace test



namespace test {
    void tiny_test_case_16() {
        using jh::meta::flatten_proxy;
        using jh::pod::make_tuple;

        const auto t = std::tuple{
                std::tuple{1, 2},
                make_tuple(3, 4),
                std::tuple{make_tuple(5, 6), 7},
        };

        const auto fp = flatten_proxy{t};

        std::ostringstream out;
        const auto [a, b, c, d, e, f, g] = fp;
        out << a << "," << b << "," << c << "," << d << "," << e << "," << f << "," << g;
        jh::test::tiny_test::expect(static_cast<bool>((out.str() == "1,2,3,4,5,6,7")),
                                    "out.str() == \"1,2,3,4,5,6,7\"");

    }
} // namespace test
template<>
struct jh::test::tiny_test::test<"flatten_proxy recursion and tuple_materialize">
        : jh::test::tiny_test::test_definition<"flatten_proxy recursion and tuple_materialize", &::test::tiny_test_case_16> {
};
template<>
struct jh::test::tiny_test::session<"test module test_ranges case 16">
        : jh::test::tiny_test::session_definition<
                "test module test_ranges case 16", jh::test::tiny_test::test<"flatten_proxy recursion and tuple_materialize">
        > {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_ranges case 16"> registration_16{};
} // namespace test



namespace test {
    void tiny_test_case_17() {
        std::vector<int> values{1, 2, 3};
        int calls = 0;

        auto view = values | jh::ranges::views::vis_transform([&](int x) {
            ++calls;
            return x * 3;
        });

        std::ostringstream out1;
        for (auto v: view)
            out1 << v << " ";

        std::ostringstream out2;
        for (auto v: view)
            out2 << v << " ";

        jh::test::tiny_test::expect(static_cast<bool>((out1.str() == out2.str())), "out1.str() == out2.str()");
        jh::test::tiny_test::expect(static_cast<bool>((out1.str() == "3 6 9 ")), "out1.str() == \"3 6 9 \"");
        jh::test::tiny_test::expect(static_cast<bool>((calls == 6)), "calls == 6");

    }
} // namespace test
template<>
struct jh::test::tiny_test::test<"vis_transform remains non-consuming across repeated passes">
        : jh::test::tiny_test::test_definition<"vis_transform remains non-consuming across repeated passes", &::test::tiny_test_case_17> {
};
template<>
struct jh::test::tiny_test::session<"test module test_ranges case 17">
        : jh::test::tiny_test::session_definition<
                "test module test_ranges case 17", jh::test::tiny_test::test<"vis_transform remains non-consuming across repeated passes">
        > {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_ranges case 17"> registration_17{};
} // namespace test


// =======================================================
//  dynamic collect / to verification
// =======================================================


namespace test {
    void tiny_test_case_18() {
        std::vector<int> v = {1, 2, 3};

        // normal
        auto s = jh::ranges::to<std::set<int>>(v);
        auto dq = jh::ranges::to<std::deque<double>>(v);
        auto st = jh::ranges::to<std::stack<int>>(v);
        jh::test::tiny_test::expect(static_cast<bool>((s.size() == 3)), "s.size() == 3");
        jh::test::tiny_test::expect(static_cast<bool>((dq.size() == 3)), "dq.size() == 3");
        jh::test::tiny_test::expect(static_cast<bool>((st.size() == 3)), "st.size() == 3");

        // allocator-aware
        std::pmr::monotonic_buffer_resource pool;
        std::pmr::polymorphic_allocator<int> alloc(&pool);
        auto pmr_vec = jh::ranges::to<std::pmr::vector<int>>(v, alloc);
        auto p2 = v | jh::ranges::to<std::pmr::vector<int>>(alloc);
        jh::test::tiny_test::expect(static_cast<bool>((pmr_vec.size() == v.size())), "pmr_vec.size() == v.size()");
        jh::test::tiny_test::expect(static_cast<bool>((p2.size() == v.size())), "p2.size() == v.size()");

        // pipeline sanity
        std::vector<int> input = {1, 2, 3};
        std::vector<char> other = {'a', 'b', 'c'};

        // collect and adapt chain
        auto aaaa = input
                    | jh::ranges::to<std::vector<int>>()
                    | jh::ranges::collect<std::set<int>>()
                    | jh::ranges::adapt();

        std::ostringstream out_a;
        for (auto x: aaaa) out_a << x << " ";
        jh::test::tiny_test::expect(static_cast<bool>((out_a.str() == "1 2 3 ")), "out_a.str() == \"1 2 3 \"");

        // flatten and zip
        auto bbbb = input
                    | jh::ranges::views::zip(other)
                    | jh::ranges::to<std::vector<std::tuple<int, char>>>();

        std::ostringstream out_b;
        for (auto &[a, b]: bbbb)
            out_b << "(" << a << "," << b << ") ";
        jh::test::tiny_test::expect(static_cast<bool>((out_b.str() == "(1,a) (2,b) (3,c) ")),
                                    "out_b.str() == \"(1,a) (2,b) (3,c) \"");

        // enumerate + flatten
        std::ostringstream out_c;
        for (auto &&[i, ch0, ch1]:
                input
                | jh::ranges::views::zip(other)
                | jh::ranges::views::enumerate(100)
                | jh::ranges::views::flatten()) {
            out_c << i << ":(" << ch0 << "," << ch1 << ") ";
        }
        jh::test::tiny_test::expect(static_cast<bool>((out_c.str() == "100:(1,a) 101:(2,b) 102:(3,c) ")),
                                    "out_c.str() == \"100:(1,a) 101:(2,b) 102:(3,c) \"");

        // collect + to chained
        auto rg = input
                  | jh::ranges::views::zip(other)
                  | jh::ranges::views::enumerate(100)
                  | jh::ranges::views::flatten()
                  | jh::ranges::collect<std::vector<std::tuple<int, char, char>>>()
                  | jh::ranges::to<std::deque<std::tuple<int, char, char>>>();

        jh::test::tiny_test::expect(static_cast<bool>((rg.size() == 3)), "rg.size() == 3");
        auto [i0, c0, c1] = rg.front();
        jh::test::tiny_test::expect(static_cast<bool>((i0 == 100)), "i0 == 100");

    }
} // namespace test
template<>
struct jh::test::tiny_test::test<"collect and to dynamic examples">
        : jh::test::tiny_test::test_definition<"collect and to dynamic examples", &::test::tiny_test_case_18> {
};
template<>
struct jh::test::tiny_test::session<"test module test_ranges case 18">
        : jh::test::tiny_test::session_definition<
                "test module test_ranges case 18", jh::test::tiny_test::test<"collect and to dynamic examples">
        > {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_ranges case 18"> registration_18{};
} // namespace test



namespace test {
    void tiny_test_case_19() {
        // ------------------------------------------------------
        // Prepare input: vector of tuple<key, value>
        // ------------------------------------------------------
        std::vector<std::tuple<std::string, int>> pairs = {
                {"apple",  10},
                {"banana", 20},
                {"carrot", 30}
        };

        // ------------------------------------------------------
        // Use collect() to produce unordered_map
        // ------------------------------------------------------
        auto map1 = pairs | jh::ranges::collect<std::unordered_map<std::string, int>>();

        jh::test::tiny_test::expect(static_cast<bool>((map1.size() == 3)), "map1.size() == 3");
        jh::test::tiny_test::expect(static_cast<bool>((map1["apple"] == 10)), "map1[\"apple\"] == 10");
        jh::test::tiny_test::expect(static_cast<bool>((map1["banana"] == 20)), "map1[\"banana\"] == 20");
        jh::test::tiny_test::expect(static_cast<bool>((map1["carrot"] == 30)), "map1[\"carrot\"] == 30");

        // ------------------------------------------------------
        // Check that collect<> also works directly
        // ------------------------------------------------------
        auto map2 = jh::ranges::collect<std::unordered_map<std::string, int>>(pairs);
        jh::test::tiny_test::expect(static_cast<bool>((map2 == map1)), "map2 == map1");

        // ------------------------------------------------------
        // Pipeline chain with adapt (ensures it's view-compatible)
        // ------------------------------------------------------
        std::ostringstream out;
        for (auto &&[k, v]: pairs
                            | jh::ranges::collect<std::unordered_map<std::string, int>>()
                            | jh::ranges::adapt()) {
            out << "(" << k << "," << v << ") ";
        }

        // The order of unordered_map is unspecified; check presence.
        std::string result = out.str();
        jh::test::tiny_test::expect(static_cast<bool>((result.find("(apple,10)") != std::string::npos)),
                                    "result.find(\"(apple,10)\") != std::string::npos");
        jh::test::tiny_test::expect(static_cast<bool>((result.find("(banana,20)") != std::string::npos)),
                                    "result.find(\"(banana,20)\") != std::string::npos");
        jh::test::tiny_test::expect(static_cast<bool>((result.find("(carrot,30)") != std::string::npos)),
                                    "result.find(\"(carrot,30)\") != std::string::npos");

    }
} // namespace test
template<>
struct jh::test::tiny_test::test<"collect to unordered_map from vector of tuple">
        : jh::test::tiny_test::test_definition<"collect to unordered_map from vector of tuple", &::test::tiny_test_case_19> {
};
template<>
struct jh::test::tiny_test::session<"test module test_ranges case 19">
        : jh::test::tiny_test::session_definition<
                "test module test_ranges case 19", jh::test::tiny_test::test<"collect to unordered_map from vector of tuple">
        > {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_ranges case 19"> registration_19{};
} // namespace test



namespace test {
    void tiny_test_case_20() {
        std::vector<std::string> input = {
                {"apple"},
                {"banana"},
                {"cherry"}
        };

        std::pmr::monotonic_buffer_resource pool;
        std::pmr::polymorphic_allocator<std::pair<const std::string, int>> alloc(&pool);

        auto result = input
                      | jh::ranges::views::enumerate()
                      | jh::ranges::collect<std::vector<std::pair<size_t, std::string>>>()
                      | jh::ranges::to<std::pmr::unordered_map<size_t, std::string>>(
                0,
                std::hash<size_t>{},
                std::equal_to<size_t>{},
                alloc
        );
        jh::test::tiny_test::expect(static_cast<bool>((result.size() == 3)), "result.size() == 3");
        jh::test::tiny_test::expect(static_cast<bool>((result[0] == "apple")), "result[0] == \"apple\"");
        jh::test::tiny_test::expect(static_cast<bool>((result[1] == "banana")), "result[1] == \"banana\"");
        jh::test::tiny_test::expect(static_cast<bool>((result[2] == "cherry")), "result[2] == \"cherry\"");

    }
} // namespace test
template<>
struct jh::test::tiny_test::test<"collect+to continuous chain to pmr::unordered_map">
        : jh::test::tiny_test::test_definition<"collect+to continuous chain to pmr::unordered_map", &::test::tiny_test_case_20> {
};
template<>
struct jh::test::tiny_test::session<"test module test_ranges case 20">
        : jh::test::tiny_test::session_definition<
                "test module test_ranges case 20", jh::test::tiny_test::test<"collect+to continuous chain to pmr::unordered_map">
        > {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_ranges case 20"> registration_20{};
} // namespace test



namespace test {
    void tiny_test_case_21() {
        jh::runtime_arr<int> ids(3);
        jh::runtime_arr<std::string> names(3);

        for (auto [i, x]: ids | jh::ranges::views::enumerate(1))
            x = static_cast<int>(i * 10);
        names[0] = "Alice";
        names[1] = "Bob";
        names[2] = "Carol";

        // pipeline with flatten and to<>
        auto result = ids
                      | jh::ranges::views::enumerate(100)
                      | jh::ranges::views::zip_pipe(names)
                      | jh::ranges::views::flatten()
                      | jh::ranges::views::common()
                      | jh::ranges::to<std::vector<std::tuple<int, int, std::string>>>();

        jh::test::tiny_test::expect(static_cast<bool>((result.size() == 3)), "result.size() == 3");
        jh::test::tiny_test::expect(static_cast<bool>((result[0] == std::make_tuple(100, 10, "Alice"))),
                                    "result[0] == std::make_tuple(100, 10, \"Alice\")");
        jh::test::tiny_test::expect(static_cast<bool>((result[1] == std::make_tuple(101, 20, "Bob"))),
                                    "result[1] == std::make_tuple(101, 20, \"Bob\")");
        jh::test::tiny_test::expect(static_cast<bool>((result[2] == std::make_tuple(102, 30, "Carol"))),
                                    "result[2] == std::make_tuple(102, 30, \"Carol\")");

    }
} // namespace test
template<>
struct jh::test::tiny_test::test<"flatten + to vector of tuple">
        : jh::test::tiny_test::test_definition<"flatten + to vector of tuple", &::test::tiny_test_case_21> {
};
template<>
struct jh::test::tiny_test::session<"test module test_ranges case 21">
        : jh::test::tiny_test::session_definition<
                "test module test_ranges case 21", jh::test::tiny_test::test<"flatten + to vector of tuple">
        > {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_ranges case 21"> registration_21{};
} // namespace test


namespace demo {
    struct mid {
        long index;
        int id;
        std::string name;
        int value;

        mid(long i, int id_, std::string n, int v)
                : index(i), id(id_), name(std::move(n)), value(v) {}

        std::pair<int, std::string> as_pair() const {
            return {static_cast<int>(index), name + ":(" + std::to_string(value) + ", " + std::to_string(id) + ")"};
        }
    };
} // namespace demo


namespace test {
    void tiny_test_case_22() {
        jh::runtime_arr<int> values(3);
        for (auto [i, x]: values | jh::ranges::views::enumerate())
            x = static_cast<int>(i);

        auto normalized = values | jh::ranges::views::common();

        std::ostringstream out1;
        for (auto v: normalized)
            out1 << v << " ";

        std::ostringstream out2;
        for (auto v: normalized)
            out2 << v << " ";

        jh::test::tiny_test::expect(static_cast<bool>((out1.str() == out2.str())), "out1.str() == out2.str()");
        jh::test::tiny_test::expect(static_cast<bool>((out1.str() == "0 1 2 ")), "out1.str() == \"0 1 2 \"");

        std::istringstream source{"4 5"};
        auto input = std::ranges::istream_view<int>(source);
        auto normalized_input = jh::ranges::views::common(input);
        int total = 0;
        for (int value: normalized_input) total += value;
        jh::test::tiny_test::expect(total == 9, "common accepts a single-pass standard range");

        std::istringstream shared_source{"7 8"};
        auto shared_input = std::ranges::istream_view<int>(shared_source);
        auto shared_common = jh::ranges::views::common(shared_input);
        auto first = shared_common.begin();
        auto copy = first;
        ++copy;
        jh::test::tiny_test::expect(*first == 8, "single-pass iterator copies share one position");

    }
} // namespace test
template<>
struct jh::test::tiny_test::test<"common preserves repeated traversal on already common ranges">
        : jh::test::tiny_test::test_definition<"common preserves repeated traversal on already common ranges", &::test::tiny_test_case_22> {
};
template<>
struct jh::test::tiny_test::session<"test module test_ranges case 22">
        : jh::test::tiny_test::session_definition<
                "test module test_ranges case 22", jh::test::tiny_test::test<"common preserves repeated traversal on already common ranges">
        > {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_ranges case 22"> registration_22{};
} // namespace test



namespace test {
    void tiny_test_case_23() {
        jh::runtime_arr<int> ids(3);
        jh::runtime_arr<std::string> names(3);
        jh::runtime_arr<int> values(3);

        for (auto [i, x]: ids | jh::ranges::views::enumerate(1))
            x = static_cast<int>(i * 10);

        for (auto [i, x]: values | jh::ranges::views::enumerate())
            x = static_cast<int>((i + 1) * 100);

        names[0] = "Alice";
        names[1] = "Bob";
        names[2] = "Carol";

        std::pmr::monotonic_buffer_resource pool;

        // [id] -> [(index, id)] -> [((index, id), name, value)] -> [(index, id, name, value)] -> [mid] -> [pair]

        auto pmr_map = ids
                       | jh::ranges::views::enumerate(100)
                       | jh::ranges::views::zip_pipe(names, values)
                       | jh::ranges::views::flatten()
                       | jh::ranges::collect<std::vector<demo::mid>>()
                       | jh::ranges::views::transform(&demo::mid::as_pair)
                       | jh::ranges::to<std::pmr::unordered_map<int, std::string>>(
                0,
                std::hash<int>{},
                std::equal_to<int>{},
                std::pmr::polymorphic_allocator<std::pair<const int, std::string>>(&pool)
        );

        jh::test::tiny_test::expect(static_cast<bool>((pmr_map.size() == 3)), "pmr_map.size() == 3");
        jh::test::tiny_test::expect(static_cast<bool>((pmr_map.at(100) == "Alice:(100, 10)")),
                                    "pmr_map.at(100) == \"Alice:(100, 10)\"");
        jh::test::tiny_test::expect(static_cast<bool>((pmr_map.at(101) == "Bob:(200, 20)")),
                                    "pmr_map.at(101) == \"Bob:(200, 20)\"");
        jh::test::tiny_test::expect(static_cast<bool>((pmr_map.at(102) == "Carol:(300, 30)")),
                                    "pmr_map.at(102) == \"Carol:(300, 30)\"");

    }
} // namespace test
template<>
struct jh::test::tiny_test::test<"flatten + collect + to pmr unordered_map">
        : jh::test::tiny_test::test_definition<"flatten + collect + to pmr unordered_map", &::test::tiny_test_case_23> {
};
template<>
struct jh::test::tiny_test::session<"test module test_ranges case 23">
        : jh::test::tiny_test::session_definition<
                "test module test_ranges case 23", jh::test::tiny_test::test<"flatten + collect + to pmr unordered_map">
        > {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_ranges case 23"> registration_23{};
} // namespace test



namespace test {
    void tiny_test_case_24() {
        std::vector<int> v{1, 2, 3, 4, 5, 6};

        auto f = [](int x) { return x * 2; };

        // The key property: vis_transform produces a reentrant, closable view
        // allowing direct collection into a concrete container.
        auto res = v
                   | jh::ranges::views::vis_transform(f)
                   | jh::ranges::to<std::vector<int>>();

        std::ostringstream out;
        for (const auto e: res)
            out << e << " ";

        jh::test::tiny_test::expect(static_cast<bool>((out.str() == "2 4 6 8 10 12 ")),
                                    "out.str() == \"2 4 6 8 10 12 \"");

    }
} // namespace test
template<>
struct jh::test::tiny_test::test<"vis_transform pipeline closable with to<vector>">
        : jh::test::tiny_test::test_definition<"vis_transform pipeline closable with to<vector>", &::test::tiny_test_case_24> {
};
template<>
struct jh::test::tiny_test::session<"test module test_ranges case 24">
        : jh::test::tiny_test::session_definition<
                "test module test_ranges case 24", jh::test::tiny_test::test<"vis_transform pipeline closable with to<vector>">
        > {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_ranges case 24"> registration_24{};
} // namespace test

namespace test {
    void tiny_test_case_25() {
        std::vector<int> values{1, 2, 3};

        auto &direct = jh::ranges::adapt(values);
        auto &piped = values | jh::ranges::adapt();
        tiny_test::expect(&direct == &values, "direct adapt borrows the lvalue range");
        tiny_test::expect(&piped == &values, "pipe adapt borrows the lvalue range");

        direct[0] = 7;
        piped[1] = 8;
        tiny_test::expect(values == std::vector<int>{7, 8, 3}, "adapted references update the source");

        auto owned_direct = jh::ranges::adapt(std::vector<int>{4, 5});
        auto owned_piped = std::vector<int>{6, 7} | jh::ranges::adapt();
        tiny_test::expect(owned_direct == std::vector<int>{4, 5}, "direct adapt owns an rvalue range");
        tiny_test::expect(owned_piped == std::vector<int>{6, 7}, "pipe adapt owns an rvalue range");

        using DirectStorage = jh::concepts::range_storage_traits<std::vector<int> &, false>;
        auto &stored = DirectStorage::wrap(values);
        tiny_test::expect(&stored == &values, "direct storage borrows the original vector");

        auto &&converted_temporary = jh::to_range(std::vector<int>{10, 11});
        tiny_test::expect(converted_temporary == std::vector<int>{10, 11},
                          "to_range owns a temporary standard range");
    }
} // namespace test
template<>
struct jh::test::tiny_test::test<"adapt preserves lvalue identity and owns rvalues">
        : jh::test::tiny_test::test_definition<
                "adapt preserves lvalue identity and owns rvalues", &::test::tiny_test_case_25> {
};
template<>
struct jh::test::tiny_test::session<"test module test_ranges case 25">
        : jh::test::tiny_test::session_definition<
                "test module test_ranges case 25",
                jh::test::tiny_test::test<"adapt preserves lvalue identity and owns rvalues">> {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_ranges case 25"> registration_25{};
} // namespace test

namespace test {
    void tiny_test_case_26() {
        auto direct = jh::ranges::views::zip(std::vector<int>{1, 2},
                                             std::vector<int>{3, 4});
        int direct_sum = 0;
        for (auto [a, b]: direct) direct_sum += a + b;
        tiny_test::expect(direct_sum == 10, "direct zip owns temporary inputs");

        auto piped = std::vector<int>{1, 2}
                     | jh::ranges::views::zip(std::vector<int>{3, 4});
        int pipe_sum = 0;
        for (auto [a, b]: piped) pipe_sum += a + b;
        tiny_test::expect(pipe_sum == 10, "pipe zip owns temporary inputs");

        auto extended = std::vector<int>{1, 2}
                        | jh::ranges::views::zip_pipe(std::vector<int>{3, 4},
                                                      std::vector<int>{5, 6});
        int extended_sum = 0;
        for (auto [a, b, c]: extended) extended_sum += a + b + c;
        tiny_test::expect(extended_sum == 21, "zip_pipe owns temporary inputs");

        auto enumerated = jh::ranges::views::enumerate(std::vector<int>{9, 8}, 10);
        int enumerated_sum = 0;
        for (auto [index, value]: enumerated) enumerated_sum += static_cast<int>(index) + value;
        tiny_test::expect(enumerated_sum == 38, "enumerate owns its temporary input");
    }
} // namespace test
template<>
struct jh::test::tiny_test::test<"zip owns temporary sequence inputs">
        : jh::test::tiny_test::test_definition<
                "zip owns temporary sequence inputs", &::test::tiny_test_case_26> {
};
template<>
struct jh::test::tiny_test::session<"test module test_ranges case 26">
        : jh::test::tiny_test::session_definition<
                "test module test_ranges case 26",
                jh::test::tiny_test::test<"zip owns temporary sequence inputs">> {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_ranges case 26"> registration_26{};
} // namespace test

namespace test {
    void tiny_test_case_27() {
        using diff_t = std::ptrdiff_t;
        constexpr diff_t max_index = std::numeric_limits<diff_t>::max();

        const std::array one{7};
        auto single = jh::ranges::views::enumerate(one, max_index);
        auto single_it = single.begin();
        auto [single_index, single_value] = *single_it;
        tiny_test::expect(single_index == max_index && single_value == 7,
                          "enumerate permits the maximum index");

        const std::array two{7, 8};
        auto pair = jh::ranges::views::enumerate(two, max_index);
        auto pair_it = pair.begin();
        auto [last_index, last_value] = *pair_it;
        tiny_test::expect(last_index == max_index && last_value == 7,
                          "enumerate yields maximum index before overflow");
        ++pair_it;
        bool threw = false;
        try {
            (void) *pair_it;
        } catch (const std::overflow_error &) {
            threw = true;
        }
        tiny_test::expect(threw, "enumerate throws before producing an overflowing index");
    }
} // namespace test
template<>
struct jh::test::tiny_test::test<"enumerate maximum index overflow">
        : jh::test::tiny_test::test_definition<"enumerate maximum index overflow", &::test::tiny_test_case_27> {
};
template<>
struct jh::test::tiny_test::session<"test module test_ranges case 27">
        : jh::test::tiny_test::session_definition<
                "test module test_ranges case 27",
                jh::test::tiny_test::test<"enumerate maximum index overflow">> {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_ranges case 27"> registration_27{};
} // namespace test

namespace test {
    void tiny_test_case_28() {
        AdlIncrementSequence adl_source;
        auto adl_range = jh::ranges::adapt(adl_source);
        auto adl_it = adl_range.begin();
        jh::test::tiny_test::expect(*adl_it == 31, "ADL iterator begins at its first value");
        ++adl_it;
        jh::test::tiny_test::expect(*adl_it == 32, "wrapper prefix increment finds the ADL operator");

        MoveOnlyInputSequence move_source;
        auto move_range = jh::ranges::adapt(move_source);
        auto move_it = move_range.begin();
        auto previous = move_it++;
        jh::test::tiny_test::expect(*previous == 41, "move-only postfix returns the previous iterator state");
        jh::test::tiny_test::expect(*move_it == 42, "move-only postfix advances the current iterator");

        const std::array observed_values{51, 52};
        using view_type = jh::ranges::vis_transform_view<MoveOnlyVisRange, integer_identity>;
        view_type observed(MoveOnlyVisRange{observed_values.data(), observed_values.data() + observed_values.size()},
                           integer_identity{});
        auto observed_it = observed.begin();
        auto observed_previous = observed_it++;
        jh::test::tiny_test::expect(*observed_previous == 51,
                                    "vis_transform move-only postfix returns the previous observation");
        jh::test::tiny_test::expect(*observed_it == 52,
                                    "vis_transform move-only postfix advances the current observation");
    }
} // namespace test
template<>
struct jh::test::tiny_test::test<"range adaptor ADL and move-only increments">
        : jh::test::tiny_test::test_definition<
                "range adaptor ADL and move-only increments", &::test::tiny_test_case_28> {
};
template<>
struct jh::test::tiny_test::session<"test module test_ranges case 28">
        : jh::test::tiny_test::session_definition<
                "test module test_ranges case 28",
                jh::test::tiny_test::test<"range adaptor ADL and move-only increments">> {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_ranges case 28"> registration_28{};
} // namespace test
