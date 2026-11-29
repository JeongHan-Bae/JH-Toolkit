/**
 * @file matrix_workflow_steps.hpp
 * @brief Regional order valuation scenarios using a fixed-shape matrix.
 */

#pragma once

#include <limits>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

#include <algorithm>
#include <concepts>
#include <cstddef>
#include <initializer_list>
#include <utility>
#include <vector>

#include "jh/pod"
#include "jh/runtime_arr"

#include "jh/test/cucumber/cucumber.hpp"

namespace jh_toolkit_bdd::simulated {
    template<typename T>
    concept MatrixElement = jh::pod::pod_like<T> && requires(T a, T b) {
        { a + b } -> std::same_as<T>;
        { a * b } -> std::same_as<T>;
        { a += b } -> std::same_as<T &>;
    };

    template<MatrixElement T>
    class Matrix {
        const std::size_t rows_;
        const std::size_t cols_;
        jh::runtime_arr<T> data_;

        static std::size_t checked_size(std::size_t rows, std::size_t cols) {
            if (cols != 0 && rows > std::numeric_limits<std::size_t>::max() / cols) {
                throw std::length_error("matrix shape exceeds addressable storage");
            }
            return rows * cols;
        }

    public:
        Matrix(std::size_t rows, std::size_t cols)
                : rows_(rows), cols_(cols), data_(checked_size(rows, cols)) {}

        explicit Matrix(const std::vector<std::vector<T>> &rows)
                : Matrix(rows.size(), rows.empty() ? 0 : rows.front().size()) {
            for (std::size_t row = 0; row < rows.size(); ++row) {
                if (rows[row].size() != cols_) {
                    throw std::invalid_argument("matrix rows must have equal length");
                }
                for (std::size_t col = 0; col < cols_; ++col) (*this)(row, col) = rows[row][col];
            }
        }

        Matrix(Matrix &&) noexcept = default;

        [[nodiscard]] std::size_t rows() const noexcept { return rows_; }

        [[nodiscard]] std::size_t cols() const noexcept { return cols_; }

        [[nodiscard]] std::size_t size() const noexcept { return rows_ * cols_; }

        [[nodiscard]] T *raw() noexcept { return data_.data(); }

        [[nodiscard]] const T *raw() const noexcept { return data_.data(); }

        T &operator()(std::size_t row, std::size_t col) {
            if (row >= rows_ || col >= cols_) throw std::out_of_range("matrix coordinate");
            return data_[row * cols_ + col];
        }

        const T &operator()(std::size_t row, std::size_t col) const {
            if (row >= rows_ || col >= cols_) throw std::out_of_range("matrix coordinate");
            return data_[row * cols_ + col];
        }

        [[nodiscard]] Matrix operator*(const Matrix &other) const {
            if (cols_ != other.rows_) {
                throw std::invalid_argument("matrix multiplication requires compatible shapes");
            }
            Matrix result(rows_, other.cols_);
            for (std::size_t row = 0; row < rows_; ++row) {
                for (std::size_t inner = 0; inner < cols_; ++inner) {
                    for (std::size_t col = 0; col < other.cols_; ++col) {
                        result(row, col) += (*this)(row, inner) * other(inner, col);
                    }
                }
            }
            return result;
        }

    };
} // namespace jh_toolkit_bdd::simulated

namespace jh_toolkit_bdd {
    class MatrixWorkflowSteps final {
        using Matrix = simulated::Matrix<int>;
        std::optional<Matrix> quantities_;
        std::optional<Matrix> prices_;
        std::optional<Matrix> values_;
        std::optional<Matrix> constructed_;
        int coordinate_value_ = 0;
        std::string error_;

        static std::vector<int> numbers(std::string_view input) {
            std::vector<int> values;
            if (input == "empty") return values;
            while (!input.empty()) {
                const auto separator = input.find(',');
                values.push_back(std::stoi(std::string(input.substr(0, separator))));
                if (separator == std::string_view::npos) break;
                input.remove_prefix(separator + 1);
            }
            return values;
        }

        static std::vector<std::vector<int>> rows(std::string_view input) {
            std::vector<std::vector<int>> result;
            while (!input.empty()) {
                const auto separator = input.find(';');
                result.push_back(numbers(input.substr(0, separator)));
                if (separator == std::string_view::npos) break;
                input.remove_prefix(separator + 1);
            }
            return result;
        }

    public:
        void given_quantities(std::string_view quantity_rows, std::string_view unit_prices) {
            if (quantity_rows.starts_with("empty:")) {
                quantities_.emplace(0, std::stoull(std::string(quantity_rows.substr(6))));
            } else {
                quantities_.emplace(rows(quantity_rows));
            }
            const auto price_values = numbers(unit_prices);
            prices_.emplace(price_values.size(), 1);
            for (std::size_t i = 0; i < price_values.size(); ++i) (*prices_)(i, 0) = price_values[i];
        }

        void calculate() { values_.emplace(*quantities_ * *prices_); }

        void values_are(std::string_view expected, std::int64_t row_count, std::int64_t col_count,
                        jh::test::cucumber::StepContext &context) const {
            if (!context.expect(values_ && values_->rows() == static_cast<std::size_t>(row_count) &&
                                values_->cols() == static_cast<std::size_t>(col_count),
                                "regional result shape differs"))
                return;
            const auto expected_values = numbers(expected);
            if (!context.expect(values_->size() == expected_values.size(),
                                "regional result count differs"))
                return;
            for (std::size_t i = 0; i < expected_values.size(); ++i) {
                context.expect(values_->raw()[i] == expected_values[i],
                               "regional result differs at position " + std::to_string(i));
            }
        }

        void construct_rows(std::string_view input) {
            error_.clear();
            try {
                constructed_.emplace(rows(input));
            } catch (const std::invalid_argument &) {
                error_ = "invalid";
            }
        }

        void constructed_rows_are(std::int64_t row_count, std::int64_t col_count,
                                  std::string_view expected,
                                  jh::test::cucumber::StepContext &context) const {
            if (!context.expect(constructed_ &&
                                constructed_->rows() == static_cast<std::size_t>(row_count) &&
                                constructed_->cols() == static_cast<std::size_t>(col_count),
                                "constructed matrix shape differs"))
                return;
            const auto expected_values = numbers(expected);
            if (!context.expect(constructed_->size() == expected_values.size(),
                                "constructed matrix value count differs"))
                return;
            for (std::size_t i = 0; i < expected_values.size(); ++i) {
                context.expect(constructed_->raw()[i] == expected_values[i],
                               "constructed matrix value differs at position " + std::to_string(i));
            }
        }

        void multiply_incompatible(std::int64_t left_rows, std::int64_t left_cols,
                                   std::int64_t right_rows, std::int64_t right_cols) {
            error_.clear();
            try {
                Matrix left(static_cast<std::size_t>(left_rows), static_cast<std::size_t>(left_cols));
                Matrix right(static_cast<std::size_t>(right_rows), static_cast<std::size_t>(right_cols));
                static_cast<void>(left * right);
            } catch (const std::invalid_argument &) {
                error_ = "invalid";
            }
        }

        void construct_overflowing(std::int64_t columns) {
            error_.clear();
            try {
                Matrix oversized(std::numeric_limits<std::size_t>::max(),
                                 static_cast<std::size_t>(columns));
                static_cast<void>(oversized);
            } catch (const std::length_error &) {
                error_ = "length";
            }
        }

        void construct_shape(std::int64_t rows_count, std::int64_t cols_count) {
            constructed_.emplace(static_cast<std::size_t>(rows_count),
                                 static_cast<std::size_t>(cols_count));
        }

        void shape_has_zero_values(std::int64_t rows_count, std::int64_t cols_count,
                                   jh::test::cucumber::StepContext &context) const {
            if (!context.expect(constructed_ &&
                                constructed_->rows() == static_cast<std::size_t>(rows_count) &&
                                constructed_->cols() == static_cast<std::size_t>(cols_count),
                                "value-initialized matrix shape differs"))
                return;
            for (std::size_t i = 0; i < constructed_->size(); ++i) {
                context.expect(constructed_->raw()[i] == 0,
                               "matrix element was not value-initialized");
            }
        }

        void assign_coordinate(std::int64_t row, std::int64_t col,
                               std::int64_t rows_count, std::int64_t cols_count,
                               std::int64_t value) {
            constructed_.emplace(static_cast<std::size_t>(rows_count),
                                 static_cast<std::size_t>(cols_count));
            (*constructed_)(static_cast<std::size_t>(row), static_cast<std::size_t>(col)) =
                    static_cast<int>(value);
            coordinate_value_ = (*constructed_)(static_cast<std::size_t>(row),
                                                static_cast<std::size_t>(col));
        }

        void coordinate_contains(std::int64_t expected,
                                 jh::test::cucumber::StepContext &context) const {
            context.expect(coordinate_value_ == expected, "matrix coordinate value differs");
        }

        void access_outside(std::int64_t row, std::int64_t col,
                            std::int64_t rows_count, std::int64_t cols_count) {
            error_.clear();
            try {
                Matrix matrix(static_cast<std::size_t>(rows_count),
                              static_cast<std::size_t>(cols_count));
                static_cast<void>(matrix(static_cast<std::size_t>(row),
                                         static_cast<std::size_t>(col)));
            } catch (const std::out_of_range &) {
                error_ = "range";
            }
        }

        void invalid_error(jh::test::cucumber::StepContext &context) const {
            context.expect(error_ == "invalid", "matrix input should be rejected");
        }

        void length_error(jh::test::cucumber::StepContext &context) const {
            context.expect(error_ == "length", "overflowing matrix shape should be rejected");
        }

        void range_error(jh::test::cucumber::StepContext &context) const {
            context.expect(error_ == "range", "outside matrix coordinate should be rejected");
        }
    };

    using MatrixWorkflowDefinition = jh::test::cucumber::StepDefinition<
            MatrixWorkflowSteps,
            jh::test::cucumber::Given<"quantity rows <string> and product prices <string>",
                    &MatrixWorkflowSteps::given_quantities>,
            jh::test::cucumber::When<"regional order values are calculated",
                    &MatrixWorkflowSteps::calculate>,
            jh::test::cucumber::Then<"matrix values <string> have shape <int> by <int>",
                    &MatrixWorkflowSteps::values_are>,
            jh::test::cucumber::When<"quantity rows <string> are constructed",
                    &MatrixWorkflowSteps::construct_rows>,
            jh::test::cucumber::Then<"the matrix has <int> rows and <int> columns with values <string>",
                    &MatrixWorkflowSteps::constructed_rows_are>,
            jh::test::cucumber::When<"a <int> by <int> matrix is multiplied by a <int> by <int> matrix",
                    &MatrixWorkflowSteps::multiply_incompatible>,
            jh::test::cucumber::When<"a matrix with maximum rows and <int> columns is constructed",
                    &MatrixWorkflowSteps::construct_overflowing>,
            jh::test::cucumber::When<"a matrix with <int> rows and <int> columns is constructed",
                    &MatrixWorkflowSteps::construct_shape>,
            jh::test::cucumber::Then<"the matrix has <int> rows and <int> columns with zero values",
                    &MatrixWorkflowSteps::shape_has_zero_values>,
            jh::test::cucumber::When<"coordinate <int>,<int> of a <int> by <int> matrix is assigned <int>",
                    &MatrixWorkflowSteps::assign_coordinate>,
            jh::test::cucumber::Then<"the coordinate contains <int>",
                    &MatrixWorkflowSteps::coordinate_contains>,
            jh::test::cucumber::When<"coordinate <int>,<int> of a <int> by <int> matrix is accessed",
                    &MatrixWorkflowSteps::access_outside>,
            jh::test::cucumber::Then<"ragged rows are rejected", &MatrixWorkflowSteps::invalid_error>,
            jh::test::cucumber::Then<"incompatible dimensions are rejected", &MatrixWorkflowSteps::invalid_error>,
            jh::test::cucumber::Then<"the overflowing shape is rejected", &MatrixWorkflowSteps::length_error>,
            jh::test::cucumber::Then<"the outside coordinate is rejected", &MatrixWorkflowSteps::range_error>
    >;
} // namespace jh_toolkit_bdd
