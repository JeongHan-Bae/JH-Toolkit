/**
 * @file catalog_hash_index_workflow_steps.hpp
 * @brief Catalog lookup scenarios using an ordered hash index.
 */

#pragma once

#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <cstddef>
#include <functional>
#include <unordered_set>

#include "jh/ordered_map"
#include "jh/metax/expected.h"

#include "jh/test/cucumber/cucumber.hpp"

namespace jh_toolkit_bdd::simulated {
    enum class CatalogError {
        duplicate_key, not_found
    };

    template<typename Hash = std::hash<std::string>>
    class CatalogHashIndex {
        struct entry {
            std::size_t hash;
            std::string key;
            std::size_t index;

            bool operator<(const entry &other) const {
                if (hash != other.hash) return hash < other.hash;
                return key < other.key;
            }
        };

        Hash hasher_{};
        std::vector<std::pair<std::string, int>> values_;
        jh::ordered_set<entry> index_;
        bool duplicate_key_ = false;

    public:
        explicit CatalogHashIndex(std::vector<std::pair<std::string, int>> values,
                                  Hash hasher = {})
                : hasher_(std::move(hasher)), values_(std::move(values)) {
            std::unordered_set<std::string> seen;
            for (std::size_t i = 0; i < values_.size(); ++i) {
                const auto &key = values_[i].first;
                if (!seen.insert(key).second) {
                    duplicate_key_ = true;
                    return;
                }
                index_.insert({hasher_(key), key, i});
            }
        }

        [[nodiscard]] std::size_t size() const noexcept { return values_.size(); }

        [[nodiscard]] jh::meta::expected<bool, CatalogError> ready() const {
            if (duplicate_key_) return jh::meta::unexpected{CatalogError::duplicate_key};
            return true;
        }

        [[nodiscard]] jh::meta::expected<int, CatalogError> find(const std::string &key) const {
            if (duplicate_key_) return jh::meta::unexpected{CatalogError::duplicate_key};
            const auto hash = hasher_(key);
            const auto it = index_.lower_bound({hash, key, 0});
            if (it != index_.end() && it->hash == hash && it->key == key) {
                return values_[it->index].second;
            }
            return jh::meta::unexpected{CatalogError::not_found};
        }
    };
} // namespace jh_toolkit_bdd::simulated

namespace jh_toolkit_bdd::simulated {
    struct ProductCollisionHash {
        std::size_t operator()(const std::string &) const noexcept { return 7; }
    };
} // namespace jh_toolkit_bdd::simulated

namespace jh_toolkit_bdd {
    class CatalogHashIndexWorkflowSteps final {
        using Product = std::pair<std::string, int>;
        std::string mode_;
        std::vector<Product> products_;
        std::optional<simulated::CatalogHashIndex<>> catalog_;
        std::optional<simulated::CatalogHashIndex<simulated::ProductCollisionHash>> collision_catalog_;
        bool rejected_ = false;

    public:
        void given_entries(std::string_view entries, std::string_view mode) {
            mode_ = mode;
            products_.clear();
            rejected_ = false;
            if (entries == "empty") return;
            while (!entries.empty()) {
                const auto separator = entries.find(',');
                const auto item = entries.substr(0, separator);
                const auto colon = item.find(':');
                if (colon == std::string_view::npos) throw std::invalid_argument("product needs name:price");
                products_.emplace_back(std::string(item.substr(0, colon)),
                                       std::stoi(std::string(item.substr(colon + 1))));
                if (separator == std::string_view::npos) break;
                entries.remove_prefix(separator + 1);
            }
        }

        void build_catalog() {
            if (mode_ == "constant") {
                collision_catalog_.emplace(std::move(products_), simulated::ProductCollisionHash{});
                rejected_ = !collision_catalog_->ready();
            } else {
                catalog_.emplace(std::move(products_));
                rejected_ = !catalog_->ready();
            }
        }

        void lookup_is(std::string_view key, std::string_view expected,
                       jh::test::cucumber::StepContext &context) const {
            const auto result = mode_ == "constant"
                                ? collision_catalog_->find(std::string(key))
                                : catalog_->find(std::string(key));
            if (expected == "missing") {
                context.expect(!result && result.error() == simulated::CatalogError::not_found,
                               "catalog should report a missing product for " + std::string(key));
            } else {
                context.expect(result && *result == std::stoi(std::string(expected)),
                               "catalog price differs for " + std::string(key));
            }
        }

        void duplicate_is_reported(jh::test::cucumber::StepContext &context) const {
            const auto status = catalog_->ready();
            context.expect(rejected_ && !status &&
                           status.error() == simulated::CatalogError::duplicate_key,
                           "duplicate catalog key must be reported as an expected error");
        }
    };

    using CatalogHashIndexWorkflowDefinition = jh::test::cucumber::StepDefinition<
            CatalogHashIndexWorkflowSteps,
            jh::test::cucumber::Given<"catalog entries <string> using <string> hashing",
                    &CatalogHashIndexWorkflowSteps::given_entries>,
            jh::test::cucumber::When<"the catalog index is built",
                    &CatalogHashIndexWorkflowSteps::build_catalog>,
            jh::test::cucumber::Then<"catalog lookup of <string> yields <string>",
                    &CatalogHashIndexWorkflowSteps::lookup_is>,
            jh::test::cucumber::Then<"catalog construction reports a duplicate key",
                    &CatalogHashIndexWorkflowSteps::duplicate_is_reported>
    >;
} // namespace jh_toolkit_bdd
