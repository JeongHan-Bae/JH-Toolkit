#include "jh/immutable_str"

bool immutable_str_literal_comparisons(const jh::shared_str_ptr<> &value) {
    const jh::shared_str_eq<> equal;
    return equal(value, "hello") && equal("hello", value);
}

bool immutable_str_null_pointer_comparisons(const jh::shared_str_ptr<> &value) {
    const jh::shared_str_eq<> equal;
    const char *null_text = nullptr;
    return !equal(value, null_text) && !equal(null_text, value);
}
