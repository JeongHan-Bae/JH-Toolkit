/**
 * @file static_hash_index_workflow_steps.hpp
 * @brief Frozen configuration lookup scenarios using runtime_arr.
 */

#pragma once

#include <functional>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <vector>

#include "jh/concepts"
#include "jh/runtime_arr"
#include "jh/metax/expected.h"

#include "jh/test/cucumber/cucumber.hpp"

namespace jh_toolkit_bdd::simulated {
    enum class IndexError {
        not_found
    };

    template<typename K, typename V, typename Hash = jh::hash<K>, typename Equal = std::equal_to<K>>
    class StaticHashIndex {
        struct entry {
            std::size_t hash;
            std::size_t index;
        };

        Hash hasher_{};
        Equal equal_{};
        jh::runtime_arr<std::pair<K, V>> data_{};
        jh::runtime_arr<entry> entries_{};

    public:
        template<typename SourceHash, typename SourceEqual, typename SourceAlloc>
        explicit StaticHashIndex(
                std::unordered_map<K, V, SourceHash, SourceEqual, SourceAlloc> &&source,
                Hash hasher = {}, Equal equal = {})
                : hasher_(std::move(hasher)), equal_(std::move(equal)),
                  data_(std::make_move_iterator(source.begin()),
                        std::make_move_iterator(source.end())) {
            std::vector<entry> sorted;
            sorted.reserve(data_.size());
            for (std::size_t i = 0; i < data_.size(); ++i) {
                sorted.push_back({hasher_(data_[i].first), i});
            }
            std::stable_sort(sorted.begin(), sorted.end(),
                             [](const entry &left, const entry &right) {
                                 return left.hash < right.hash;
                             });
            entries_ = jh::runtime_arr<entry>(std::move(sorted));
        }

        [[nodiscard]] std::size_t size() const noexcept { return data_.size(); }

        [[nodiscard]] jh::meta::expected<const V *, IndexError> find(const K &key) const {
            if (entries_.empty()) return jh::meta::unexpected{IndexError::not_found};
            const auto hash = hasher_(key);
            const auto *current = std::lower_bound(
                    entries_.begin(), entries_.end(), hash,
                    [](const entry &item, std::size_t value) {
                        return item.hash < value;
                    });
            for (; current != entries_.end() && current->hash == hash; ++current) {
                const auto &item = data_[current->index];
                if (equal_(item.first, key)) return &item.second;
            }
            return jh::meta::unexpected{IndexError::not_found};
        }
    };
} // namespace jh_toolkit_bdd::simulated

namespace jh_toolkit_bdd::simulated {
    struct ConstantHash {
        std::size_t operator()(const std::string &) const noexcept { return 7; }
    };

    struct ConfigKey {
        std::string name;

        [[nodiscard]] std::size_t hash() const noexcept {
            return std::hash<std::string>{}(name);
        }

        bool operator==(const ConfigKey &) const = default;
    };

    struct ConfigKeySourceHash {
        std::size_t operator()(const ConfigKey &key) const noexcept { return key.hash(); }
    };
} // namespace jh_toolkit_bdd::simulated

namespace jh_toolkit_bdd {
    class StaticHashIndexWorkflowSteps final {
        using DefaultIndex = simulated::StaticHashIndex<std::string, int>;
        using CollisionIndex = simulated::StaticHashIndex<std::string, int, simulated::ConstantHash>;
        using DomainIndex = simulated::StaticHashIndex<simulated::ConfigKey, int>;

        std::string mode_;
        std::unordered_map<std::string, int> source_;
        std::unordered_map<simulated::ConfigKey, int, simulated::ConfigKeySourceHash> domain_source_;
        std::optional<DefaultIndex> default_index_;
        std::optional<CollisionIndex> collision_index_;
        std::optional<DomainIndex> domain_index_;

    public:
        void given_entries(std::string_view entries, std::string_view mode) {
            mode_ = mode;
            source_.clear();
            domain_source_.clear();
            if (entries == "empty") return;
            while (!entries.empty()) {
                const auto separator = entries.find(',');
                const auto item = entries.substr(0, separator);
                const auto colon = item.find(':');
                if (colon == std::string_view::npos) throw std::invalid_argument("setting needs key:value");
                const std::string key(item.substr(0, colon));
                const int value = std::stoi(std::string(item.substr(colon + 1)));
                if (mode_ == "member") domain_source_.emplace(simulated::ConfigKey{key}, value);
                else source_.emplace(key, value);
                if (separator == std::string_view::npos) break;
                entries.remove_prefix(separator + 1);
            }
        }

        void freeze() {
            if (mode_ == "constant") {
                collision_index_.emplace(std::move(source_), simulated::ConstantHash{});
            } else if (mode_ == "member") {
                domain_index_.emplace(std::move(domain_source_));
            } else {
                default_index_.emplace(std::move(source_));
            }
        }

        void lookup_is(std::string_view query, std::string_view expected,
                       jh::test::cucumber::StepContext &context) const {
            const auto result = mode_ == "constant"
                                ? collision_index_->find(std::string(query))
                                : mode_ == "member"
                                  ? domain_index_->find(simulated::ConfigKey{std::string(query)})
                                  : default_index_->find(std::string(query));
            if (expected == "missing") {
                context.expect(!result && result.error() == simulated::IndexError::not_found,
                               "frozen index should report a missing key for " + std::string(query));
            } else {
                context.expect(result && **result == std::stoi(std::string(expected)),
                               "frozen setting lookup differs for " + std::string(query));
            }
        }
    };

    using StaticHashIndexWorkflowDefinition = jh::test::cucumber::StepDefinition<
            StaticHashIndexWorkflowSteps,
            jh::test::cucumber::Given<"configuration entries <string> using <string> hashing",
                    &StaticHashIndexWorkflowSteps::given_entries>,
            jh::test::cucumber::When<"the settings are frozen into a runtime array index",
                    &StaticHashIndexWorkflowSteps::freeze>,
            jh::test::cucumber::Then<"lookup of <string> yields <string>",
                    &StaticHashIndexWorkflowSteps::lookup_is>
    >;
} // namespace jh_toolkit_bdd
