#include "jh/test/cucumber/gherkin.hpp"

#include <exception>
#include <fstream>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "bridge.hpp"

namespace jh::test::cucumber {
    namespace {
        void set_diagnostic(GherkinDiagnostic *diagnostic, std::string_view uri,
                            std::string_view message, SourceLocation location = {}) {
            if (!diagnostic) return;
            diagnostic->uri.assign(uri);
            diagnostic->message.assign(message);
            diagnostic->location = location;
        }

        struct ParseState {
            Feature feature;
            std::vector<std::vector<std::string>> rows;
            GherkinDiagnostic *diagnostic;
            std::optional<gherkin_error> error;
            std::exception_ptr exception;

            bool finish_table() {
                if (rows.empty()) return true;
                auto table = DataTable::from_rows(std::move(rows));
                rows.clear();
                if (!table) {
                    error = gherkin_error::invalid_data_table;
                    set_diagnostic(diagnostic, feature.uri,
                                   "Gherkin DataTable rows have an invalid shape.",
                                   feature.scenarios.back().steps.back().location);
                    return false;
                }
                feature.scenarios.back().steps.back().table = std::move(*table);
                return true;
            }

            bool receive(const bridge::Event &event) {
                const std::string_view text = event.text
                                              ? std::string_view{event.text, event.length}
                                              : std::string_view{};
                switch (event.kind) {
                    case bridge::EventKind::feature:
                        feature.name.assign(text);
                        break;
                    case bridge::EventKind::scenario:
                        if (!finish_table()) return false;
                        feature.scenarios.push_back(Scenario{});
                        feature.scenarios.back().name.assign(text);
                        feature.scenarios.back().location = {event.line, event.column};
                        break;
                    case bridge::EventKind::step: {
                        if (!finish_table()) return false;
                        Step step;
                        step.text.assign(text);
                        step.location = {event.line, event.column};
                        switch (event.step_kind) {
                            case 1: step.kind = StepKind::given; break;
                            case 2: step.kind = StepKind::when; break;
                            case 3: step.kind = StepKind::then; break;
                            default: step.kind = StepKind::unknown; break;
                        }
                        feature.scenarios.back().steps.push_back(std::move(step));
                        break;
                    }
                    case bridge::EventKind::row:
                        rows.emplace_back();
                        break;
                    case bridge::EventKind::cell:
                        rows.back().emplace_back(text);
                        break;
                    case bridge::EventKind::diagnostic:
                        set_diagnostic(diagnostic, feature.uri, text,
                                       {event.line, event.column});
                        break;
                }
                return true;
            }
        };

        bool receive_event(void *context, const bridge::Event *event) {
            auto &state = *static_cast<ParseState *>(context);
            try {
                return state.receive(*event);
            } catch (...) {
                state.exception = std::current_exception();
                return false;
            }
        }
    } // anonymous namespace

    jh::meta::expected<Feature, gherkin_error> parse_feature(
            std::string_view uri, std::string_view source,
            GherkinDiagnostic *diagnostic) {
        ParseState state{{}, {}, diagnostic, {}, {}};
        state.feature.uri.assign(uri);
        const int status = jh_gherkin_bridge_parse(uri.data(), uri.size(),
                                                    source.data(), source.size(),
                                                    receive_event, &state);
        if (state.exception) std::rethrow_exception(state.exception);
        if (state.error) return jh::meta::unexpected(*state.error);
        switch (status) {
            case 0:
                if (!state.finish_table()) return jh::meta::unexpected(*state.error);
                return std::move(state.feature);
            case 1: return jh::meta::unexpected(gherkin_error::syntax_error);
            case 2: return jh::meta::unexpected(gherkin_error::missing_feature);
            case 3: return jh::meta::unexpected(gherkin_error::unsupported_doc_string);
            default: throw std::runtime_error("Gherkin bridge callback stopped unexpectedly");
        }
    }

    jh::meta::expected<Feature, gherkin_error> parse_feature_file(
            std::string_view path, GherkinDiagnostic *diagnostic) {
        std::ifstream file{std::string{path}, std::ios::binary};
        if (!file) {
            set_diagnostic(diagnostic, path, "Unable to open feature file.");
            return jh::meta::unexpected(gherkin_error::io_failure);
        }
        std::string source(std::istreambuf_iterator<char>{file},
                           std::istreambuf_iterator<char>{});
        if (file.bad()) {
            set_diagnostic(diagnostic, path, "Unable to read feature file.");
            return jh::meta::unexpected(gherkin_error::io_failure);
        }
        return parse_feature(path, source, diagnostic);
    }
} // namespace jh::test::cucumber
