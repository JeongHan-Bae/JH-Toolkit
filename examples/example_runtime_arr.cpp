/**
 * @file example_runtime_arr.cpp
 * @brief Basic runtime_arr usage and interoperability.
 */

#include <jh/runtime_arr>
#include "ensure_output.h"
#include <iostream>

#if IS_WINDOWS
static EnsureOutput ensure_output_setup;
#endif // guard: Windows console output setup

/**
 * @page runtime_arr_basic_usage Recommended API Usage Patterns
 *
 * <h3>Overview</h3>
 *
 * The following examples demonstrate common and recommended ways to use
 * <code>jh::runtime_arr</code> directly as a container.
 *
 * These examples focus on practical usage patterns that mirror
 * <code>std::vector</code> initialization semantics without in-place resizing.
 *
 * <h3>Key Differences from std::vector</h3>
 *
 * <ul>
 *   <li>The array has no in-place resize operation; move assignment can replace its storage.</li>
 *   <li>Copying is intentionally disabled.</li>
 *   <li>Moving is supported.</li>
 *   <li>Elements remain mutable.</li>
 * </ul>
 *
 * Initialization syntax is intentionally designed to feel familiar
 * to users of <code>std::vector</code>.
 *
 */

#include <numeric>

namespace example {

    void example_runtime_arr_basic_usage() {
        std::cout << "\n===== runtime_arr basic usage =====\n\n";

        /* =====================================================
           1. Size-based construction
           ===================================================== */

        jh::runtime_arr<int> a(5);

        std::cout << "size-based construction:\n";

        for (std::size_t i = 0; i < a.size(); ++i)
            a[i] = static_cast<int>(i * 10);

        for (auto v: a)
            std::cout << v << " ";

        std::cout << "\n\n";


        /* =====================================================
           2. Initializer-list construction
           (same syntax as std::vector)
           ===================================================== */

        jh::runtime_arr<int> b{1, 2, 3, 4, 5};

        std::cout << "initializer list construction:\n";

        for (auto v: b)
            std::cout << v << " ";

        std::cout << "\n\n";


        /* =====================================================
           3. Single-element initialization
           ===================================================== */

        jh::runtime_arr<int> single{42};

        std::cout << "single element:\n";
        std::cout << single[0] << "\n\n";


        /* =====================================================
           4. Construction from std::vector (move)
           ===================================================== */

        std::vector<int> vec{10, 20, 30, 40};

        jh::runtime_arr<int> c(std::move(vec));

        std::cout << "constructed from std::vector (move):\n";

        for (auto v: c)
            std::cout << v << " ";

        std::cout << "\n\n";


        /* =====================================================
           5. Move conversion back to std::vector
           ===================================================== */
        /**
         * <h4>Move conversion to <code>std::vector</code></h4>
         *
         * Because the conversion operator is declared as:
         *
         * @code
         * operator std::vector<T>() &&
         * @endcode
         *
         * the conversion is only available for rvalues. This enforces
         * explicit ownership transfer and prevents accidental copying.
         *
         * <b>Correct usage:</b>
         *
         * @code
         * jh::runtime_arr&lt;int&gt; c1{1,2,3,4,5};
         * jh::runtime_arr&lt;int&gt; c2{1,2,3,4,5};
         *
         * std::vector&lt;int&gt; vec2{std::move(c1)};
         *
         * auto vec3 = std::vector&lt;int&gt;{std::move(c2)};
         * @endcode
         *
         * <b>Incorrect usage (will not compile as intended):</b>
         *
         * @code
         * jh::runtime_arr&lt;int&gt; c{1,2,3,4,5};
         *
         * std::vector&lt;int&gt; vec = std::move(c);
         * // ERROR: copy-initialization does not use this conversion as intended
         * @endcode
         *
         * In practice, prefer direct construction:
         *
         * @code
         * std::vector&lt;int&gt; vec{std::move(c)};
         * @endcode
         */
        std::vector<int> vec2{std::move(c)};

        std::cout << "moved back into std::vector:\n";

        for (auto v: vec2)
            std::cout << v << " ";

        std::cout << "\n\n";


        /* =====================================================
           6. Explicit deep copy pattern
           ===================================================== */

        jh::runtime_arr<int> src{1, 2, 3, 4, 5};

        jh::runtime_arr<int> dst(src.size());

        std::copy(src.begin(), src.end(), dst.begin());

        std::cout << "manual deep copy:\n";

        for (auto v: dst)
            std::cout << v << " ";

        std::cout << "\n\n";


        /* =====================================================
           7. Range algorithm compatibility
           ===================================================== */

        jh::runtime_arr<int> r{1, 2, 3, 4, 5};

        int sum = std::accumulate(r.begin(), r.end(), 0);

        std::cout << "sum via std::algorithm = "
                  << sum << "\n\n";


        /* =====================================================
           8. POD fast initialization
           ===================================================== */

        jh::runtime_arr<int> fast(
                1024,
                jh::runtime_arr<int>::uninitialized
        );

        for (std::size_t i = 0; i < fast.size(); ++i)
            fast[i] = static_cast<int>(i);

        std::cout << "POD uninitialized allocation filled manually\n";

        std::cout << "\n===== end runtime_arr usage =====\n";
    }

} // namespace example

/**
 * @page runtime_arr_ranges_interop Interoperability with std::ranges and std::span
 *
 * <h3>Overview</h3>
 *
 * This example demonstrates how <code>jh::runtime_arr&lt;T&gt;</code>
 * interacts with C++20 <code>std::ranges</code> algorithms and
 * with <code>std::span</code>.
 *
 * <p>
 * The generic <code>runtime_arr&lt;T&gt;</code> is an owning fixed-size container.
 * It is not a view and it is intentionally non-copyable.
 * Therefore, when view-like slicing behavior is needed,
 * the canonical bridge is:
 * </p>
 *
 * @code
 * arr.as_span()
 * @endcode
 *
 * <p>
 * which produces a lightweight non-owning <code>std::span&lt;T&gt;</code>
 * over the same storage.
 * </p>
 *
 * <h3>What This Example Shows</h3>
 *
 * <ul>
 *   <li>Direct use of <code>runtime_arr&lt;T&gt;</code> with
 *       <code>std::ranges</code> algorithms.</li>
 *   <li>Use of <code>.as_span()</code> as a range/view bridge.</li>
 *   <li>Use of <code>std::span::subspan()</code> for slicing.</li>
 *   <li>Propagation of writes performed through span-based subranges.</li>
 * </ul>
 *
 * <h3>Important Note</h3>
 *
 * <p>
 * Since <code>runtime_arr</code> is move-only and not itself a view,
 * many view-oriented interactions are most naturally expressed
 * through <code>std::span</code>.
 * In practice, <code>std::span</code> is the recommended adapter
 * for this purpose.
 * </p>
 */

#include <ranges>
#include <span>
#include <algorithm>

namespace example {

    void example_runtime_arr_ranges_interop() {
        std::cout << "\n===== runtime_arr ranges interop =====\n\n";

        /* =====================================================
           1. runtime_arr as input to std::ranges algorithms
           ===================================================== */

        jh::runtime_arr<int> data{1, 2, 3, 4, 5, 6, 7, 8};

        const auto even_count = std::ranges::count_if(
                data,
                [](int x) { return x % 2 == 0; }
        );

        std::cout << "even element count in runtime_arr = "
                  << even_count << "\n";

        const auto found = std::ranges::find(data, 5);

        std::cout << "value 5 "
                  << (found != data.end() ? "found" : "not found")
                  << " in runtime_arr\n\n";


        /* =====================================================
           2. Obtain a span view from runtime_arr
           ===================================================== */

        std::span<int> whole = data.as_span();

        const auto gt_four = std::ranges::count_if(
                whole,
                [](int x) { return x > 4; }
        );

        std::cout << "elements > 4 in span view = "
                  << gt_four << "\n\n";


        /* =====================================================
           3. Slice with subspan()
           ===================================================== */

        std::span<int> middle = whole.subspan(2, 4);

        std::cout << "middle subspan values: ";
        std::ranges::for_each(middle, [](int v) {
            std::cout << v << ' ';
        });
        std::cout << "\n\n";


        /* =====================================================
           4. Modify through subspan using std::ranges::transform
           ===================================================== */

        std::ranges::transform(
                middle,
                middle.begin(),
                [](int x) { return x * 10; }
        );

        std::cout << "runtime_arr after transforming middle subspan: ";
        std::ranges::for_each(data, [](int v) {
            std::cout << v << ' ';
        });
        std::cout << "\n\n";


        /* =====================================================
           5. Build a filtered view from span
           ===================================================== */

        auto even_view = whole | std::views::filter([](int x) {
            return x % 2 == 0;
        });

        std::cout << "even elements through span-based filter view: ";
        for (int v: even_view)
            std::cout << v << ' ';
        std::cout << "\n\n";


        /* =====================================================
           6. Construct runtime_arr from an iterator range
           ===================================================== */

        std::vector<int> source{10, 20, 30, 40, 50};

        jh::runtime_arr<int> copied(source.begin(), source.end());

        std::cout << "copied runtime_arr values: ";
        std::ranges::for_each(copied, [](int v) {
            std::cout << v << ' ';
        });
        std::cout << "\n";

        std::cout << "\n===== end ranges interop demo =====\n";
    }

} // namespace example
/**
 * @page runtime_arr_allocator_interop Allocator Interoperability
 *
 * <h3>Overview</h3>
 *
 * <code>jh::runtime_arr&lt;T, Alloc&gt;</code> supports allocator-based
 * construction in a manner similar to standard containers.
 *
 * The allocator parameter is optional.
 * When omitted, <code>typed::monostate</code> is used internally,
 * and memory is allocated using:
 *
 * <ul>
 *   <li><code>new[]</code></li>
 *   <li><code>delete[]</code></li>
 * </ul>
 *
 * When a user allocator is supplied, <code>runtime_arr</code>
 * resolves how to use it at compile time.
 *
 * The resolution rule is:
 *
 * <ol>
 *   <li>If the allocator directly provides
 *       <code>allocate(n)</code> and
 *       <code>deallocate(ptr,n)</code>,
 *       it is used directly.</li>
 *
 *   <li>If the allocator follows the STL allocator model,
 *       <code>std::allocator_traits::rebind_alloc&lt;T&gt;</code>
 *       is used automatically.</li>
 * </ol>
 *
 * This allows seamless interoperability with
 * standard allocator types such as:
 *
 * <ul>
 *   <li><code>std::allocator</code></li>
 *   <li><code>std::pmr::polymorphic_allocator</code></li>
 * </ul>
 *
 * Unlike <code>std::vector</code>, the allocator is only used
 * during construction because <code>runtime_arr</code> never
 * performs reallocation or resizing.
 *
 * <h3>Example</h3>
 *
 * See:
 *
 * <ul>
 *   <li><code>example::example_runtime_arr_allocator_interop()</code></li>
 * </ul>
 */

#include <memory_resource>

namespace example {

    void example_runtime_arr_allocator_interop() {

        std::cout << "\n===== runtime_arr allocator interop =====\n\n";

        /* =====================================================
           1. std::allocator
           ===================================================== */

        {
            std::cout << "std::allocator example:\n";

            std::allocator<int> alloc{};

            jh::runtime_arr<int, std::allocator<int>>
                    arr(6, alloc);

            for (std::size_t i = 0; i < arr.size(); ++i)
                arr[i] = static_cast<int>(i * 3);

            for (auto v: arr)
                std::cout << v << " ";

            std::cout << "\n\n";
        }


        /* =====================================================
           2. pmr::polymorphic_allocator
           ===================================================== */

        {
            std::cout << "pmr::polymorphic_allocator example:\n";

            std::byte buffer[1024];

            std::pmr::monotonic_buffer_resource pool{
                    buffer, sizeof(buffer)};

            std::pmr::polymorphic_allocator<int> alloc{&pool};

            jh::runtime_arr<int,
                    std::pmr::polymorphic_allocator<int>>
                    arr(8, alloc);

            for (std::size_t i = 0; i < arr.size(); ++i)
                arr[i] = static_cast<int>(i);

            for (auto v: arr)
                std::cout << v << " ";

            std::cout << "\n\n";
        }


        /* =====================================================
           3. vector → runtime_arr with allocator
           ===================================================== */

        {
            std::cout << "vector → runtime_arr with allocator:\n";

            std::vector<int> src{10, 20, 30, 40};

            std::pmr::monotonic_buffer_resource pool{};

            std::pmr::polymorphic_allocator<int> alloc{&pool};

            jh::runtime_arr<int,
                    std::pmr::polymorphic_allocator<int>>
                    arr(std::move(src), alloc);

            for (auto v: arr)
                std::cout << v << " ";

            std::cout << "\n\n";
        }
        /* =====================================================
           4. iterator range + allocator construction
           ===================================================== */

        {
            std::cout << "iterator range + allocator:\n";

            std::vector<int> source{5, 10, 15, 20, 25};

            std::pmr::monotonic_buffer_resource pool{};

            std::pmr::polymorphic_allocator<int> alloc{&pool};

            jh::runtime_arr<
                    int,
                    std::pmr::polymorphic_allocator<int>
            > arr(source.begin(), source.end(), alloc);

            for (auto v: arr)
                std::cout << v << " ";

            std::cout << "\n\n";
        }

        std::cout << "===== end allocator interop =====\n";
    }

} // namespace example

/**
 * @page runtime_arr_bool_specialization runtime_arr<bool> Specialization
 *
 * <h3>Overview</h3>
 *
 * The type <code>jh::runtime_arr&lt;bool&gt;</code> is a specialized
 * container that stores boolean values in a bit-packed form.
 *
 * Instead of allocating one byte per element, the container
 * compresses elements into a sequence of machine words
 * (<code>uint64_t</code>).
 *
 * This reduces memory usage by a factor of eight compared to
 * a byte-based representation.
 *
 *
 * <h3>Key Characteristics</h3>
 *
 * The bit-packed specialization differs from the generic
 * <code>runtime_arr&lt;T&gt;</code> in several ways:
 *
 * <ul>
 *   <li>Elements are stored as packed bits.</li>
 *   <li>No <code>data()</code> function is provided.</li>
 *   <li>The container does not model a contiguous range.</li>
 *   <li>Iterators return proxy values rather than raw references.</li>
 * </ul>
 *
 * Access to individual elements is provided through:
 *
 * <ul>
 *   <li><code>set(index)</code></li>
 *   <li><code>unset(index)</code></li>
 *   <li><code>test(index)</code></li>
 *   <li><code>operator[]</code></li>
 * </ul>
 *
 * The underlying storage can also be inspected using:
 *
 * <ul>
 *   <li><code>raw_data()</code></li>
 *   <li><code>raw_word_count()</code></li>
 * </ul>
 *
 *
 * <h3>Flat Boolean Variant</h3>
 *
 * Some applications require a standard contiguous container
 * where each element occupies one byte.
 *
 * This behavior can be obtained using:
 *
 * @code
 * jh::runtime_arr<bool, jh::runtime_arr_helper::bool_flat_alloc>
 * @endcode
 *
 * In this configuration the container behaves like a normal
 * contiguous array and supports operations such as
 * <code>as_span()</code>.
 *
 *
 * <h3>Use Cases</h3>
 *
 * Bit-packed boolean arrays are commonly used in:
 *
 * <ul>
 *   <li>visited-node flags in graph algorithms</li>
 *   <li>occupancy grids</li>
 *   <li>filter masks</li>
 *   <li>feature flags</li>
 * </ul>
 *
 *
 * <h3>Example</h3>
 *
 * See:
 *
 * <ul>
 *   <li><code>example::example_runtime_arr_bool()</code></li>
 * </ul>
 */

namespace example {

    void example_runtime_arr_bool() {

        std::cout << "\n===== runtime_arr<bool> examples =====\n\n";

        /* =====================================================
           1. bit-packed runtime_arr<bool>  (default)
           ===================================================== */

        {
            std::cout << "[bit-packed bool array]\n";

            jh::runtime_arr<bool> bits(16);

            // --- set operations ---
            bits.set(1);
            bits.set(3);
            bits.set(5, true);

            // --- unset ---
            bits.unset(3);

            // --- operator[] proxy ---
            bits[7] = true;

            // --- at() with bounds check ---
            bits.at(9) = true;

            // --- read values ---
            std::cout << "values:\n";
            for (std::size_t i = 0; i < bits.size(); ++i)
                std::cout << bits.test(i) << " ";

            std::cout << "\n";

            // --- iterator traversal ---
            std::cout << "iterator traversal:\n";
            for (bool v: bits)
                std::cout << v << " ";

            std::cout << "\n";

            // --- raw storage inspection ---
            std::cout << "raw words: " << bits.raw_word_count() << "\n";

            auto *raw = bits.raw_data();
            for (std::size_t i = 0; i < bits.raw_word_count(); ++i)
                std::cout << "word[" << i << "] = " << raw[i] << "\n";

            // --- reset ---
            bits.reset_all();

            std::cout << "after reset_all():\n";
            for (bool v: bits)
                std::cout << v << " ";

            std::cout << "\n\n";
        }


        /* =====================================================
           2. flat bool array (no compression)
           ===================================================== */

        {
            std::cout << "[flat bool array]\n";

            using flat_bool_arr =
                    jh::runtime_arr<
                            bool,
                            jh::runtime_arr_helper::bool_flat_alloc
                    >;

            flat_bool_arr arr(10);

            arr[0] = true;
            arr[3] = true;
            arr[5] = true;

            // direct span access
            auto span = arr.as_span();

            std::cout << "values:\n";
            for (bool v: span)
                std::cout << v << " ";

            std::cout << "\n";

            // modify through span
            span[1] = true;

            std::cout << "after span write:\n";
            for (bool v: arr)
                std::cout << v << " ";
            std::cout << "\n";
            // --- reset ---
            arr.reset_all();

            std::cout << "after reset_all():\n";
            for (bool v: arr)
                std::cout << v << " ";

            std::cout << "\n\n";
        }

        std::cout << "===== end runtime_arr<bool> =====\n";
    }

} // namespace example

int main() {
    example::example_runtime_arr_basic_usage();
    example::example_runtime_arr_ranges_interop();
    example::example_runtime_arr_allocator_interop();
    example::example_runtime_arr_bool();
    return 0;
}
