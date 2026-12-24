#define TINY_TEST_MAIN

#include "jh/test/tiny_test/tiny_test.hpp"

namespace test::tiny_test {
    using namespace jh::test::tiny_test;
} // namespace test::tiny_test

#include <random>
#include <stdexcept>
#include "jh/serio"


namespace test {
    void tiny_test_case_1_body(const int selected_section) {

        std::random_device rd;
        std::mt19937 gen(rd());

        std::uniform_int_distribution<uint8_t> byte_dist(0, 255);
        std::uniform_int_distribution<size_t> len_dist(1, 256);

        constexpr int total_tests = 256;

        for (int i = 0; i < total_tests; ++i) {

            if (selected_section == 1) {

                const std::size_t len = len_dist(gen);

                std::vector<uint8_t> input(len);

                for (auto &b: input)
                    b = byte_dist(gen);

                const auto bv = jh::pod::bytes_view::from(input);

                const auto raw_result = bv.fetch<const char>();
                jh::test::tiny_test::expect(static_cast<bool>((raw_result)), "raw_result");
                std::string raw(raw_result.value(), bv.size());

                const std::string encoded = jh::serio::uri::encode(raw);
                const std::string decoded = jh::serio::uri::decode(encoded);

                jh::test::tiny_test::expect(static_cast<bool>((decoded == raw)), "decoded == raw");
            }
        }

    }

    void tiny_test_case_1_section_1() { tiny_test_case_1_body(1); }
} // namespace test
template<>
struct jh::test::tiny_test::test<"URI Encode/Decode Roundtrip / section 1">
        : jh::test::tiny_test::test_definition<"URI Encode/Decode Roundtrip / section 1", &::test::tiny_test_case_1_section_1> {
};
template<>
struct jh::test::tiny_test::session<"test module test_uri case 1">
        : jh::test::tiny_test::session_definition<
                "test module test_uri case 1", jh::test::tiny_test::test<"URI Encode/Decode Roundtrip / section 1">
        > {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_uri case 1"> registration_1{};
} // namespace test



namespace test {
    void tiny_test_case_2_body(const int selected_section) {

        struct Pair {
            std::string raw;
            std::string encoded;
        };

        const std::vector<Pair> pairs = {

                {"",            ""},

                {"abc",         "abc"},

                {"Hello World", "Hello%20World"},

                {"Hello+World", "Hello%2BWorld"},

                {"a/b?c=d&e=f", "a%2Fb%3Fc%3Dd%26e%3Df"},

                {"100%",        "100%25"},

                {"#fragment",   "%23fragment"},

                {"A B C",       "A%20B%20C"},
        };

        for (const auto &p: pairs) {

            if (selected_section == 1) {
                jh::test::tiny_test::expect(static_cast<bool>((jh::serio::uri::encode(p.raw) == p.encoded)),
                                            "jh::serio::uri::encode(p.raw) == p.encoded");
            }

            if (selected_section == 2) {
                jh::test::tiny_test::expect(static_cast<bool>((jh::serio::uri::decode(p.encoded) == p.raw)),
                                            "jh::serio::uri::decode(p.encoded) == p.raw");
            }
        }

    }

    void tiny_test_case_2_section_1() { tiny_test_case_2_body(1); }

    void tiny_test_case_2_section_2() { tiny_test_case_2_body(2); }
} // namespace test
template<>
struct jh::test::tiny_test::test<"URI Encode/Decode Known Pairs / section 1">
        : jh::test::tiny_test::test_definition<"URI Encode/Decode Known Pairs / section 1", &::test::tiny_test_case_2_section_1> {
};
template<>
struct jh::test::tiny_test::session<"test module test_uri case 2">
        : jh::test::tiny_test::session_definition<
                "test module test_uri case 2", jh::test::tiny_test::test<"URI Encode/Decode Known Pairs / section 1">
        > {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_uri case 2"> registration_2{};
} // namespace test
template<>
struct jh::test::tiny_test::test<"URI Encode/Decode Known Pairs / section 2">
        : jh::test::tiny_test::test_definition<"URI Encode/Decode Known Pairs / section 2", &::test::tiny_test_case_2_section_2> {
};
template<>
struct jh::test::tiny_test::session<"test module test_uri case 3">
        : jh::test::tiny_test::session_definition<
                "test module test_uri case 3", jh::test::tiny_test::test<"URI Encode/Decode Known Pairs / section 2">
        > {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_uri case 3"> registration_3{};
} // namespace test



namespace test {
    void tiny_test_case_3_body(const int selected_section) {

        using namespace jh::serio::uri;

        if (selected_section == 1) {
            jh::test::tiny_test::expect_throw<std::runtime_error>([&]() { (void) (decode("%")); },
                                                                  "throws std::runtime_error: decode(\"%\")");
            jh::test::tiny_test::expect_throw<std::runtime_error>([&]() { (void) (decode("%A")); },
                                                                  "throws std::runtime_error: decode(\"%A\")");
            jh::test::tiny_test::expect_throw<std::runtime_error>([&]() { (void) (decode("abc%")); },
                                                                  "throws std::runtime_error: decode(\"abc%\")");
        }

        if (selected_section == 2) {
            jh::test::tiny_test::expect_throw<std::runtime_error>([&]() { (void) (decode("%GG")); },
                                                                  "throws std::runtime_error: decode(\"%GG\")");
            jh::test::tiny_test::expect_throw<std::runtime_error>([&]() { (void) (decode("%1G")); },
                                                                  "throws std::runtime_error: decode(\"%1G\")");
            jh::test::tiny_test::expect_throw<std::runtime_error>([&]() { (void) (decode("%G1")); },
                                                                  "throws std::runtime_error: decode(\"%G1\")");
        }

        if (selected_section == 3) {
            std::string bad = "abc";
            bad.push_back('\x01');
            bad += "def";

            jh::test::tiny_test::expect_throw<std::runtime_error>([&]() { (void) (decode(bad)); },
                                                                  "raw control bytes are rejected in encoded input");
        }

    }

    void tiny_test_case_3_section_1() { tiny_test_case_3_body(1); }

    void tiny_test_case_3_section_2() { tiny_test_case_3_body(2); }

    void tiny_test_case_3_section_3() { tiny_test_case_3_body(3); }
} // namespace test
template<>
struct jh::test::tiny_test::test<"URI Invalid Percent Encoding Detection / Incomplete percent encoding">
        : jh::test::tiny_test::test_definition<"URI Invalid Percent Encoding Detection / Incomplete percent encoding", &::test::tiny_test_case_3_section_1> {
};
template<>
struct jh::test::tiny_test::session<"test module test_uri case 4">
        : jh::test::tiny_test::session_definition<
                "test module test_uri case 4", jh::test::tiny_test::test<"URI Invalid Percent Encoding Detection / Incomplete percent encoding">
        > {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_uri case 4"> registration_4{};
} // namespace test
template<>
struct jh::test::tiny_test::test<"URI Invalid Percent Encoding Detection / Invalid hex digits">
        : jh::test::tiny_test::test_definition<"URI Invalid Percent Encoding Detection / Invalid hex digits", &::test::tiny_test_case_3_section_2> {
};
template<>
struct jh::test::tiny_test::session<"test module test_uri case 5">
        : jh::test::tiny_test::session_definition<
                "test module test_uri case 5", jh::test::tiny_test::test<"URI Invalid Percent Encoding Detection / Invalid hex digits">
        > {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_uri case 5"> registration_5{};
} // namespace test
template<>
struct jh::test::tiny_test::test<"URI encoded input rejects raw control bytes">
        : jh::test::tiny_test::test_definition<"URI encoded input rejects raw control bytes", &::test::tiny_test_case_3_section_3> {
};
template<>
struct jh::test::tiny_test::session<"test module test_uri case 6">
        : jh::test::tiny_test::session_definition<
                "test module test_uri case 6", jh::test::tiny_test::test<"URI encoded input rejects raw control bytes">
        > {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_uri case 6"> registration_6{};
} // namespace test



namespace test {
    void tiny_test_case_4_body(const int selected_section) {

        using namespace jh::serio::uri;

        if (selected_section == 1) {
            const std::vector<std::pair<std::string, std::string>> cases = {
                    {"abc",                      "abc"},
                    {"Hello World",              "Hello%20World"},
                    {"caf\xC3\xA9",              "caf%C3%A9"},
                    {"\xE4\xBD\xA0\xE5\xA5\xBD", "%E4%BD%A0%E5%A5%BD"},
            };

            for (const auto &[input, expected]: cases) {
                const auto encoded = encode_text(input);
                jh::test::tiny_test::expect(encoded == expected, "text encoding matches expected URI bytes");
                jh::test::tiny_test::expect(decode_text(encoded) == input, "text decoding restores UTF-8 input");
            }
        }

        if (selected_section == 2) {

            const std::vector<std::string> invalid = {
                    std::string{"a\x01" "b", 3},
                    std::string{"A\0B", 3},
            };
            for (const auto &bad: invalid) {
                jh::test::tiny_test::expect_throw<std::runtime_error>([&]() { (void) (encode_text(bad)); },
                                                                      "text encoding rejects control bytes");
            }
        }

        if (selected_section == 3) {

            std::string bad;
            bad.push_back(char(0xC3));
            bad.push_back(char(0x28)); // invalid UTF-8 sequence

            jh::test::tiny_test::expect_throw<std::runtime_error>([&]() { (void) (encode_text(bad)); },
                                                                  "throws std::runtime_error: encode_text(bad)");
        }

    }

    void tiny_test_case_4_section_1() { tiny_test_case_4_body(1); }

    void tiny_test_case_4_section_2() { tiny_test_case_4_body(2); }

    void tiny_test_case_4_section_3() { tiny_test_case_4_body(3); }
} // namespace test
template<>
struct jh::test::tiny_test::test<"URI text encoding legality checks / Valid UTF-8 passes">
        : jh::test::tiny_test::test_definition<"URI text encoding legality checks / Valid UTF-8 passes", &::test::tiny_test_case_4_section_1> {
};
template<>
struct jh::test::tiny_test::session<"test module test_uri case 7">
        : jh::test::tiny_test::session_definition<
                "test module test_uri case 7", jh::test::tiny_test::test<"URI text encoding legality checks / Valid UTF-8 passes">
        > {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_uri case 7"> registration_7{};
} // namespace test
template<>
struct jh::test::tiny_test::test<"URI text encoding legality checks / Control characters rejected">
        : jh::test::tiny_test::test_definition<"URI text encoding legality checks / Control characters rejected", &::test::tiny_test_case_4_section_2> {
};
template<>
struct jh::test::tiny_test::session<"test module test_uri case 8">
        : jh::test::tiny_test::session_definition<
                "test module test_uri case 8", jh::test::tiny_test::test<"URI text encoding legality checks / Control characters rejected">
        > {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_uri case 8"> registration_8{};
} // namespace test
template<>
struct jh::test::tiny_test::test<"URI text encoding legality checks / Illegal UTF-8 rejected">
        : jh::test::tiny_test::test_definition<"URI text encoding legality checks / Illegal UTF-8 rejected", &::test::tiny_test_case_4_section_3> {
};
template<>
struct jh::test::tiny_test::session<"test module test_uri case 9">
        : jh::test::tiny_test::session_definition<
                "test module test_uri case 9", jh::test::tiny_test::test<"URI text encoding legality checks / Illegal UTF-8 rejected">
        > {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_uri case 9"> registration_9{};
} // namespace test



namespace test {
    void tiny_test_case_5_body(const int selected_section) {
        using namespace jh::serio::uri;

        if (selected_section == 1) {
            for (const auto *encoded: {"%01", "%00", "%C3%28"}) {
                jh::test::tiny_test::expect_throw<std::runtime_error>([&]() { (void) (decode_text(encoded)); },
                                                                      "text decoding rejects invalid output");
            }
        }

    }

    void tiny_test_case_5_section_1() { tiny_test_case_5_body(1); }
} // namespace test
template<>
struct jh::test::tiny_test::test<"URI text decoding rejects illegal output / Decoded control characters are rejected">
        : jh::test::tiny_test::test_definition<"URI text decoding rejects illegal output / Decoded control characters are rejected", &::test::tiny_test_case_5_section_1> {
};
template<>
struct jh::test::tiny_test::session<"test module test_uri case 10">
        : jh::test::tiny_test::session_definition<
                "test module test_uri case 10", jh::test::tiny_test::test<"URI text decoding rejects illegal output / Decoded control characters are rejected">
        > {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_uri case 10"> registration_10{};
} // namespace test



namespace test {
    void tiny_test_case_6() {

        using namespace jh::serio::uri;

        jh::test::tiny_test::expect(static_cast<bool>((decode("Hello%20World") == "Hello World")),
                                    "decode(\"Hello%20World\") == \"Hello World\"");
        jh::test::tiny_test::expect(static_cast<bool>((decode("Hello%20world") == "Hello world")),
                                    "decode(\"Hello%20world\") == \"Hello world\"");

        jh::test::tiny_test::expect(static_cast<bool>((decode("%2f") == "/")), "decode(\"%2f\") == \"/\"");
        jh::test::tiny_test::expect(static_cast<bool>((decode("%2F") == "/")), "decode(\"%2F\") == \"/\"");

    }
} // namespace test
template<>
struct jh::test::tiny_test::test<"URI decode handles lowercase hex">
        : jh::test::tiny_test::test_definition<"URI decode handles lowercase hex", &::test::tiny_test_case_6> {
};
template<>
struct jh::test::tiny_test::session<"test module test_uri case 11">
        : jh::test::tiny_test::session_definition<
                "test module test_uri case 11", jh::test::tiny_test::test<"URI decode handles lowercase hex">
        > {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_uri case 11"> registration_11{};
} // namespace test



namespace test {
    void tiny_test_case_7() {

        using namespace jh::serio::uri;

        const std::vector<std::pair<std::string, std::string>> cases = {
                {std::string{"A\0B", 3},                       "A%00B"},
                {std::string{char(0), char(0xFF), char(0x10)}, "%00%FF%10"},
                {"Hi!",                                        "Hi%21"},
        };

        for (const auto &[raw, expected]: cases) {
            const auto encoded = encode(raw);
            jh::test::tiny_test::expect(encoded == expected, "byte encoding matches expected URI bytes");
            const auto decoded = decode(encoded);
            jh::test::tiny_test::expect(decoded.size() == raw.size(), "byte decoding preserves length");
            jh::test::tiny_test::expect(decoded == raw, "byte decoding restores input");
        }

    }
} // namespace test
template<>
struct jh::test::tiny_test::test<"URI byte payloads have exact encoding and round-trip">
        : jh::test::tiny_test::test_definition<"URI byte payloads have exact encoding and round-trip", &::test::tiny_test_case_7> {
};
template<>
struct jh::test::tiny_test::session<"test module test_uri case 12">
        : jh::test::tiny_test::session_definition<
                "test module test_uri case 12", jh::test::tiny_test::test<"URI byte payloads have exact encoding and round-trip">
        > {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_uri case 12"> registration_12{};
} // namespace test

namespace test {
    void tiny_test_case_13() {
        const std::string raw_reserved = ":/?#[]@!$&'()*+,;=";
        jh::test::tiny_test::expect(jh::serio::uri::decode(raw_reserved) == raw_reserved,
                                    "decode preserves raw RFC 3986 reserved component characters");
        jh::test::tiny_test::expect(jh::serio::uri::decode("%2F%3F%26") == "/?&",
                                    "decode continues to accept percent-encoded reserved characters");
        jh::test::tiny_test::expect_throw<std::runtime_error>(
                [] { static_cast<void>(jh::serio::uri::decode("a b")); },
                "decode rejects raw space");
    }
} // namespace test
template<>
struct jh::test::tiny_test::test<"URI decode accepts raw reserved component characters">
        : jh::test::tiny_test::test_definition<
                "URI decode accepts raw reserved component characters", &::test::tiny_test_case_13> {
};
template<>
struct jh::test::tiny_test::session<"test module test_uri case 13">
        : jh::test::tiny_test::session_definition<
                "test module test_uri case 13",
                jh::test::tiny_test::test<"URI decode accepts raw reserved component characters">> {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_uri case 13"> registration_13{};
} // namespace test

