// Copyright 2026 Timothy Place

/// @file sizes_main.cpp
/// @brief The bytes of a chain whose bands are chains, `compressor | gain`, beside those of the alias.
///
/// Throwaway (docs/sketches/multiband/count). A line a type: its configuration, state and workspace, on the
/// target it is run on. The alias's other shapes are the tests' (../tests/test_sizes.cpp).

#include <cstddef>
#include <cstdio>
#include <type_traits>
#include <utility>

#include "count_paths.h"
#include "count_spec.h"

namespace {

    using sketch::redesign;

    template <typename Chain>
    void row(const char* what, std::size_t bands, const char* form) {
        std::printf("SIZEOF %s %lu %s %lu/%lu/%lu\n", what, static_cast<unsigned long>(bands), form,
                    static_cast<unsigned long>(sizeof(Chain)),
                    static_cast<unsigned long>(sizeof(catenae::state_of<Chain>)),
                    static_cast<unsigned long>(sizeof(catenae::workspace_of<Chain>)));
    }

    template <redesign Form, std::size_t Bands>
    void both(const char* form) {
        row<catedyn_sketch::multiband_compressor<float, 2, Bands, 4, Form>>("alias", Bands, form);
        row<decltype(mb_count::leveled<float, 2, Form, mb_count::busy>(std::make_index_sequence<Bands>{}))>(
            "leveled", Bands, form);
    }

} // namespace


int main() {
    both<redesign::steps, 3>("steps");
    both<redesign::ramps, 3>("ramps");
    both<redesign::steps, 5>("steps");
    both<redesign::ramps, 5>("ramps");
    std::printf("SIZEOF_DONE\n");
    return 0;
}
