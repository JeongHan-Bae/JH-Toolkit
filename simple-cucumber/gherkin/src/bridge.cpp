#include "bridge.hpp"

#include <exception>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include <cucumber/gherkin/parser.hpp>
#include <cucumber/gherkin/pickle_compiler.hpp>
#include <cucumber/messages/all.hpp>

namespace {
    namespace upstream = cucumber::gherkin;
    namespace messages = cucumber::messages;
    using jh::test::cucumber::bridge::Callback;
    using jh::test::cucumber::bridge::Event;
    using jh::test::cucumber::bridge::EventKind;

    struct CallbackStopped final : std::exception {};

    void emit(Callback callback, void *context, EventKind kind,
              std::string_view text = {}, std::size_t line = 0,
              std::size_t column = 0, std::uint8_t step_kind = 0) {
        const Event event{kind, text.data(), text.size(), line, column, step_kind};
        if (!callback(context, &event)) throw CallbackStopped{};
    }

    void remember_steps(const std::vector<messages::step> &steps,
                        std::unordered_map<std::string, messages::location> &locations) {
        for (const auto &step: steps) locations.emplace(step.id, step.location);
    }

    std::unordered_map<std::string, messages::location>
    collect_step_locations(const messages::feature &feature) {
        std::unordered_map<std::string, messages::location> locations;
        for (const auto &child: feature.children) {
            if (child.background) remember_steps(child.background->steps, locations);
            if (child.scenario) remember_steps(child.scenario->steps, locations);
            if (!child.rule) continue;
            for (const auto &rule_child: child.rule->children) {
                if (rule_child.background) remember_steps(rule_child.background->steps, locations);
                if (rule_child.scenario) remember_steps(rule_child.scenario->steps, locations);
            }
        }
        return locations;
    }

    std::uint8_t step_kind(const std::optional<messages::pickle_step_type> &type) {
        if (!type) return 0;
        switch (*type) {
            case messages::pickle_step_type::CONTEXT: return 1;
            case messages::pickle_step_type::ACTION: return 2;
            case messages::pickle_step_type::OUTCOME: return 3;
            default: return 0;
        }
    }

    void diagnostic(Callback callback, void *context, std::string_view message,
                    std::size_t line = 0, std::size_t column = 0) {
        emit(callback, context, EventKind::diagnostic, message, line, column);
    }
} // anonymous namespace

extern "C" JH_GHERKIN_BRIDGE_EXPORT int jh_gherkin_bridge_parse(
        const char *uri, std::size_t uri_length,
        const char *source, std::size_t source_length,
        Callback callback, void *context) {
    const std::string_view uri_view{uri, uri_length};
    const std::string_view source_view{source, source_length};
    try {
        messages::gherkin_document document;
        try {
            upstream::parser<> parser;
            document = parser.parse(uri_view, source_view);
        } catch (const upstream::parser_error &error) {
            const auto &location = error.location();
            diagnostic(callback, context, error.what(), location.line,
                       location.column.value_or(0));
            return 1;
        }
        if (!document.feature) {
            diagnostic(callback, context, "Gherkin document contains no Feature.");
            return 2;
        }

        const auto locations = collect_step_locations(*document.feature);
        upstream::pickle_compiler compiler;
        upstream::pickles pickles;
        try {
            pickles = compiler.compile(document, std::string{uri_view});
        } catch (const upstream::parser_error &error) {
            const auto &location = error.location();
            diagnostic(callback, context, error.what(), location.line,
                       location.column.value_or(0));
            return 1;
        }

        emit(callback, context, EventKind::feature, document.feature->name);
        for (const auto &pickle: pickles) {
            const auto scenario_line = pickle.location ? pickle.location->line : 0;
            const auto scenario_column = pickle.location ? pickle.location->column.value_or(0) : 0;
            emit(callback, context, EventKind::scenario, pickle.name,
                 scenario_line, scenario_column);
            for (const auto &pickle_step: pickle.steps) {
                auto line = scenario_line;
                auto column = scenario_column;
                if (!pickle_step.ast_node_ids.empty()) {
                    const auto found = locations.find(pickle_step.ast_node_ids.front());
                    if (found != locations.end()) {
                        line = found->second.line;
                        column = found->second.column.value_or(0);
                    }
                }
                emit(callback, context, EventKind::step, pickle_step.text,
                     line, column, step_kind(pickle_step.type));
                if (!pickle_step.argument) continue;
                if (pickle_step.argument->doc_string) {
                    diagnostic(callback, context,
                               "DocString step attachments are not supported yet.",
                               line, column);
                    return 3;
                }
                if (!pickle_step.argument->data_table) continue;
                for (const auto &source_row: pickle_step.argument->data_table->rows) {
                    emit(callback, context, EventKind::row);
                    for (const auto &cell: source_row.cells) {
                        emit(callback, context, EventKind::cell, cell.value);
                    }
                }
            }
        }
        return 0;
    } catch (const CallbackStopped &) {
        return 4;
    }
}
