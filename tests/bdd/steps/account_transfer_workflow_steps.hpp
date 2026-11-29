/**
 * @file account_transfer_workflow_steps.hpp
 * @brief Account transfer scenarios composed from occ_box values.
 */

#pragma once

#include <condition_variable>
#include <cstdint>
#include <functional>
#include <latch>
#include <limits>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>

#include "jh/concurrency"

#include "jh/test/cucumber/cucumber.hpp"

namespace jh_toolkit_bdd::simulated {
    class AccountLedger {
        jh::conc::occ_box<int> source_;
        jh::conc::occ_box<int> destination_;

    public:
        enum class Attempt {
            committed, rejected, contended
        };

    private:
        static Attempt attempt(jh::conc::occ_box<int> &from, jh::conc::occ_box<int> &to,
                               int amount, const std::function<void()> &before_change) {
            try {
                const bool committed = jh::conc::apply_to(
                        std::tie(from, to),
                        std::tuple{
                                [amount, &before_change](int &balance) {
                                    before_change();
                                    if (balance < amount) throw std::domain_error("insufficient balance");
                                    balance -= amount;
                                },
                                [amount](int &balance) {
                                    if (balance > std::numeric_limits<int>::max() - amount) {
                                        throw std::overflow_error("destination balance overflow");
                                    }
                                    balance += amount;
                                }
                        });
                return committed ? Attempt::committed : Attempt::contended;
            } catch (const std::domain_error &) {
                return Attempt::rejected;
            } catch (const std::overflow_error &) {
                return Attempt::rejected;
            }
        }

    public:
        AccountLedger(int source, int destination)
                : source_(source), destination_(destination) {}

        [[nodiscard]] Attempt try_transfer(int amount, bool reverse = false,
                                           const std::function<void()> &before_change = [] {}) {
            if (amount <= 0) return Attempt::rejected;
            auto &from = reverse ? destination_ : source_;
            auto &to = reverse ? source_ : destination_;
            return attempt(from, to, amount, before_change);
        }

        [[nodiscard]] bool transfer(int amount, bool reverse = false,
                                    const std::function<void()> &before_change = [] {}) {
            return try_transfer(amount, reverse, before_change) == Attempt::committed;
        }

        [[nodiscard]] int source_balance() const {
            return source_.read([](const int &value) { return value; });
        }

        [[nodiscard]] int destination_balance() const {
            return destination_.read([](const int &value) { return value; });
        }

        [[nodiscard]] long long total_balance() const {
            return static_cast<long long>(source_balance()) + destination_balance();
        }
    };
} // namespace jh_toolkit_bdd::simulated

namespace jh_toolkit_bdd {
    class AccountTransferWorkflowSteps final {
        std::optional<simulated::AccountLedger> accounts_;
        long long original_total_ = 0;
        bool transferred_ = false;
        bool concurrent_transfers_committed_ = false;
        bool first_reverse_attempt_contended_ = false;

        static int parse_balance(std::string_view text) {
            if (text == "max") return std::numeric_limits<int>::max();
            if (text == "max-1") return std::numeric_limits<int>::max() - 1;
            return std::stoi(std::string(text));
        }

    public:
        void given_accounts(std::string_view source, std::string_view destination) {
            const int left = parse_balance(source);
            const int right = parse_balance(destination);
            original_total_ = static_cast<long long>(left) + right;
            accounts_.emplace(left, right);
        }

        void transfer(std::int64_t amount) {
            transferred_ = amount >= std::numeric_limits<int>::min() &&
                           amount <= std::numeric_limits<int>::max() &&
                           accounts_->transfer(static_cast<int>(amount));
        }

        void transfer_concurrently(const jh::test::cucumber::DataTable &table,
                                   jh::test::cucumber::StepContext &context) {
            if (!context.expect(table.rows().size() == 2,
                                "a concurrent transfer requires two transaction rows"))
                return;
            const auto &first_row = table.rows()[0];
            const auto &second_row = table.rows()[1];
            const auto first_from = first_row.at("from");
            const auto first_to = first_row.at("to");
            const auto first_amount = first_row.at("amount");
            const auto second_from = second_row.at("from");
            const auto second_to = second_row.at("to");
            const auto second_amount = second_row.at("amount");
            if (!context.expect(first_from && first_to && first_amount &&
                                second_from && second_to && second_amount &&
                                *first_from == "source" && *first_to == "destination" &&
                                *second_from == "destination" && *second_to == "source",
                                "transaction rows must transfer in opposite directions"))
                return;
            const int forward = parse_balance(*first_amount);
            const int reverse = parse_balance(*second_amount);
            std::latch first_candidate(1), second_attempt_done(1), allow_retry(1);
            std::once_flag candidate_once;
            std::mutex release_mutex;
            std::condition_variable release_cv;
            bool release_first = false;
            bool first_committed = false, second_committed = false;
            simulated::AccountLedger::Attempt first_reverse_attempt =
                    simulated::AccountLedger::Attempt::rejected;
            std::thread first([&] {
                first_committed = accounts_->transfer(forward, false, [&] {
                    std::call_once(candidate_once, [&] {
                        first_candidate.count_down();
                        std::unique_lock lock(release_mutex);
                        release_cv.wait(lock, [&] { return release_first; });
                    });
                });
            });
            std::thread second([&] {
                first_candidate.wait();
                first_reverse_attempt = accounts_->try_transfer(reverse, true);
                second_attempt_done.count_down();
                allow_retry.wait();
                second_committed = accounts_->try_transfer(reverse, true) ==
                                   simulated::AccountLedger::Attempt::committed;
            });
            second_attempt_done.wait();
            {
                std::lock_guard lock(release_mutex);
                release_first = true;
            }
            release_cv.notify_one();
            first.join();
            allow_retry.count_down();
            second.join();
            first_reverse_attempt_contended_ =
                    first_reverse_attempt == simulated::AccountLedger::Attempt::contended;
            concurrent_transfers_committed_ = first_committed && second_committed;
        }

        void first_reverse_attempt_contended(jh::test::cucumber::StepContext &context) const {
            context.expect(first_reverse_attempt_contended_,
                           "reverse transfer did not report the shared-account conflict");
        }

        void concurrent_transfers_succeeded(jh::test::cucumber::StepContext &context) const {
            context.expect(concurrent_transfers_committed_,
                           "concurrent transfers did not both commit after contention");
        }

        void result_is(std::string_view expected, jh::test::cucumber::StepContext &context) const {
            context.expect(transferred_ == (expected == "true"), "transfer acceptance differs");
        }

        void balances_are(std::string_view source, std::string_view destination,
                          jh::test::cucumber::StepContext &context) const {
            context.expect(accounts_->source_balance() == parse_balance(source) &&
                           accounts_->destination_balance() == parse_balance(destination),
                           "account balances differ after transfer");
        }

        void total_conserved(jh::test::cucumber::StepContext &context) const {
            context.expect(accounts_->total_balance() == original_total_,
                           "transfer changed the total balance");
        }
    };

    using AccountTransferWorkflowDefinition = jh::test::cucumber::StepDefinition<
            AccountTransferWorkflowSteps,
            jh::test::cucumber::Given<"accounts with balances <string> and <string>",
                    &AccountTransferWorkflowSteps::given_accounts>,
            jh::test::cucumber::When<"amount <int> is transferred",
                    &AccountTransferWorkflowSteps::transfer>,
            jh::test::cucumber::When<"these transfers are attempted concurrently",
                    &AccountTransferWorkflowSteps::transfer_concurrently>,
            jh::test::cucumber::Then<"the transfer result is <string>",
                    &AccountTransferWorkflowSteps::result_is>,
            jh::test::cucumber::Then<"the first reverse attempt reports contention",
                    &AccountTransferWorkflowSteps::first_reverse_attempt_contended>,
            jh::test::cucumber::Then<"both concurrent transfers succeed after contention",
                    &AccountTransferWorkflowSteps::concurrent_transfers_succeeded>,
            jh::test::cucumber::Then<"the balances are <string> and <string>",
                    &AccountTransferWorkflowSteps::balances_are>,
            jh::test::cucumber::Then<"the total balance is conserved",
                    &AccountTransferWorkflowSteps::total_conserved>
    >;
} // namespace jh_toolkit_bdd
