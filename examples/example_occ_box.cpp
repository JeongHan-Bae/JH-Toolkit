/**
 * @file example_occ_box.cpp
 * @brief Demonstrates direct occ_box snapshot and pointer update operations.
 */

#include <iostream>
#include <string>
#include <jh/concurrency>

#include "ensure_output.h"

#if IS_WINDOWS
static EnsureOutput ensure_output_setup;
#endif // guard: Windows console output setup

namespace example {

    struct Foo {
        int x;
        std::string name;

        [[nodiscard]] std::string to_string() const {
            return "Foo{x=" + std::to_string(x) + ", name=\"" + name + "\"}";
        }
    };

    /**
     * @brief Demonstrates pointer-based replacement without deep-copying old state.
     *
     * @details
     * <p>
     * <code>write_ptr()</code> expresses an important OCC idea: build the next immutable state
     * directly, then publish it with a single commit. Instead of mutating or cloning
     * the current object graph, this example creates a fresh <code>Foo</code>.
     * </p>
     *
     * @par Philosophy
     * <p>
     * The box owns versioned snapshots. Writers produce a candidate snapshot and readers
     * observe either the old snapshot or the new one, never a partial state.
     * </p>
     *
     * @par Expected result
     * <p>
     * Final value is a newly constructed <code>Foo</code> with <code>x + 2</code> and a changed
     * <code>name</code>.
     * </p>
     */
    void pointer_replacement_no_copy() {
        std::cout << "\n\U0001F539 Pointer Replacement (No Copy):\n";

        jh::conc::occ_box<Foo> box(10, "original");

        // Replace with a *new object* instead of copying the old one
        box.write_ptr([](const std::shared_ptr<Foo> &old) {
            return std::make_shared<Foo>(Foo{old->x + 2, "new-constructed"});
        });

        // Verify result
        auto result = box.read([](const Foo &f) {
            return f.to_string();
        });
        std::cout << "Replaced: " << result << "\n";
    }

    /**
     * @brief Demonstrates pointer-based <code>apply_to</code> with object replacement.
     *
     * @details
     * <ul>
     *   <li>Uses multi-box atomicity with <code>apply_to</code>.</li>
     *   <li>Uses build-new-and-publish with pointer-returning lambdas.</li>
     * </ul>
     *
     * @par Philosophy
     * <p>
     * When payloads are non-trivial, replacing snapshots with freshly built objects
     * keeps update intent explicit and avoids accidental in-place mutation patterns.
     * </p>
     *
     * @par Expected result
     * <ul>
     *   <li><code>A: Foo{x=1, "Alice"} -&gt; Foo{x=11, "Alice-updated"}</code></li>
     *   <li><code>B: Foo{x=2, "Bob"} -&gt; Foo{x=22, "Bob-updated"}</code></li>
     * </ul>
     */
    void apply_to_ptr_example() {
        std::cout << "\n\U0001F539 Apply-To Example (Pointer Version, Foo):\n";

        jh::conc::occ_box<Foo> userA(1, "Alice");
        jh::conc::occ_box<Foo> userB(2, "Bob");

        bool ok = jh::conc::apply_to(
                std::tie(userA, userB),
                std::make_tuple(
                        [](const std::shared_ptr<Foo> &a) {
                            return std::make_shared<Foo>(Foo{a->x + 10, a->name + "-updated"});
                        },
                        [](const std::shared_ptr<Foo> &b) {
                            return std::make_shared<Foo>(Foo{b->x * 11, b->name + "-updated"});
                        }
                )
        );

        if (!ok) {
            std::cout << "Atomic update failed due to conflict\n";
        }

        auto finalA = userA.read([](const Foo &f) { return f.to_string(); });
        auto finalB = userB.read([](const Foo &f) { return f.to_string(); });

        std::cout << "Final values:\n"
                  << "  A = " << finalA << "\n"
                  << "  B = " << finalB << "\n";
        std::cout << "Versions: A=" << userA.get_version()
                  << ", B=" << userB.get_version() << "\n";
    }

} // namespace example


/**
 * @brief Runs all <code>occ_box</code> examples in this file.
 * @return Process exit code.
 */
int main() {
    example::pointer_replacement_no_copy();
    example::apply_to_ptr_example();
    return 0;
}
