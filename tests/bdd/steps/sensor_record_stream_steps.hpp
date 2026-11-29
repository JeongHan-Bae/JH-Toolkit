/**
 * @file sensor_record_stream_steps.hpp
 * @brief Virtual file and layered generator scenarios for sensor records.
 */

#pragma once

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

#include "jh/generator"
#include "jh/test/cucumber/cucumber.hpp"

namespace jh_toolkit_bdd::simulated::sensor {
    class MemoryFile {
        std::string bytes_;
        std::size_t bytes_read_ = 0;

    public:
        explicit MemoryFile(std::string bytes) : bytes_(std::move(bytes)) {}

        class Handle {
            MemoryFile *file_;
            std::size_t offset_ = 0;

        public:
            explicit Handle(MemoryFile &file) : file_(&file) {}

            [[nodiscard]] bool eof() const noexcept { return offset_ == file_->bytes_.size(); }

            [[nodiscard]] std::size_t read_into(std::string *chunk, std::size_t chunk_size) {
                const auto count = std::min(chunk_size, file_->bytes_.size() - offset_);
                chunk->assign(file_->bytes_.data() + offset_, count);
                offset_ += count;
                file_->bytes_read_ += count;
                return count;
            }
        };

        [[nodiscard]] Handle open() { return Handle{*this}; }

        [[nodiscard]] std::size_t bytes_read() const noexcept { return bytes_read_; }

        [[nodiscard]] std::size_t size() const noexcept { return bytes_.size(); }
    };

    struct SensorRecord {
        char source;
        int id;
        int reading;
        std::shared_ptr<const std::string> payload;
        std::size_t byte_length;
        std::shared_ptr<const std::string> original;
    };

    [[nodiscard]] inline std::size_t block_bytes(const std::deque<std::string> &blocks) {
        std::size_t size = 0;
        for (const auto &block: blocks) size += block.size();
        return size;
    }

    class SegmentedCharView {
        const std::deque<std::string> &blocks_;
        std::size_t position_;
        std::size_t end_;

        [[nodiscard]] char at_absolute(std::size_t position) const {
            for (const auto &block: blocks_) {
                if (position < block.size()) return block[position];
                position -= block.size();
            }
            throw std::out_of_range("segmented character position is outside the buffer");
        }

    public:
        SegmentedCharView(const std::deque<std::string> &blocks,
                          std::size_t first, std::size_t last)
                : blocks_(blocks), position_(first), end_(last) {}

        [[nodiscard]] std::size_t size() const noexcept { return end_ - position_; }

        [[nodiscard]] std::size_t position() const noexcept { return position_; }

        [[nodiscard]] bool eof() const noexcept { return position_ == end_; }

        [[nodiscard]] SegmentedCharView subview(std::size_t first, std::size_t last) const {
            if (first > last || last > end_) throw std::out_of_range("segmented subview is outside the record");
            return {blocks_, first, last};
        }

        void skip_to(std::size_t position) {
            if (position < position_ || position > end_) {
                throw std::out_of_range("segmented skip is outside the view");
            }
            position_ = position;
        }

        [[nodiscard]] std::size_t consumed_in_last_block() const {
            std::size_t preceding = 0;
            for (std::size_t i = 0; i + 1 < blocks_.size(); ++i) preceding += blocks_[i].size();
            if (blocks_.empty() || position_ <= preceding || position_ > block_bytes(blocks_)) {
                throw std::logic_error("completion is outside the newest block");
            }
            return position_ - preceding;
        }

        [[nodiscard]] char operator[](std::size_t offset) const {
            if (offset >= size()) throw std::out_of_range("segmented character offset is outside the view");
            return at_absolute(position_ + offset);
        }

        [[nodiscard]] std::optional<char> peek() const {
            if (eof()) return std::nullopt;
            return at_absolute(position_);
        }

        [[nodiscard]] std::optional<char> get() {
            const auto value = peek();
            if (value) ++position_;
            return value;
        }

        [[nodiscard]] bool equals(std::string_view expected) const {
            if (size() != expected.size()) return false;
            for (std::size_t i = 0; i < expected.size(); ++i) {
                if ((*this)[i] != expected[i]) return false;
            }
            return true;
        }

        [[nodiscard]] std::string materialize() const {
            std::string text;
            text.reserve(size());
            for (std::size_t i = 0; i < size(); ++i) text.push_back((*this)[i]);
            return text;
        }
    };

    inline void expect_text(SegmentedCharView &view, std::string_view expected) {
        for (const char value: expected) {
            const auto actual = view.get();
            if (!actual || *actual != value) throw std::invalid_argument("record structure differs");
        }
    }

    template<typename Integer>
    [[nodiscard]] Integer read_decimal(SegmentedCharView &view, char &delimiter) {
        Integer value = 0;
        bool has_digit = false;
        while (const auto current = view.get()) {
            if (*current < '0' || *current > '9') {
                if (!has_digit) throw std::invalid_argument("record number is missing");
                delimiter = *current;
                return value;
            }
            const Integer digit = static_cast<Integer>(*current - '0');
            if (value > (std::numeric_limits<Integer>::max() - digit) / 10) {
                throw std::invalid_argument("record number exceeds its range");
            }
            value = value * 10 + digit;
            has_digit = true;
        }
        throw std::invalid_argument("record number is incomplete");
    }

    class SensorRecordRule {
        enum class HeaderMode {
            discard, require_source
        };
        enum class FooterMode {
            optional, required
        };

        HeaderMode header_mode_ = HeaderMode::discard;
        FooterMode footer_mode_ = FooterMode::optional;
        std::optional<char> header_source_;
        bool saw_header_ = false;
        bool saw_footer_ = false;

    public:
        using object_type = SensorRecord;

        class MissingFooter final : public std::runtime_error {
        public:
            MissingFooter() : std::runtime_error("required file tail is missing") {}
        };

        class Builder {
            enum class Phase {
                open, source, close, data_open, id_i, id_d, id_equal, id_number,
                reading_label, reading_number, payload_label, payload_data, tail_rest
            };

            Phase phase_ = Phase::open;
            std::optional<char> source_;
            std::optional<int> id_;
            std::optional<int> reading_;
            std::optional<std::size_t> payload_start_;
            std::optional<std::size_t> payload_end_;
            int pending_id_ = 0;
            int pending_reading_ = 0;
            std::size_t label_position_ = 0;
            bool has_id_digit_ = false;
            bool has_reading_digit_ = false;
            bool complete_ = false;

        public:
            void consume(SegmentedCharView &view) {
                while (const auto value = view.get()) {
                    const char current = *value;
                    switch (phase_) {
                        case Phase::open:
                            if (current != '[') throw std::invalid_argument("record head is missing");
                            phase_ = Phase::source;
                            break;
                        case Phase::source:
                            source_ = current;
                            phase_ = Phase::close;
                            break;
                        case Phase::close:
                            if (current != ']') throw std::invalid_argument("record head is incomplete");
                            phase_ = Phase::data_open;
                            break;
                        case Phase::data_open:
                            if (current != '{') throw std::invalid_argument("record data is missing");
                            phase_ = Phase::id_i;
                            break;
                        case Phase::id_i:
                            if (current != 'i') throw std::invalid_argument("record id is missing");
                            phase_ = Phase::id_d;
                            break;
                        case Phase::id_d:
                            if (current != 'd') throw std::invalid_argument("record id is missing");
                            phase_ = Phase::id_equal;
                            break;
                        case Phase::id_equal:
                            if (current != '=') throw std::invalid_argument("record id is missing");
                            phase_ = Phase::id_number;
                            break;
                        case Phase::id_number:
                            if (current >= '0' && current <= '9') {
                                const int digit = current - '0';
                                if (pending_id_ > (std::numeric_limits<int>::max() - digit) / 10) {
                                    throw std::invalid_argument("record id exceeds int range");
                                }
                                pending_id_ = pending_id_ * 10 + digit;
                                has_id_digit_ = true;
                            } else if (current == ';' && has_id_digit_) {
                                id_ = pending_id_;
                                phase_ = Phase::reading_label;
                            } else {
                                throw std::invalid_argument("record id is incomplete");
                            }
                            break;
                        case Phase::reading_label:
                            if (current != std::string_view{"reading="}[label_position_++]) {
                                throw std::invalid_argument("record reading is missing");
                            }
                            if (label_position_ == 8) {
                                label_position_ = 0;
                                phase_ = Phase::reading_number;
                            }
                            break;
                        case Phase::reading_number:
                            if (current >= '0' && current <= '9') {
                                const int digit = current - '0';
                                if (pending_reading_ > (std::numeric_limits<int>::max() - digit) / 10) {
                                    throw std::invalid_argument("record reading exceeds int range");
                                }
                                pending_reading_ = pending_reading_ * 10 + digit;
                                has_reading_digit_ = true;
                            } else if (has_reading_digit_ && (current == ';' || current == '}')) {
                                reading_ = pending_reading_;
                                phase_ = current == ';' ? Phase::payload_label : Phase::tail_rest;
                            } else {
                                throw std::invalid_argument("record reading is incomplete");
                            }
                            break;
                        case Phase::payload_label:
                            if (current != std::string_view{"payload="}[label_position_++]) {
                                throw std::invalid_argument("record payload is missing");
                            }
                            if (label_position_ == 8) {
                                payload_start_ = view.position();
                                phase_ = Phase::payload_data;
                            }
                            break;
                        case Phase::payload_data:
                            if (current == '}') {
                                payload_end_ = view.position() - 1;
                                phase_ = Phase::tail_rest;
                            }
                            break;
                        case Phase::tail_rest:
                            if (current == '*') complete_ = true;
                            break;
                    }
                    if (complete_) return;
                }
            }

            [[nodiscard]] bool complete() const noexcept { return complete_; }

            [[nodiscard]] SensorRecord finish(const SegmentedCharView &view) &&{
                if (!complete_) throw std::logic_error("builder has not completed the record");
                auto current = view;
                expect_text(current, "[");
                const auto source = current.get();
                if (!source) throw std::invalid_argument("record source is missing");
                expect_text(current, "]{id=");
                char delimiter = 0;
                const int id = read_decimal<int>(current, delimiter);
                if (delimiter != ';') throw std::invalid_argument("record id delimiter is missing");
                expect_text(current, "reading=");
                const int reading = read_decimal<int>(current, delimiter);
                std::shared_ptr<const std::string> payload;
                if (delimiter == ';') {
                    expect_text(current, "payload=");
                    if (!payload_start_ || !payload_end_ || current.position() != *payload_start_) {
                        throw std::logic_error("builder lost its partial payload position");
                    }
                    payload = std::make_shared<const std::string>(
                            view.subview(*payload_start_, *payload_end_).materialize());
                    current.skip_to(*payload_end_);
                    expect_text(current, "}");
                } else if (delimiter != '}') {
                    throw std::invalid_argument("record data delimiter is missing");
                }
                expect_text(current, "[");
                const auto tail_source = current.get();
                if (!tail_source) throw std::invalid_argument("record tail source is missing");
                expect_text(current, ":");
                const int tail_id = read_decimal<int>(current, delimiter);
                if (delimiter != ':') throw std::invalid_argument("record tail id delimiter is missing");
                const int tail_reading = read_decimal<int>(current, delimiter);
                std::optional<std::size_t> tail_payload_size;
                if (delimiter == ':') {
                    tail_payload_size = read_decimal<std::size_t>(current, delimiter);
                }
                if (delimiter != ']') throw std::invalid_argument("record tail is incomplete");
                expect_text(current, "*");
                if (!current.eof()) throw std::invalid_argument("record has trailing data");

                SensorRecord record{*source, id, reading, std::move(payload), view.size(), {}};
                const bool payload_matches = static_cast<bool>(record.payload) == tail_payload_size.has_value() &&
                                             (!record.payload || record.payload->size() == *tail_payload_size);
                if (*tail_source != record.source || tail_id != record.id ||
                    tail_reading != record.reading || !payload_matches ||
                    source_ != record.source || id_ != record.id || reading_ != record.reading) {
                    throw std::domain_error("record verification failed");
                }
                return record;
            }
        };

        [[nodiscard]] Builder make_builder() const { return {}; }

        void require_source_header() noexcept { header_mode_ = HeaderMode::require_source; }

        void require_footer() noexcept { footer_mode_ = FooterMode::required; }

        [[nodiscard]] bool consume_file_line(char prefix, const SegmentedCharView &view) {
            if (prefix == '#') return false;
            if (prefix == '!') {
                if (saw_header_) throw std::invalid_argument("duplicate file header");
                if (header_mode_ == HeaderMode::discard) {
                    if (!view.equals("!records-v1\n")) throw std::invalid_argument("invalid file header");
                } else {
                    if (view.size() != 10 || view[0] != '!' || view[1] != 's' ||
                        view[2] != 'o' || view[3] != 'u' || view[4] != 'r' ||
                        view[5] != 'c' || view[6] != 'e' || view[7] != '=' ||
                        view[9] != '\n') {
                        throw std::invalid_argument("meaningful file header is missing its source");
                    }
                    header_source_ = view[8];
                }
                saw_header_ = true;
                return false;
            }
            if (header_mode_ == HeaderMode::require_source && !saw_header_) {
                throw std::invalid_argument("required file header is missing");
            }
            if (!view.equals("%done\n")) throw std::invalid_argument("invalid file tail");
            saw_footer_ = true;
            return true;
        }

        void on_eof() const {
            if (header_mode_ == HeaderMode::require_source && !saw_header_) {
                throw std::invalid_argument("required file header is missing");
            }
            if (footer_mode_ == FooterMode::required && !saw_footer_) throw MissingFooter{};
        }

        [[nodiscard]] std::size_t consume(Builder &builder, SegmentedCharView &view,
                                          std::size_t previous_tail) const {
            if (view.position() != previous_tail) {
                throw std::logic_error("record view does not start at the previous tail");
            }
            builder.consume(view);
            return builder.complete() ? view.consumed_in_last_block() : 0;
        }

        [[nodiscard]] SensorRecord finish(Builder &&builder, const SegmentedCharView &view) const {
            auto record = std::move(builder).finish(view);
            if (header_mode_ == HeaderMode::require_source &&
                (!header_source_ || record.source != *header_source_)) {
                throw std::domain_error("record source differs from the file header");
            }
            return record;
        }
    };

    class RetainingSensorRecordRule final : public SensorRecordRule {
    public:
        explicit RetainingSensorRecordRule(const SensorRecordRule &rule) : SensorRecordRule(rule) {}

        [[nodiscard]] SensorRecord finish(Builder &&builder, const SegmentedCharView &view) const {
            auto record = SensorRecordRule::finish(std::move(builder), view);
            // The object is already built and validated; this rule additionally copies its source text.
            record.original = std::make_shared<const std::string>(view.materialize());
            return record;
        }
    };

    inline void keep_tail(std::deque<std::string> &blocks, std::size_t &head,
                          std::size_t &tail, std::size_t consumed_in_last_block) {
        if (blocks.empty() || consumed_in_last_block == 0 ||
            consumed_in_last_block > blocks.back().size()) {
            throw std::logic_error("invalid completed block offset");
        }
        std::deque<std::string> remaining;
        if (consumed_in_last_block < blocks.back().size()) {
            remaining.emplace_back(std::move(blocks.back()));
        }
        blocks.swap(remaining);
        head = tail = blocks.empty() ? 0 : consumed_in_last_block;
    }

    /// @brief Append each chunk in place and yield its valid byte count; a short read requires EOF.
    inline jh::generator<std::size_t> read_chunks(MemoryFile::Handle handle,
                                                  std::size_t chunk_size,
                                                  std::size_t max_blocks,
                                                  std::deque<std::string> *blocks) {
        for (;;) {
            if (handle.eof()) co_return;
            if (blocks->size() >= max_blocks) {
                throw std::length_error("record exceeds the active chunk budget");
            }
            blocks->emplace_back();
            const auto count = handle.read_into(&blocks->back(), chunk_size);
            if (count == 0) {
                blocks->pop_back();
                co_return;
            }
            if (count > blocks->back().size() ||
                (count < chunk_size && !handle.eof())) {
                throw std::logic_error("invalid chunk byte count or short read without EOF");
            }
            co_yield count;
        }
    }

    template<typename Rule>
    inline jh::generator<typename Rule::object_type> parse_records(MemoryFile::Handle handle,
                                                                   std::size_t chunk_size,
                                                                   std::size_t max_blocks,
                                                                   Rule rule) {
        std::deque<std::string> blocks;
        auto chunks = read_chunks(handle, chunk_size, max_blocks, &blocks);
        auto builder = rule.make_builder();
        std::size_t head = 0, tail = 0;
        auto pull_chunk = [&] {
            if (!chunks.next()) return false;
            const auto count = chunks.value().value();
            if (count == 0 || blocks.empty() || count > blocks.back().size()) {
                throw std::logic_error("chunk count differs from the appended block");
            }
            blocks.back().resize(count);
            return true;
        };

        for (;;) {
            if (head == block_bytes(blocks)) {
                if (!pull_chunk()) {
                    rule.on_eof();
                    co_return;
                }
            }
            const char prefix = SegmentedCharView(blocks, head, head + 1).peek().value();
            if (prefix == '!' || prefix == '#' || prefix == '%') {
                bool complete = false;
                std::size_t consumed_in_last_block = 0;
                {
                    auto available = SegmentedCharView(blocks, tail, block_bytes(blocks));
                    while (const auto value = available.get()) {
                        if (*value == '\n') {
                            complete = true;
                            break;
                        }
                    }
                    tail = available.position();
                    if (complete) consumed_in_last_block = available.consumed_in_last_block();
                }
                if (!complete) {
                    if (pull_chunk()) continue;
                    throw std::runtime_error("incomplete file line");
                }
                const bool file_complete = rule.consume_file_line(
                        prefix, SegmentedCharView(blocks, head, tail));
                if (file_complete) {
                    keep_tail(blocks, head, tail, consumed_in_last_block);
                    blocks.clear();
                    co_return;
                }
                keep_tail(blocks, head, tail, consumed_in_last_block);
                continue;
            }
            if (prefix != '[') {
                throw std::invalid_argument("unknown file content");
            }
            const auto consumed_in_last_block = [&] {
                auto available = SegmentedCharView(blocks, tail, block_bytes(blocks));
                const auto consumed = rule.consume(builder, available, tail);
                tail = available.position();
                return consumed;
            }();
            if (consumed_in_last_block == 0) {
                if (pull_chunk()) continue;
                throw std::runtime_error("incomplete final record");
            }
            auto record = rule.finish(std::move(builder), SegmentedCharView(blocks, head, tail));
            keep_tail(blocks, head, tail, consumed_in_last_block);
            builder = rule.make_builder();
            co_yield record;
        }
    }
} // namespace jh_toolkit_bdd::simulated::sensor

namespace jh_toolkit_bdd {
    class SensorRecordStreamSteps final {
        std::optional<simulated::sensor::MemoryFile> file_;
        simulated::sensor::SensorRecordRule rule_;
        bool retain_original_ = false;
        std::optional<jh::generator<simulated::sensor::SensorRecord>> records_;
        std::optional<simulated::sensor::SensorRecord> current_;
        bool yielded_ = false;
        bool generator_done_ = false;
        std::string error_;

        void set_file(std::string bytes) {
            records_.reset();
            file_.emplace(std::move(bytes));
            current_.reset();
            yielded_ = false;
            generator_done_ = false;
            error_.clear();
        }

        static std::optional<std::string> encode_record_row(
                const jh::test::cucumber::DataTableRow &row,
                bool close_record, jh::test::cucumber::StepContext &context) {
            const auto source = row.at("source");
            const auto id_text = row.at("id");
            const auto reading_text = row.at("reading");
            const auto payload_char = row.at("payload_char");
            const auto repetitions_text = row.at("repetitions");
            const auto record_bytes_text = row.at("record_bytes");
            if (!context.expect(source && id_text && reading_text && payload_char &&
                                repetitions_text && record_bytes_text,
                                "record rows need source, id, reading, payload_char, repetitions, and record_bytes")) {
                return std::nullopt;
            }
            int id = 0, reading = 0;
            std::size_t repetitions = 0, record_bytes = 0;
            const auto id_result = std::from_chars(id_text->data(), id_text->data() + id_text->size(), id);
            const auto reading_result = std::from_chars(reading_text->data(),
                                                        reading_text->data() + reading_text->size(), reading);
            const auto repetitions_result = std::from_chars(repetitions_text->data(),
                                                            repetitions_text->data() + repetitions_text->size(),
                                                            repetitions);
            const auto record_bytes_result = std::from_chars(record_bytes_text->data(),
                                                             record_bytes_text->data() + record_bytes_text->size(),
                                                             record_bytes);
            if (!context.expect(source->size() == 1 &&
                                id_result.ec == std::errc{} && id_result.ptr == id_text->data() + id_text->size() &&
                                reading_result.ec == std::errc{} &&
                                reading_result.ptr == reading_text->data() + reading_text->size() &&
                                repetitions_result.ec == std::errc{} &&
                                repetitions_result.ptr == repetitions_text->data() + repetitions_text->size() &&
                                record_bytes_result.ec == std::errc{} &&
                                record_bytes_result.ptr == record_bytes_text->data() + record_bytes_text->size() &&
                                (*payload_char == "none" ? repetitions == 0 : payload_char->size() == 1),
                                "record row contains invalid field values"))
                return std::nullopt;

            std::string bytes = "[" + std::string(*source) + "]{id=" + std::to_string(id) +
                                ";reading=" + std::to_string(reading);
            if (*payload_char != "none") {
                bytes += ";payload=";
                bytes.append(repetitions, payload_char->front());
            }
            if (close_record) {
                bytes += "}[" + std::string(*source) + ":" + std::to_string(id) +
                         ":" + std::to_string(reading);
                if (*payload_char != "none") bytes += ":" + std::to_string(repetitions);
                bytes += "]*";
            }
            if (!context.expect(bytes.size() == record_bytes,
                                "encoded record length differs from the feature table"))
                return std::nullopt;
            return bytes;
        }

    public:
        void given_parts(const jh::test::cucumber::DataTable &table,
                         jh::test::cucumber::StepContext &context) {
            std::string bytes;
            for (const auto &row: table.rows()) {
                const auto kind = row.at("kind");
                const auto text = row.at("text");
                if (!context.expect(kind && text, "file parts need kind and text columns")) return;
                if (*kind == "header") bytes += "!" + std::string(*text) + "\n";
                else if (*kind == "comment") bytes += "#" + std::string(*text) + "\n";
                else if (*kind == "footer") bytes += "%" + std::string(*text) + "\n";
                else if (*kind == "record") bytes += *text;
                else {
                    context.fail("unknown virtual file part");
                    return;
                }
            }
            set_file(std::move(bytes));
        }

        void given_empty_file() { set_file({}); }

        void given_sensor_records(const jh::test::cucumber::DataTable &table,
                                  jh::test::cucumber::StepContext &context) {
            std::string bytes;
            for (const auto &row: table.rows()) {
                auto encoded = encode_record_row(row, true, context);
                if (!encoded) return;
                bytes += *encoded;
            }
            set_file(std::move(bytes));
        }

        void given_unclosed_sensor_record(const jh::test::cucumber::DataTable &table,
                                          jh::test::cucumber::StepContext &context) {
            if (!context.expect(table.rows().size() == 1,
                                "an unclosed record needs exactly one declared row"))
                return;
            auto encoded = encode_record_row(table.rows().front(), false, context);
            if (encoded) set_file(std::move(*encoded));
        }

        void require_source_header() { rule_.require_source_header(); }

        void require_completion_tail() { rule_.require_footer(); }

        void retain_original_rule() { retain_original_ = true; }

        void open_pipeline_with_limit(std::int64_t chunk_size, std::int64_t max_blocks) {
            if (chunk_size <= 0 || max_blocks <= 0 ||
                static_cast<std::uint64_t>(chunk_size) > std::numeric_limits<std::size_t>::max()) {
                error_ = "invalid-size";
                return;
            }
            if (retain_original_) {
                records_.emplace(simulated::sensor::parse_records(
                        file_->open(), static_cast<std::size_t>(chunk_size),
                        static_cast<std::size_t>(max_blocks),
                        simulated::sensor::RetainingSensorRecordRule{rule_}));
            } else {
                records_.emplace(simulated::sensor::parse_records(
                        file_->open(), static_cast<std::size_t>(chunk_size),
                        static_cast<std::size_t>(max_blocks), rule_));
            }
        }

        void open_pipeline(std::int64_t chunk_size) {
            open_pipeline_with_limit(chunk_size, 16);
        }

        void request_next() {
            current_.reset();
            yielded_ = false;
            generator_done_ = false;
            error_.clear();
            try {
                if (records_->next()) {
                    yielded_ = true;
                    current_ = records_->value().value();
                }
                generator_done_ = records_->done();
            } catch (const std::invalid_argument &) {
                error_ = "structure";
            } catch (const std::domain_error &) {
                error_ = "verification";
            } catch (const std::length_error &) {
                error_ = "length";
            } catch (const simulated::sensor::SensorRecordRule::MissingFooter &) {
                error_ = "missing-footer";
            } catch (const std::runtime_error &) {
                error_ = "incomplete";
            }
        }

        void no_bytes_read(jh::test::cucumber::StepContext &context) const {
            context.expect(file_->bytes_read() == 0, "opening the pipeline read the file");
        }

        void record_is(std::string_view source, std::int64_t id, std::int64_t reading,
                       jh::test::cucumber::StepContext &context) const {
            context.expect(yielded_ && current_ && !source.empty() &&
                           current_->source == source.front() &&
                           current_->id == id && current_->reading == reading,
                           "the yielded record fields differ");
        }

        void file_read_is(std::int64_t count, jh::test::cucumber::StepContext &context) const {
            context.expect(file_->bytes_read() == static_cast<std::size_t>(count),
                           "the file handle read too far");
        }

        void complete_file_read(jh::test::cucumber::StepContext &context) const {
            context.expect(file_->bytes_read() == file_->size(), "the final file bytes were not read");
        }

        void sized_record_is(std::int64_t size, jh::test::cucumber::StepContext &context) const {
            context.expect(yielded_ && current_ &&
                           current_->byte_length == static_cast<std::size_t>(size),
                           "the requested record length or validation differs");
        }

        void payload_is(const jh::test::cucumber::DataTable &table,
                        jh::test::cucumber::StepContext &context) const {
            if (!context.expect(table.rows().size() == 1,
                                "one expected payload row is required"))
                return;
            const auto character = table.rows().front().at("character");
            const auto count_text = table.rows().front().at("repetitions");
            if (!context.expect(character && count_text && character->size() == 1,
                                "payload expectation needs one character and a repetition count"))
                return;
            std::size_t count = 0;
            const auto parsed = std::from_chars(count_text->data(), count_text->data() + count_text->size(), count);
            if (!context.expect(parsed.ec == std::errc{} &&
                                parsed.ptr == count_text->data() + count_text->size(),
                                "payload repetition count is invalid"))
                return;
            context.expect(current_ && current_->payload &&
                           current_->payload->size() == count &&
                           std::all_of(current_->payload->begin(), current_->payload->end(),
                                       [expected = character->front()](char actual) { return actual == expected; }),
                           "the payload field was not completed across chunks");
        }

        void original_is(const jh::test::cucumber::DataTable &table,
                         jh::test::cucumber::StepContext &context) const {
            if (!context.expect(table.rows().size() == 1,
                                "one expected original-text row is required"))
                return;
            const auto expected = table.rows().front().at("text");
            context.expect(expected && current_ && current_->original && *current_->original == *expected,
                           "the retaining rule did not preserve source text");
        }

        void original_is_absent(jh::test::cucumber::StepContext &context) const {
            context.expect(current_ && !current_->original,
                           "the field-only rule retained source text");
        }

        void rejected_as(std::string_view reason, jh::test::cucumber::StepContext &context) const {
            context.expect(!yielded_ && !current_ && error_ == reason,
                           "the record parser rejection differs");
        }

        void active(jh::test::cucumber::StepContext &context) const {
            context.expect(yielded_ && current_ && !generator_done_ && error_.empty(),
                           "the parser finished before advancing past the last record");
        }

        void exhausted(jh::test::cucumber::StepContext &context) const {
            context.expect(!yielded_ && !current_ && generator_done_ && error_.empty(),
                           "the record stream did not end cleanly");
        }

        void invalid_size(jh::test::cucumber::StepContext &context) const {
            context.expect(error_ == "invalid-size" && !records_, "zero chunk size was accepted");
        }
    };

    using SensorRecordStreamDefinition = jh::test::cucumber::StepDefinition<
            SensorRecordStreamSteps,
            jh::test::cucumber::Given<"a virtual file with these parts",
                    &SensorRecordStreamSteps::given_parts>,
            jh::test::cucumber::Given<"an empty virtual file",
                    &SensorRecordStreamSteps::given_empty_file>,
            jh::test::cucumber::Given<"a virtual file with these sensor records",
                    &SensorRecordStreamSteps::given_sensor_records>,
            jh::test::cucumber::Given<"a virtual file ending with this unclosed sensor record",
                    &SensorRecordStreamSteps::given_unclosed_sensor_record>,
            jh::test::cucumber::Given<"the file rule requires a source header",
                    &SensorRecordStreamSteps::require_source_header>,
            jh::test::cucumber::Given<"the file rule requires a completion tail",
                    &SensorRecordStreamSteps::require_completion_tail>,
            jh::test::cucumber::Given<"the record rule retains original text",
                    &SensorRecordStreamSteps::retain_original_rule>,
            jh::test::cucumber::When<"its handle feeds chunks of size <int> into a record parser",
                    &SensorRecordStreamSteps::open_pipeline>,
            jh::test::cucumber::When<"its handle feeds chunks of size <int> with at most <int> blocks into a record parser",
                    &SensorRecordStreamSteps::open_pipeline_with_limit>,
            jh::test::cucumber::When<"the next record is requested",
                    &SensorRecordStreamSteps::request_next>,
            jh::test::cucumber::Then<"no file bytes have been read",
                    &SensorRecordStreamSteps::no_bytes_read>,
            jh::test::cucumber::Then<"the record is <string> with id <int>, reading <int>",
                    &SensorRecordStreamSteps::record_is>,
            jh::test::cucumber::Then<"the file has read <int> bytes",
                    &SensorRecordStreamSteps::file_read_is>,
            jh::test::cucumber::Then<"the complete file has been read",
                    &SensorRecordStreamSteps::complete_file_read>,
            jh::test::cucumber::Then<"a validated record of <int> bytes is yielded",
                    &SensorRecordStreamSteps::sized_record_is>,
            jh::test::cucumber::Then<"the payload matches these declared contents",
                    &SensorRecordStreamSteps::payload_is>,
            jh::test::cucumber::Then<"the record retains original text",
                    &SensorRecordStreamSteps::original_is>,
            jh::test::cucumber::Then<"the record has no original text",
                    &SensorRecordStreamSteps::original_is_absent>,
            jh::test::cucumber::Then<"the record is rejected as <string>",
                    &SensorRecordStreamSteps::rejected_as>,
            jh::test::cucumber::Then<"the record parser remains active",
                    &SensorRecordStreamSteps::active>,
            jh::test::cucumber::Then<"the record parser is exhausted",
                    &SensorRecordStreamSteps::exhausted>,
            jh::test::cucumber::Then<"the chunk size is rejected",
                    &SensorRecordStreamSteps::invalid_size>
    >;
} // namespace jh_toolkit_bdd
