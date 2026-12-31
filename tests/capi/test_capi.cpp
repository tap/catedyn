/// @file test_capi.cpp
/// @brief catedyn's C ABI battery: its capacities, its counts and exports, its build, that an
/// entry is its chain bit for bit, the levelers, the ducking bus, the broadcast chain and the multiband
/// compressor, in q31 too, made from numbers, a key checked at the edge, and every entry run from the configuration it
/// ships. The machinery is catenae's, and its requirements are catenae's C ABI's, here over catedyn's manifest.
//
// Copyright 2026 Timothy Place

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <limits>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>

#include <gtest/gtest.h>

#include "broadcast.h"
#include "catedyn/agc.h"
#include "catedyn/broadcast.h"
#include "catedyn/compressor.h"
#include "catedyn/limiter.h"
#include "catedyn/multiband_compressor.h"
#include "catedyn_c.h"
#include "catenae/chain.h"
#include "catenae/config.h"
#include "catenae/convert.h"
#include "catenae/expected.h"
#include "catenae/sample_format.h"
#include "ducking.h"
#include "dynamics_tables.h"
#include "leveling.h"
#include "multiband.h"

namespace {

#define CATEDYN_C_TEST_STRINGIFY2(x) #x
#define CATEDYN_C_TEST_STRINGIFY(x) CATEDYN_C_TEST_STRINGIFY2(x)

    /// Storage of `size` bytes at `align`, or one byte past it.
    class storage {
      public:
        storage(std::size_t size, std::size_t align, bool misaligned = false)
        : m_bytes(size + align + 1) {
            auto at = reinterpret_cast<std::uintptr_t>(m_bytes.data());
            at      = (at + align - 1) / align * align + (misaligned ? 1u : 0u);
            m_at    = m_bytes.data() + (at - reinterpret_cast<std::uintptr_t>(m_bytes.data()));
        }

        void* get() noexcept {
            return m_at;
        }

      private:
        std::vector<unsigned char> m_bytes;
        unsigned char*             m_at = nullptr;
    };

    /// The thread flushing subnormals as the build states, and as it was again when the scope ends.
    struct flushing_as_built {
        int was = catedyn_c_set_flush_to_zero(CATENAE_FLUSH_TO_ZERO ? 1 : 0);

        flushing_as_built()                                    = default;
        flushing_as_built(const flushing_as_built&)            = delete;
        flushing_as_built& operator=(const flushing_as_built&) = delete;

        ~flushing_as_built() {
            static_cast<void>(catedyn_c_set_flush_to_zero(was));
        }
    };

    // @relation(CAT-CAPI-002, scope=function)
    TEST(capi, EveryEntryFitsItsManifestCapacities) {
        // The capacities are static_asserts where the definitions compile, on every leg that builds
        // them; here each is read back through its layout, and is whole 64-byte lines.
        catenae_c_layout l{};
#define CATEDYN_C_TEST_CHAIN(name, in_type, in_vpf, out_type, out_vpf, ccap, calign, scap, salign, wcap, walign,       \
                             share)                                                                                    \
    catedyn_c_##name##_layout(&l);                                                                                     \
    EXPECT_LE(l.configuration_size, std::size_t{ccap}) << #name;                                                       \
    EXPECT_LE(l.configuration_align, std::size_t{calign}) << #name;                                                    \
    EXPECT_LE(l.state_size, std::size_t{scap}) << #name;                                                               \
    EXPECT_LE(l.state_align, std::size_t{salign}) << #name;                                                            \
    EXPECT_LE(l.workspace_size, std::size_t{wcap}) << #name;                                                           \
    EXPECT_LE(l.workspace_align, std::size_t{walign}) << #name;                                                        \
    EXPECT_EQ(l.report_size, 0u) << #name;                                                                             \
    EXPECT_TRUE((ccap) % 64 == 0 && (scap) % 64 == 0 && (wcap) % 64 == 0) << #name;
#define CATEDYN_C_TEST_KEYED(name, in_type, in_vpf, out_type, out_vpf, ccap, calign, scap, salign, wcap, walign,       \
                             share, key_type, key_vpf, inputs, input_args)                                             \
    CATEDYN_C_TEST_CHAIN(name, in_type, in_vpf, out_type, out_vpf, ccap, calign, scap, salign, wcap, walign, share)
        CATEDYN_C_MANIFEST(CATEDYN_C_TEST_CHAIN, CATENAE_C_SKIP, CATENAE_C_SKIP, CATENAE_C_SKIP, CATENAE_C_SKIP,
                           CATENAE_C_SKIP, CATENAE_C_SKIP, CATEDYN_C_TEST_KEYED, CATENAE_C_SKIP, CATENAE_C_SKIP,
                           CATENAE_C_SKIP, CATENAE_C_SKIP)
#undef CATEDYN_C_TEST_KEYED
#undef CATEDYN_C_TEST_CHAIN
    }

    /// The manifest's names for every function it exports, and the library's five.
    std::vector<std::string> manifest_names() {
        std::vector<std::string> v = {"catedyn_c_build", "catedyn_c_entries", "catedyn_c_functions",
                                      "catedyn_c_manifest", "catedyn_c_set_flush_to_zero"};
#define CATEDYN_C_NAMES_CHAIN(name, ...)                                                                               \
    for (const char* f : {"_layout", "_configuration_copy", "_init", "_outputs_for", "_process"}) {                    \
        v.push_back(std::string("catedyn_c_" #name) + f);                                                              \
    }
#define CATEDYN_C_NAMES_MAKER(name, maker, params, args) v.push_back("catedyn_c_" #name "_" #maker);
#define CATEDYN_C_NAMES_READER(name, reader, value_type, count) v.push_back("catedyn_c_" #name "_" #reader);
        CATEDYN_C_MANIFEST(CATEDYN_C_NAMES_CHAIN, CATENAE_C_SKIP, CATEDYN_C_NAMES_MAKER, CATENAE_C_SKIP, CATENAE_C_SKIP,
                           CATEDYN_C_NAMES_READER, CATENAE_C_SKIP, CATEDYN_C_NAMES_CHAIN, CATENAE_C_SKIP,
                           CATENAE_C_SKIP, CATENAE_C_SKIP, CATENAE_C_SKIP)
#undef CATEDYN_C_NAMES_CHAIN
#undef CATEDYN_C_NAMES_MAKER
#undef CATEDYN_C_NAMES_READER
        std::sort(v.begin(), v.end());
        return v;
    }

    // @relation(CAT-CAPI-003, scope=function)
    TEST(capi, TheCountsAreTheManifests) {
        const std::vector<std::string> names = manifest_names();
        EXPECT_EQ(catedyn_c_functions(), names.size());
        EXPECT_TRUE(std::adjacent_find(names.begin(), names.end()) == names.end()) << "a name twice";
        std::istringstream lines(catedyn_c_manifest());
        std::string        line;
        std::size_t        entries = 0;
        std::size_t        rows    = 0;
        while (std::getline(lines, line)) {
            ++rows;
            entries += line.rfind("chain ", 0) == 0 || line.rfind("keyed ", 0) == 0 ? 1u : 0u;
        }
        EXPECT_EQ(catedyn_c_entries(), entries);
        EXPECT_GT(rows, entries);
    }

    // @relation(CAT-CAPI-003, scope=function)
    TEST(capi, TheExportListIsTheManifests) {
        // capi/exports.txt, the list capi.TheSharedTargetExportsTheManifest holds the library to.
        std::ifstream            file(CATEDYN_C_EXPORTS_FILE);
        std::vector<std::string> listed;
        std::string              line;
        while (std::getline(file, line)) {
            if (!line.empty() && line[0] != '#') {
                listed.push_back(line);
            }
        }
        ASSERT_FALSE(listed.empty()) << CATEDYN_C_EXPORTS_FILE;
        EXPECT_TRUE(std::is_sorted(listed.begin(), listed.end()));
        EXPECT_EQ(listed, manifest_names());
    }

    // @relation(CAT-CAPI-004, scope=function)
    TEST(capi, TheBuildNamesTheLibraryAndCatenaesVersionAndLevel) {
        const std::string build = catedyn_c_build();
        EXPECT_EQ(build.rfind("catedyn on catenae ", 0), 0u) << build;
        EXPECT_NE(build.find(CATEDYN_C_TEST_STRINGIFY(CATENAE_CONFIGURATION)), std::string::npos) << build;
        EXPECT_NE(build.find(CATENAE_FLUSH_TO_ZERO ? " ftz=1" : " ftz=0"), std::string::npos) << build;
    }

    // The bus compressor's entry is the example's compressor, bit for bit.
    //
    // @relation(CAT-CAPI-006, scope=function)
    TEST(capi, AnEntryIsItsChainBitForBit) {
        const flushing_as_built flushing;
        catenae_c_layout        l{};
        catedyn_c_bus_compressor_layout(&l);
        storage c(l.configuration_size, l.configuration_align);
        storage s(l.state_size, l.state_align);
        storage w(l.workspace_size, l.workspace_align);
        ASSERT_EQ(catedyn_c_bus_compressor_configuration_copy(c.get(), l.configuration_size), CATENAE_C_OK);
        ASSERT_EQ(catedyn_c_bus_compressor_init(c.get(), l.configuration_size, s.get(), l.state_size), CATENAE_C_OK);
        const auto chain = catenae::chain(catedyn::compressor<float, 2>{example::bus_design});
        auto       mem   = std::make_unique<catenae::memory_of<decltype(chain)>>();
        chain.reset(mem->state);
        std::uint32_t seed = 7;
        for (int call = 0; call < 40; ++call) {
            std::array<float, 2 * 64> in{};
            for (float& v : in) {
                seed = seed * 1664525u + 1013904223u;
                v    = static_cast<float>(seed >> 8) / 16777216.0f - 0.5f;
            }
            std::array<float, 2 * 64> via_c{};
            std::array<float, 2 * 64> direct{};
            std::size_t               written = 0;
            ASSERT_EQ(catedyn_c_bus_compressor_process(c.get(), l.configuration_size, s.get(), l.state_size, w.get(),
                                                       l.workspace_size, in.data(), in.size(), via_c.data(),
                                                       via_c.size(), &written),
                      CATENAE_C_OK);
            ASSERT_EQ(written, via_c.size());
            chain.process(*mem, in, direct);
            ASSERT_EQ(std::memcmp(via_c.data(), direct.data(), sizeof via_c), 0) << call;
        }
    }

    // @relation(CAT-CAPI-006, CAT-CAPI-007, scope=function)
    TEST(capi, ALevelerMadeFromNumbersIsItsStageAndReadsItsGain) {
        catenae_c_layout l{};
        catedyn_c_microphone_leveler_layout(&l);
        storage c(l.configuration_size, l.configuration_align);
        storage s(l.state_size, l.state_align);
        storage w(l.workspace_size, l.workspace_align);
        ASSERT_EQ(catedyn_c_microphone_leveler_configuration_copy(c.get(), l.configuration_size), CATENAE_C_OK);
        std::vector<unsigned char> before(l.configuration_size);
        std::memcpy(before.data(), c.get(), before.size());
        // A gain past its side, and a time that is no time, are refused and change nothing.
        EXPECT_EQ(catedyn_c_microphone_leveler_make(c.get(), l.configuration_size, -20.0, -1.0, -12.0, -50.0, 9600.0,
                                                    480.0, 12000.0, 150000.0),
                  CATENAE_C_INVALID_ARGUMENT);
        EXPECT_EQ(catedyn_c_microphone_leveler_make(c.get(), l.configuration_size, -20.0, 24.0, -12.0, -50.0,
                                                    std::nan(""), 480.0, 12000.0, 150000.0),
                  CATENAE_C_INVALID_ARGUMENT);
        EXPECT_EQ(std::memcmp(before.data(), c.get(), before.size()), 0);
        // With the gate at -100 dB, as the example's leveler without one; the chain is made from the same spec.
        const auto spec = example::microphone_spec.with_gate_db(-100.0);
        ASSERT_EQ(catedyn_c_microphone_leveler_make(c.get(), l.configuration_size, spec.target_db, spec.max_gain_db,
                                                    spec.min_gain_db, spec.gate_db, spec.integration_frames,
                                                    spec.gate_frames, spec.attack_frames, spec.release_frames),
                  CATENAE_C_OK);
        ASSERT_EQ(catedyn_c_microphone_leveler_init(c.get(), l.configuration_size, s.get(), l.state_size),
                  CATENAE_C_OK);
        const auto made = example::microphone_agc_t::from_spec(spec);
        ASSERT_TRUE(made);
        auto chain    = catenae::chain(*made);
        using chain_t = decltype(chain);
        auto mem      = std::make_unique<catenae::memory_of<chain_t>>();
        chain.reset(mem->state);
        std::uint32_t seed = 11;
        for (int call = 0; call < 200; ++call) {
            // Quiet for half the calls, then 30 dB louder: the gain rises, then falls.
            const float           scale = call < 100 ? 0.003f : 0.1f;
            std::array<float, 64> in{};
            for (float& v : in) {
                seed = seed * 1664525u + 1013904223u;
                v    = scale * (static_cast<float>(seed >> 8) / 16777216.0f - 0.5f);
            }
            std::array<float, 64> via_c{};
            std::array<float, 64> direct{};
            std::size_t           written = 0;
            ASSERT_EQ(catedyn_c_microphone_leveler_process(c.get(), l.configuration_size, s.get(), l.state_size,
                                                           w.get(), l.workspace_size, in.data(), in.size(),
                                                           via_c.data(), via_c.size(), &written),
                      CATENAE_C_OK);
            ASSERT_EQ(written, via_c.size());
            chain.process(*mem, in, direct);
            ASSERT_EQ(std::memcmp(via_c.data(), direct.data(), sizeof via_c), 0) << call;
            float gain = 0.0f;
            ASSERT_EQ(catedyn_c_microphone_leveler_gain(c.get(), l.configuration_size, s.get(), l.state_size, &gain, 1),
                      CATENAE_C_OK);
            const float applied = chain_t::stage_state<0>(mem->state).applied;
            ASSERT_EQ(std::memcmp(&gain, &applied, sizeof gain), 0) << call;
        }
    }

    // @relation(CAT-CAPI-006, CAT-CAPI-007, scope=function)
    TEST(capi, ALevelerInQ31MadeFromNumbersIsItsStageAndReadsItsGain) {
        catenae_c_layout l{};
        catedyn_c_microphone_leveler_q31_layout(&l);
        storage c(l.configuration_size, l.configuration_align);
        storage s(l.state_size, l.state_align);
        storage w(l.workspace_size, l.workspace_align);
        ASSERT_EQ(catedyn_c_microphone_leveler_q31_configuration_copy(c.get(), l.configuration_size), CATENAE_C_OK);
        std::vector<unsigned char> before(l.configuration_size);
        std::memcpy(before.data(), c.get(), before.size());
        // A most gain Q4.27 cannot apply, 24.1 dB, is out of range in fixed point and changes nothing.
        EXPECT_EQ(catedyn_c_microphone_leveler_q31_make(c.get(), l.configuration_size, -20.0, 24.1, -12.0, -50.0,
                                                        9600.0, 480.0, 12000.0, 150000.0),
                  CATENAE_C_OUT_OF_RANGE);
        EXPECT_EQ(std::memcmp(before.data(), c.get(), before.size()), 0);
        const auto spec = example::microphone_spec.with_gate_db(-100.0);
        ASSERT_EQ(catedyn_c_microphone_leveler_q31_make(c.get(), l.configuration_size, spec.target_db, spec.max_gain_db,
                                                        spec.min_gain_db, spec.gate_db, spec.integration_frames,
                                                        spec.gate_frames, spec.attack_frames, spec.release_frames),
                  CATENAE_C_OK);
        ASSERT_EQ(catedyn_c_microphone_leveler_q31_init(c.get(), l.configuration_size, s.get(), l.state_size),
                  CATENAE_C_OK);
        const auto made = catedyn::agc<catenae::q31, 1>::from_spec(spec);
        ASSERT_TRUE(made);
        auto chain    = catenae::chain(*made);
        using chain_t = decltype(chain);
        auto mem      = std::make_unique<catenae::memory_of<chain_t>>();
        chain.reset(mem->state);
        std::uint32_t seed = 11;
        for (int call = 0; call < 200; ++call) {
            // Quiet for half the calls, then 30 dB louder: the gain rises, then falls.
            const std::int32_t           divisor = call < 100 ? 1024 : 32;
            std::array<std::int32_t, 64> in{};
            for (std::int32_t& v : in) {
                seed = seed * 1664525u + 1013904223u;
                v    = static_cast<std::int32_t>(seed) / divisor;
            }
            std::array<std::int32_t, 64> via_c{};
            std::array<std::int32_t, 64> direct{};
            std::size_t                  written = 0;
            ASSERT_EQ(catedyn_c_microphone_leveler_q31_process(c.get(), l.configuration_size, s.get(), l.state_size,
                                                               w.get(), l.workspace_size, in.data(), in.size(),
                                                               via_c.data(), via_c.size(), &written),
                      CATENAE_C_OK);
            ASSERT_EQ(written, via_c.size());
            chain.process(*mem, in, direct);
            ASSERT_EQ(via_c, direct) << call;
            float gain = 0.0f;
            ASSERT_EQ(
                catedyn_c_microphone_leveler_q31_gain(c.get(), l.configuration_size, s.get(), l.state_size, &gain, 1),
                CATENAE_C_OK);
            // The gain applied, Q4.27's word, read as an amplitude.
            const auto applied =
                static_cast<float>(std::ldexp(static_cast<double>(chain_t::stage_state<0>(mem->state).applied), -27));
            ASSERT_EQ(std::memcmp(&gain, &applied, sizeof gain), 0) << call;
        }
    }

    /// The example's music bus, whose stage takes the voice as its key, its storage the layout's.
    struct ducking_memory {
        catenae_c_layout         l{};
        std::unique_ptr<storage> configuration;
        std::unique_ptr<storage> state;
        std::unique_ptr<storage> workspace;

        ducking_memory() {
            catedyn_c_ducking_layout(&l);
            configuration = std::make_unique<storage>(l.configuration_size, l.configuration_align);
            state         = std::make_unique<storage>(l.state_size, l.state_align);
            workspace     = std::make_unique<storage>(l.workspace_size, l.workspace_align);
        }

        catenae_c_status process(const float* in, std::size_t in_values, float* out, std::size_t out_values,
                                 std::size_t* written, const float* key, std::size_t key_values) {
            return catedyn_c_ducking_process(configuration->get(), l.configuration_size, state->get(), l.state_size,
                                             workspace->get(), l.workspace_size, in, in_values, out, out_values,
                                             written, key, key_values);
        }
    };

    // A key whose count is not the call's frames is CATENAE_C_KEY_LENGTH, and a null key with values
    // CATENAE_C_NULL, before the chain is called.
    //
    // @relation(CAT-CAPI-001, CAT-CAPI-005, scope=function)
    TEST(capi, AKeyThatIsNotTheCallsFramesIsAStatus) {
        const flushing_as_built flushing;
        EXPECT_EQ(catedyn_c_ducking_key_values_per_frame, 1);
        ducking_memory m;
        const auto&    l = m.l;
        ASSERT_EQ(catedyn_c_ducking_configuration_copy(m.configuration->get(), l.configuration_size), CATENAE_C_OK);
        ASSERT_EQ(catedyn_c_ducking_init(m.configuration->get(), l.configuration_size, m.state->get(), l.state_size),
                  CATENAE_C_OK);
        std::array<float, 2 * 64> in{};
        std::array<float, 2 * 64> out{};
        std::array<float, 128>    key{};
        std::size_t               written = 99;
        EXPECT_EQ(m.process(in.data(), in.size(), out.data(), out.size(), &written, key.data(), 63),
                  CATENAE_C_KEY_LENGTH);
        EXPECT_EQ(m.process(in.data(), in.size(), out.data(), out.size(), &written, key.data(), 128),
                  CATENAE_C_KEY_LENGTH); // the input's values, not the key's
        EXPECT_EQ(m.process(in.data(), in.size(), out.data(), out.size(), &written, nullptr, 64), CATENAE_C_NULL);
        EXPECT_EQ(written, 99u);
        EXPECT_EQ(m.process(in.data(), in.size(), out.data(), out.size(), &written, key.data(), 64), CATENAE_C_OK);
        EXPECT_EQ(written, out.size());
    }

    // The voice-over's keyed entry is its chain given the same key, bit for bit; and one made from
    // the example's spec is the example's.
    //
    // @relation(CAT-CAPI-006, scope=function)
    TEST(capi, AKeyedEntryMadeFromNumbersIsItsChain) {
        const flushing_as_built flushing;
        ducking_memory          shipped;
        ducking_memory          made;
        const auto&             l = shipped.l;
        ASSERT_EQ(catedyn_c_ducking_configuration_copy(shipped.configuration->get(), l.configuration_size),
                  CATENAE_C_OK);
        ASSERT_EQ(catedyn_c_ducking_make(made.configuration->get(), l.configuration_size, -40.0, 8.0, 6.0, 480.0,
                                         14400.0, 0.0),
                  CATENAE_C_OK);
        for (ducking_memory* m : {&shipped, &made}) {
            ASSERT_EQ(
                catedyn_c_ducking_init(m->configuration->get(), l.configuration_size, m->state->get(), l.state_size),
                CATENAE_C_OK);
        }
        const auto bus = example::music_bus;
        auto       mem = std::make_unique<catenae::memory_of<decltype(bus)>>();
        bus.reset(mem->state);
        std::uint32_t seed = 21;
        for (int call = 0; call < 64; ++call) {
            std::vector<float> in(2 * 64);
            std::vector<float> key(64);
            for (float& v : in) {
                seed = seed * 1664525u + 1013904223u;
                v    = static_cast<float>(seed >> 8) / 33554432.0f - 0.25f;
            }
            for (float& v : key) {
                seed = seed * 1664525u + 1013904223u;
                v    = (call / 16) % 2 == 0 ? static_cast<float>(seed >> 8) / 16777216.0f - 0.5f : 0.0f;
            }
            std::vector<float> want(in.size());
            ASSERT_EQ(bus.process(*mem, in, want, catenae::key<example::ducker_t>(key)), 64u);
            for (ducking_memory* m : {&shipped, &made}) {
                std::vector<float> got(in.size());
                std::size_t        written = 0;
                ASSERT_EQ(m->process(in.data(), in.size(), got.data(), got.size(), &written, key.data(), key.size()),
                          CATENAE_C_OK);
                ASSERT_EQ(written, got.size());
                ASSERT_EQ(std::memcmp(got.data(), want.data(), got.size() * sizeof(float)), 0) << call;
            }
        }
    }

    /// An entry's configuration and state, kept for its readers once it has run.
    struct held_entry {
        catenae_c_layout         l{};
        std::unique_ptr<storage> configuration;
        std::unique_ptr<storage> state;
    };

    /// An entry's input: noise at a quarter of full scale in its format.
    template <typename T>
    void fill(std::vector<T>& values, std::uint32_t& seed) {
        for (T& v : values) {
            seed                  = seed * 1664525u + 1013904223u;
            const std::uint32_t u = seed >> 8; // 24 bits
            if constexpr (std::is_floating_point<T>::value) {
                v = static_cast<T>(static_cast<double>(u) / 33554432.0 - 0.25);
            }
            else {
                v = static_cast<T>((static_cast<std::int64_t>(u) - 8388608) * 64);
            }
        }
    }

    template <typename T>
    bool all_finite(const T* values, std::size_t count) {
        return std::all_of(values, values + count, [](T v) { return std::isfinite(static_cast<double>(v)); });
    }

    template <typename T>
    bool none_nan(const T* values, std::size_t count) {
        return std::none_of(values, values + count, [](T v) { return std::isnan(static_cast<double>(v)); });
    }

    template <typename In, typename Out>
    struct chain_entry {
        void (*layout)(catenae_c_layout*);
        catenae_c_status (*copy)(void*, std::size_t);
        catenae_c_status (*init)(const void*, std::size_t, void*, std::size_t);
        catenae_c_status (*outputs_for)(const void*, std::size_t, const void*, std::size_t, std::size_t, std::size_t*);
        catenae_c_status (*process)(const void*, std::size_t, void*, std::size_t, void*, std::size_t, const In*,
                                    std::size_t, Out*, std::size_t, std::size_t*);
    };

    /// A chain entry from the configuration it ships, in sixteen calls of 64 frames.
    template <typename In, std::size_t InValues, typename Out, std::size_t OutValues>
    void run_chain(const char* name, const chain_entry<In, Out>& e, held_entry& held) {
        SCOPED_TRACE(name);
        e.layout(&held.l);
        const catenae_c_layout& l = held.l;
        held.configuration        = std::make_unique<storage>(l.configuration_size, l.configuration_align);
        held.state                = std::make_unique<storage>(l.state_size, l.state_align);
        storage workspace(l.workspace_size, l.workspace_align);
        void*   c = held.configuration->get();
        void*   s = held.state->get();
        ASSERT_EQ(e.copy(c, l.configuration_size), CATENAE_C_OK);
        ASSERT_EQ(e.init(c, l.configuration_size, s, l.state_size), CATENAE_C_OK);
        std::uint32_t   seed = 3;
        std::vector<In> in(64 * InValues);
        for (int call = 0; call < 16; ++call) {
            fill(in, seed);
            std::size_t frames = 0;
            ASSERT_EQ(e.outputs_for(c, l.configuration_size, s, l.state_size, 64, &frames), CATENAE_C_OK) << call;
            std::vector<Out> out(frames * OutValues);
            std::size_t      written = 0;
            ASSERT_EQ(e.process(c, l.configuration_size, s, l.state_size, workspace.get(), l.workspace_size, in.data(),
                                in.size(), out.data(), out.size(), &written),
                      CATENAE_C_OK)
                << call;
            ASSERT_EQ(written, out.size()) << call;
            ASSERT_TRUE(all_finite(out.data(), out.size())) << call;
        }
    }

    /// A keyed entry's process as a chain entry's: its key filled for the call's frames times its
    /// values a frame, from a sequence of its own.
    template <std::size_t InValues, std::size_t KeyValues, typename Sig, Sig F>
    struct with_key;

    template <std::size_t InValues, std::size_t KeyValues, typename In, typename Out, typename K,
              catenae_c_status (*F)(const void*, std::size_t, void*, std::size_t, void*, std::size_t, const In*,
                                    std::size_t, Out*, std::size_t, std::size_t*, const K*, std::size_t)>
    struct with_key<InValues, KeyValues,
                    catenae_c_status (*)(const void*, std::size_t, void*, std::size_t, void*, std::size_t, const In*,
                                         std::size_t, Out*, std::size_t, std::size_t*, const K*, std::size_t),
                    F> {
        static catenae_c_status call(const void* c, std::size_t cs, void* s, std::size_t ss, void* w, std::size_t ws,
                                     const In* in, std::size_t in_values, Out* out, std::size_t out_values,
                                     std::size_t* written) {
            std::uint32_t  seed = 13;
            std::vector<K> key(in_values / InValues * KeyValues);
            fill(key, seed);
            return F(c, cs, s, ss, w, ws, in, in_values, out, out_values, written, key.data(), key.size());
        }
    };

    /// A programme for the broadcast chain: stereo, seeded, its level stepping between amplitudes of
    /// 0.03 and 0.9 every 4,800 frames so the leveler, the compressor and the limiter each act.
    void programme(std::vector<float>& x, std::uint32_t seed) {
        for (std::size_t i = 0; i < x.size(); ++i) {
            seed            = seed * 1664525u + 1013904223u;
            const float lvl = (i / 9600) % 2 == 0 ? 0.03f : 0.9f;
            x[i]            = lvl * (static_cast<float>(seed >> 8) / 8388608.0f - 1.0f);
        }
    }

    // The broadcast entries: the one shipped is the example's chain bit for bit, one made from a
    // spec's numbers the designer's chain from that spec bit for bit with its leveler's gain read; a
    // strength past firm and a rate below the presets' are statuses.
    // @relation(CAT-CAPI-006, CAT-CAPI-007, CDY-BROADCAST-007, scope=function)
    TEST(capi, ABroadcastChainMadeFromNumbersIsTheDesignersAndReadsItsGain) {
        const flushing_as_built flushing;
        catenae_c_layout        l{};
        catedyn_c_broadcast_layout(&l);
        storage c(l.configuration_size, l.configuration_align);
        storage s(l.state_size, l.state_align);
        storage w(l.workspace_size, l.workspace_align);
        EXPECT_EQ(catedyn_c_broadcast_make(c.get(), l.configuration_size, 48000.0, -23.0, -1.0, 4),
                  CATENAE_C_INVALID_ARGUMENT);
        EXPECT_EQ(catedyn_c_broadcast_make(c.get(), l.configuration_size, 1000.0, -23.0, -1.0, 2),
                  CATENAE_C_OUT_OF_RANGE);
        std::vector<float> x(2 * 48000);
        programme(x, 11u);
        for (int made = 0; made < 2; ++made) {
            catedyn::broadcast_chain<float, 2> chain = example::broadcast_programme;
            if (made == 1) {
                const auto spec = catedyn::broadcast_preset::ebu_r128(44100.0)
                                      .with_target_lufs(-16.0)
                                      .with_ceiling_dbtp(-2.0)
                                      .with_strength(catedyn::broadcast_strength::firm);
                ASSERT_EQ(catedyn_c_broadcast_make(c.get(), l.configuration_size, 44100.0, -16.0, -2.0, 3),
                          CATENAE_C_OK);
                const auto direct = catedyn::broadcast_designer<float, 2>::from_spec(spec);
                ASSERT_TRUE(direct.has_value());
                chain = *direct;
            }
            else {
                ASSERT_EQ(catedyn_c_broadcast_configuration_copy(c.get(), l.configuration_size), CATENAE_C_OK);
            }
            ASSERT_EQ(catedyn_c_broadcast_init(c.get(), l.configuration_size, s.get(), l.state_size), CATENAE_C_OK);
            auto mem = std::make_unique<catenae::memory_of<catedyn::broadcast_chain<float, 2>>>();
            chain.reset(mem->state);
            for (std::size_t at = 0; at < x.size(); at += 2 * 480) {
                std::array<float, 2 * 480> in{};
                std::array<float, 2 * 480> via_c{};
                std::array<float, 2 * 480> direct{};
                std::size_t                written = 0;
                std::copy(x.begin() + static_cast<std::ptrdiff_t>(at),
                          x.begin() + static_cast<std::ptrdiff_t>(at + in.size()), in.begin());
                ASSERT_EQ(catedyn_c_broadcast_process(c.get(), l.configuration_size, s.get(), l.state_size, w.get(),
                                                      l.workspace_size, in.data(), in.size(), via_c.data(),
                                                      via_c.size(), &written),
                          CATENAE_C_OK);
                ASSERT_EQ(written, via_c.size());
                chain.process(*mem, in, direct);
                ASSERT_EQ(std::memcmp(via_c.data(), direct.data(), sizeof via_c), 0) << made << " " << at;
            }
            float gain = 0.0f;
            ASSERT_EQ(catedyn_c_broadcast_gain(c.get(), l.configuration_size, s.get(), l.state_size, &gain, 1),
                      CATENAE_C_OK);
            using chain_t       = catedyn::broadcast_chain<float, 2>;
            const float applied = chain_t::stage_state<example::broadcast_t::leveler>(mem->state).applied;
            EXPECT_EQ(std::memcmp(&gain, &applied, sizeof gain), 0) << made;
        }
    }

    /// A sample of a programme as an entry's value: itself, or q31's word.
    template <typename V>
    V value_of(float x) noexcept {
        if constexpr (std::is_same<V, float>::value) {
            return x;
        }
        else {
            return catenae::convert<float, catenae::q31, 2>::value(x);
        }
    }

    /// An entry in stereo, in float or q31, made by `make`, or as it ships, and `chain`, side by side over a
    /// programme in calls of 480 frames: the same bits. `read` is given the entry's storages and the chain's
    /// state after the last call.
    template <typename V, typename Chain, typename Make, typename Read>
    void runs_as(const char* name, const chain_entry<V, V>& e, const Chain& chain, const Make& make, const Read& read) {
        SCOPED_TRACE(name);
        catenae_c_layout l{};
        e.layout(&l);
        storage c(l.configuration_size, l.configuration_align);
        storage s(l.state_size, l.state_align);
        storage w(l.workspace_size, l.workspace_align);
        ASSERT_EQ(make(c.get(), l.configuration_size), CATENAE_C_OK);
        ASSERT_EQ(e.init(c.get(), l.configuration_size, s.get(), l.state_size), CATENAE_C_OK);
        auto mem = std::make_unique<catenae::memory_of<Chain>>();
        chain.reset(mem->state);
        std::vector<float> x(2 * 28800);
        programme(x, 11u);
        for (std::size_t at = 0; at < x.size(); at += 2 * 480) {
            std::array<V, 2 * 480> in{};
            std::array<V, 2 * 480> via_c{};
            std::array<V, 2 * 480> direct{};
            std::size_t            written = 0;
            for (std::size_t i = 0; i < in.size(); ++i) {
                in[i] = value_of<V>(x[at + i]);
            }
            ASSERT_EQ(e.process(c.get(), l.configuration_size, s.get(), l.state_size, w.get(), l.workspace_size,
                                in.data(), in.size(), via_c.data(), via_c.size(), &written),
                      CATENAE_C_OK);
            ASSERT_EQ(written, via_c.size());
            chain.process(*mem, in, direct);
            ASSERT_EQ(std::memcmp(via_c.data(), direct.data(), sizeof via_c), 0) << at;
        }
        read(l, c, s, mem->state);
    }

#define CATEDYN_C_TEST_ENTRY(name) CATEDYN_C_TEST_ENTRY_OF(float, name)
#define CATEDYN_C_TEST_ENTRY_OF(type, name)                                                                            \
    chain_entry<type, type> {                                                                                          \
        catedyn_c_##name##_layout, catedyn_c_##name##_configuration_copy, catedyn_c_##name##_init,                     \
            catedyn_c_##name##_outputs_for, catedyn_c_##name##_process                                                 \
    }

    /// The reader of an entry whose state is not read.
    constexpr auto k_unread = [](const catenae_c_layout&, storage&, storage&, const auto&) {};

    // The multiband entries as they ship are the example's chains, bit for bit.
    // @relation(CAT-CAPI-006, scope=function)
    TEST(capi, TheMultibandEntriesAreTheExamplesChains) {
        const flushing_as_built flushing;
        const auto&             three = example::mix_multiband;
        const auto&             each  = catenae::stage<1>(three);
        const auto              half = [](const auto& stage) { return example::with_dry<float, 2>(stage, 0.5f, 0.5f); };
        runs_as("multiband_bus", CATEDYN_C_TEST_ENTRY(multiband_bus), example::multiband_bus,
                catedyn_c_multiband_bus_configuration_copy, k_unread);
        runs_as("multiband_bus_q31", CATEDYN_C_TEST_ENTRY_OF(std::int32_t, multiband_bus_q31),
                example::multiband_bus_q31, catedyn_c_multiband_bus_q31_configuration_copy, k_unread);
        runs_as("multiband", CATEDYN_C_TEST_ENTRY(multiband), three, catedyn_c_multiband_configuration_copy, k_unread);
        runs_as("multiband_beside", CATEDYN_C_TEST_ENTRY(multiband_beside),
                example::dry_beside<float, 2>(three, 0.5f, 0.5f), catedyn_c_multiband_beside_configuration_copy,
                k_unread);
        runs_as("multiband_inside", CATEDYN_C_TEST_ENTRY(multiband_inside),
                catenae::multiband_of(catenae::stage<0>(three), half(catenae::stage<0>(each)),
                                      half(catenae::stage<1>(each)), half(catenae::stage<2>(each))),
                catedyn_c_multiband_inside_configuration_copy, k_unread);
        runs_as("multiband_one", CATEDYN_C_TEST_ENTRY(multiband_one), catenae::chain(catenae::stage<1>(each)),
                catedyn_c_multiband_one_configuration_copy, k_unread);
        // Its crossovers at rest are the form's that steps, contraction off, as both images are built.
        runs_as("multiband_ramps", CATEDYN_C_TEST_ENTRY(multiband_ramps), three,
                catedyn_c_multiband_ramps_configuration_copy, k_unread);
    }

    // Made from numbers, each is the designers' chain from the spec of them, bit for bit, and the two that are read
    // give every band's reduction; numbers a designer refuses, and a dry level that is none, are statuses.
    // @relation(CAT-CAPI-006, CAT-CAPI-007, CDY-MULTIBAND-013, scope=function)
    TEST(capi, AMultibandMadeFromNumbersIsTheDesignersAndReadsEveryBand) {
        const flushing_as_built flushing;
        using designer        = example::multiband_designer_t;
        using types           = catedyn::multiband_compressor_types<float, 2, 3>;
        constexpr double low  = 200.0 / 48000.0;
        constexpr double top  = 5000.0 / 48000.0;
        const auto       spec = catedyn::multiband_compressor_spec<3>{}
                              .with_crossover({low, top})
                              .with_band({{-30.0, 2.0, 6.0, 960.0, 9600.0, 1.0},
                                          {-24.0, 4.0, 6.0, 480.0, 4800.0, 2.0},
                                          {-36.0, 3.0, 6.0, 240.0, 2400.0, 3.0}});
        const auto three = designer::from_spec(spec);
        ASSERT_TRUE(three.has_value());
        const auto reads = [](auto reader) {
            return [reader](const catenae_c_layout& l, storage& c, storage& s, const auto& state) {
                std::array<float, 3> every{};
                ASSERT_EQ(reader(c.get(), l.configuration_size, s.get(), l.state_size, every.data(), every.size()),
                          CATENAE_C_OK);
                EXPECT_EQ(every, catedyn::reductions(state));
                EXPECT_GT(every[1], 0.0f);
            };
        };
        runs_as(
            "multiband", CATEDYN_C_TEST_ENTRY(multiband), *three,
            [](void* c, std::size_t size) {
                return catedyn_c_multiband_make(c, size, low, top, 6.0, -30.0, 2.0, 960.0, 9600.0, 1.0, -24.0, 4.0,
                                                480.0, 4800.0, 2.0, -36.0, 3.0, 240.0, 2400.0, 3.0);
            },
            reads(catedyn_c_multiband_reductions));
        const auto ceiling = catedyn::limiter<float, 2, 48>::from_spec(catedyn::limiter_spec{}.with_threshold_db(-3.0));
        ASSERT_TRUE(ceiling.has_value());
        runs_as(
            "multiband_bus", CATEDYN_C_TEST_ENTRY(multiband_bus), *three | *ceiling,
            [](void* c, std::size_t size) {
                return catedyn_c_multiband_bus_make(c, size, low, top, 6.0, -30.0, 2.0, 960.0, 9600.0, 1.0, -24.0, 4.0,
                                                    480.0, 4800.0, 2.0, -36.0, 3.0, 240.0, 2400.0, 3.0, -3.0);
            },
            reads(catedyn_c_multiband_bus_reductions));

        // One compressor in every band, in the forms the notebook draws.
        const auto one   = catedyn::compressor_spec{}.with_threshold_db(-24.0);
        const auto alike = spec.with_band(one);
        const auto stage = types::compressor::from_spec(one);
        const auto split = types::crossover::from_spec(alike.crossovers_in<float>());
        const auto plain = designer::from_spec(alike);
        const auto ramps = example::moving_designer_t::from_spec(alike, 480);
        ASSERT_TRUE(stage.has_value() && split.has_value() && plain.has_value() && ramps.has_value());
        runs_as(
            "multiband_ramps", CATEDYN_C_TEST_ENTRY(multiband_ramps), *ramps,
            [](void* c, std::size_t size) {
                return catedyn_c_multiband_ramps_make(c, size, low, top, -24.0, 4.0, 480.0, 4800.0, 480u);
            },
            k_unread);
        runs_as(
            "multiband_beside", CATEDYN_C_TEST_ENTRY(multiband_beside),
            example::dry_beside<float, 2>(*plain, 0.25f, 0.75f),
            [](void* c, std::size_t size) {
                return catedyn_c_multiband_beside_make(c, size, low, top, -24.0, 4.0, 480.0, 4800.0, 0.25, 0.75);
            },
            k_unread);
        const auto band = example::with_dry<float, 2>(*stage, 0.25f, 0.75f);
        runs_as(
            "multiband_inside", CATEDYN_C_TEST_ENTRY(multiband_inside), catenae::multiband_of(*split, band, band, band),
            [](void* c, std::size_t size) {
                return catedyn_c_multiband_inside_make(c, size, low, top, -24.0, 4.0, 480.0, 4800.0, 0.25, 0.75);
            },
            k_unread);
        const auto lifted = types::compressor::from_spec(one.with_knee_db(6.0).with_makeup_db(2.0));
        ASSERT_TRUE(lifted.has_value());
        runs_as(
            "multiband_one", CATEDYN_C_TEST_ENTRY(multiband_one), catenae::chain(*lifted),
            [](void* c, std::size_t size) {
                return catedyn_c_multiband_one_make(c, size, -24.0, 4.0, 6.0, 480.0, 4800.0, 2.0);
            },
            k_unread);

        // What is refused is refused as the designer refuses it.
        catenae_c_layout l{};
        catedyn_c_multiband_inside_layout(&l);
        storage      c(l.configuration_size, l.configuration_align);
        const double nan     = std::nan("");
        const auto   as_said = [](catenae::status said) { return static_cast<catenae_c_status>(said); };
        EXPECT_EQ(catedyn_c_multiband_inside_make(c.get(), l.configuration_size, top, low, -24.0, 4.0, 480.0, 4800.0,
                                                  0.5, 0.5),
                  as_said(designer::from_spec(alike.with_crossover({top, low})).error()));
        EXPECT_EQ(catedyn_c_multiband_inside_make(c.get(), l.configuration_size, low, top, -24.0, 0.5, 480.0, 4800.0,
                                                  0.5, 0.5),
                  as_said(designer::from_spec(alike.with_band(one.with_ratio(0.5))).error()));
        for (const double dry : {nan, 1e300}) {
            EXPECT_EQ(catedyn_c_multiband_inside_make(c.get(), l.configuration_size, low, top, -24.0, 4.0, 480.0,
                                                      4800.0, dry, 0.5),
                      CATENAE_C_INVALID_ARGUMENT);
            EXPECT_EQ(catedyn_c_multiband_beside_make(c.get(), l.configuration_size, low, top, -24.0, 4.0, 480.0,
                                                      4800.0, 0.5, dry),
                      CATENAE_C_INVALID_ARGUMENT);
        }
        EXPECT_EQ(catedyn_c_multiband_ramps_make(c.get(), l.configuration_size, low, top, -24.0, 4.0, 480.0, 4800.0,
                                                 (1u << 24) + 1u),
                  as_said(example::moving_designer_t::from_spec(alike, (1u << 24) + 1u).error()));
    }

    // The bus in q31 made from numbers is the designers' bands and ceiling in Q4.27 between two converts, bit for
    // bit, and reads every band as they do; with its ceiling over full scale it is the bands in q31 alone, 48 frames
    // later, which end at full scale; and what Q4.27 cannot hold is a status that changes nothing.
    // @relation(CAT-CAPI-006, CAT-CAPI-007, CDY-MULTIBAND-031, CDY-MULTIBAND-033, scope=function)
    TEST(capi, AMultibandBusInQ31MadeFromNumbersIsItsPartsBetweenConverts) {
        const flushing_as_built flushing;
        using to_wide         = catenae::convert<catenae::q31, catenae::q4_27, 2>;
        using to_words        = catenae::convert<catenae::q4_27, catenae::q31, 2>;
        using wide_designer   = catedyn::multiband_compressor_designer<catenae::q4_27, 2, 3>;
        using ceiling         = catedyn::limiter<catenae::q4_27, 2, 48>;
        constexpr double low  = 200.0 / 48000.0;
        constexpr double top  = 5000.0 / 48000.0;
        const auto       spec = catedyn::multiband_compressor_spec<3>{}
                              .with_crossover({low, top})
                              .with_band({{-30.0, 2.0, 6.0, 960.0, 9600.0, 1.0},
                                          {-24.0, 4.0, 6.0, 480.0, 4800.0, 2.0},
                                          {-36.0, 3.0, 6.0, 240.0, 2400.0, 3.0}});
        const auto three = wide_designer::from_spec(spec);
        const auto held  = ceiling::from_spec(catedyn::limiter_spec{}.with_threshold_db(-3.0));
        ASSERT_TRUE(three.has_value() && held.has_value());
        runs_as(
            "multiband_bus_q31", CATEDYN_C_TEST_ENTRY_OF(std::int32_t, multiband_bus_q31),
            to_wide{} | *three | *held | to_words{},
            [](void* c, std::size_t size) {
                return catedyn_c_multiband_bus_q31_make(c, size, low, top, 6.0, -30.0, 2.0, 960.0, 9600.0, 1.0, -24.0,
                                                        4.0, 480.0, 4800.0, 2.0, -36.0, 3.0, 240.0, 2400.0, 3.0, -3.0);
            },
            [](const catenae_c_layout& l, storage& c, storage& s, const auto& state) {
                std::array<float, 3> every{};
                ASSERT_EQ(catedyn_c_multiband_bus_q31_reductions(c.get(), l.configuration_size, s.get(), l.state_size,
                                                                 every.data(), every.size()),
                          CATENAE_C_OK);
                EXPECT_EQ(every, catedyn::reductions(state));
                EXPECT_GT(every[1], 0.0f);
            });

        catenae_c_layout l{};
        catedyn_c_multiband_bus_q31_layout(&l);
        storage    c(l.configuration_size, l.configuration_align);
        storage    s(l.state_size, l.state_align);
        storage    w(l.workspace_size, l.workspace_align);
        const auto idle = [&](double makeup, double ceiling_db) {
            return catedyn_c_multiband_bus_q31_make(c.get(), l.configuration_size, low, top, 0.0, -30.0, 1.0, 480.0,
                                                    4800.0, 0.0, -30.0, 1.0, 480.0, 4800.0, 0.0, -30.0, 1.0, 480.0,
                                                    4800.0, makeup, ceiling_db);
        };
        ASSERT_EQ(idle(0.0, 12.0), CATENAE_C_OK);
        std::vector<unsigned char> before(l.configuration_size);
        std::memcpy(before.data(), c.get(), before.size());
        EXPECT_EQ(idle(24.09, 12.0), CATENAE_C_OUT_OF_RANGE);
        EXPECT_NE(idle(0.0, std::nan("")), CATENAE_C_OK);
        EXPECT_EQ(std::memcmp(before.data(), c.get(), before.size()), 0);

        const auto alone =
            example::multiband_designer_q31_t::from_spec(spec.with_band(catedyn::compressor_spec{}.with_ratio(1.0)));
        ASSERT_TRUE(alone.has_value());
        auto mem = std::make_unique<catenae::memory_of<catedyn::multiband_compressor<catenae::q31, 2, 3>>>();
        alone->reset(mem->state);
        ASSERT_EQ(catedyn_c_multiband_bus_q31_init(c.get(), l.configuration_size, s.get(), l.state_size), CATENAE_C_OK);
        constexpr std::size_t     frames = 9600;
        constexpr std::ptrdiff_t  ahead  = 48;
        std::vector<std::int32_t> square(2 * frames);
        std::vector<std::int32_t> via_c(2 * frames);
        std::vector<std::int32_t> direct(2 * frames);
        for (std::size_t i = 0; i < square.size(); ++i) {
            square[i] = value_of<std::int32_t>(i / 2 % 480 < 240 ? 0.9875f : -0.9875f);
        }
        std::size_t written = 0;
        ASSERT_EQ(catedyn_c_multiband_bus_q31_process(c.get(), l.configuration_size, s.get(), l.state_size, w.get(),
                                                      l.workspace_size, square.data(), square.size(), via_c.data(),
                                                      via_c.size(), &written),
                  CATENAE_C_OK);
        ASSERT_EQ(alone->process(*mem, square, direct), frames);
        EXPECT_TRUE(std::equal(via_c.begin() + 2 * ahead, via_c.end(), direct.begin()));
        EXPECT_GT(std::count(direct.begin(), direct.end(), std::numeric_limits<std::int32_t>::max()), 1000);
    }
#undef CATEDYN_C_TEST_ENTRY
#undef CATEDYN_C_TEST_ENTRY_OF

    // The ramping form made again under a running state goes to its new crossovers over the frames it was given: the
    // chain's own design of that length set between the same calls, bit for bit, at a length of 0, of 300 frames and
    // of 4,800.
    // @relation(CAT-CAPI-006, scope=function)
    TEST(capi, TheRampingMultibandGoesToItsCrossoversOverTheFramesItIsGiven) {
        const flushing_as_built flushing;
        using chain         = example::moving_types_t::chain;
        constexpr double at = 1.0 / 48000.0;
        const auto       spec =
            catedyn::multiband_compressor_spec<3>{}.with_band(catedyn::compressor_spec{}.with_threshold_db(-24.0));
        const auto       from = spec.with_crossover({200.0 * at, 5000.0 * at});
        const auto       to   = spec.with_crossover({800.0 * at, 9000.0 * at});
        catenae_c_layout l{};
        catedyn_c_multiband_ramps_layout(&l);
        std::vector<float> x(2 * 480 * 24);
        programme(x, 11u);
        std::vector<std::vector<float>> heard;
        for (const unsigned ramp : {0u, 300u, 4800u}) {
            SCOPED_TRACE(ramp);
            storage    c(l.configuration_size, l.configuration_align);
            storage    s(l.state_size, l.state_align);
            storage    w(l.workspace_size, l.workspace_align);
            const auto make = [&](double lower, double upper) {
                return catedyn_c_multiband_ramps_make(c.get(), l.configuration_size, lower, upper, -24.0, 4.0, 480.0,
                                                      4800.0, ramp);
            };
            ASSERT_EQ(make(200.0 * at, 5000.0 * at), CATENAE_C_OK);
            ASSERT_EQ(catedyn_c_multiband_ramps_init(c.get(), l.configuration_size, s.get(), l.state_size),
                      CATENAE_C_OK);
            auto       direct = example::moving_designer_t::from_spec(from, ramp);
            const auto goal   = example::crossovers_over(to, ramp);
            ASSERT_TRUE(direct.has_value() && goal.has_value());
            auto mem = std::make_unique<catenae::memory_of<chain>>();
            direct->reset(mem->state);
            std::vector<float> all;
            for (std::size_t i = 0; i < x.size(); i += 2 * 480) {
                if (i == x.size() / 2) {
                    ASSERT_EQ(make(800.0 * at, 9000.0 * at), CATENAE_C_OK);
                    catenae::apply_design<example::moving_types_t::crossover>(*direct, *goal);
                }
                std::array<float, 2 * 480> in{};
                std::array<float, 2 * 480> via_c{};
                std::array<float, 2 * 480> own{};
                std::size_t                written = 0;
                std::copy(x.begin() + static_cast<std::ptrdiff_t>(i),
                          x.begin() + static_cast<std::ptrdiff_t>(i + in.size()), in.begin());
                ASSERT_EQ(catedyn_c_multiband_ramps_process(c.get(), l.configuration_size, s.get(), l.state_size,
                                                            w.get(), l.workspace_size, in.data(), in.size(),
                                                            via_c.data(), via_c.size(), &written),
                          CATENAE_C_OK);
                direct->process(*mem, in, own);
                ASSERT_EQ(std::memcmp(via_c.data(), own.data(), sizeof via_c), 0) << i;
                all.insert(all.end(), via_c.begin(), via_c.end());
            }
            heard.push_back(all);
        }
        EXPECT_NE(heard[0], heard[1]) << "the length is heard";
        EXPECT_NE(heard[1], heard[2]);
    }

    // @relation(CAT-CAPI-006, scope=function)
    TEST(capi, EveryEntryRunsFromTheConfigurationItShips) {
        // Every row of the manifest: each chain in sixteen calls of 64 frames, each writing exactly
        // the values its outputs_for promised, a floating-point output finite; then each reader, none
        // of its values NaN. The notebooks run every entry too, on one host; this runs them wherever
        // the battery runs, the thread flushing subnormals as the build states.
        const flushing_as_built           flushing;
        std::map<std::string, held_entry> held;
#define CATEDYN_C_TEST_RUN_CHAIN(name, in_type, in_vpf, out_type, out_vpf, ccap, calign, scap, salign, wcap, walign,   \
                                 share)                                                                                \
    run_chain<in_type, in_vpf, out_type, out_vpf>(                                                                     \
        #name,                                                                                                         \
        chain_entry<in_type, out_type>{catedyn_c_##name##_layout, catedyn_c_##name##_configuration_copy,               \
                                       catedyn_c_##name##_init, catedyn_c_##name##_outputs_for,                        \
                                       catedyn_c_##name##_process},                                                    \
        held[#name]);
#define CATEDYN_C_TEST_RUN_KEYED(name, in_type, in_vpf, out_type, out_vpf, ccap, calign, scap, salign, wcap, walign,   \
                                 share, key_type, key_vpf, inputs, input_args)                                         \
    run_chain<in_type, in_vpf, out_type, out_vpf>(                                                                     \
        #name,                                                                                                         \
        chain_entry<in_type, out_type>{                                                                                \
            catedyn_c_##name##_layout, catedyn_c_##name##_configuration_copy, catedyn_c_##name##_init,                 \
            catedyn_c_##name##_outputs_for,                                                                            \
            with_key<in_vpf, key_vpf, decltype(&catedyn_c_##name##_process), &catedyn_c_##name##_process>::call},      \
        held[#name]);
#define CATEDYN_C_TEST_COUNT(...) ++rows;
#define CATEDYN_C_TEST_READ(name, reader, value_type, count)                                                           \
    {                                                                                                                  \
        const auto                    found = held.find(#name);                                                        \
        std::array<value_type, count> values{};                                                                        \
        if (found == held.end() || !found->second.configuration || !found->second.state) {                             \
            ADD_FAILURE() << #name "_" #reader " reads an entry that did not run";                                     \
        }                                                                                                              \
        else {                                                                                                         \
            const held_entry& e = found->second;                                                                       \
            EXPECT_EQ(catedyn_c_##name##_##reader(e.configuration->get(), e.l.configuration_size, e.state->get(),      \
                                                  e.l.state_size, values.data(), count),                               \
                      CATENAE_C_OK)                                                                                    \
                << #name "_" #reader;                                                                                  \
            EXPECT_TRUE(none_nan(values.data(), values.size())) << #name "_" #reader;                                  \
        }                                                                                                              \
    }
        CATEDYN_C_MANIFEST(CATEDYN_C_TEST_RUN_CHAIN, CATENAE_C_SKIP, CATENAE_C_SKIP, CATENAE_C_SKIP, CATENAE_C_SKIP,
                           CATENAE_C_SKIP, CATENAE_C_SKIP, CATEDYN_C_TEST_RUN_KEYED, CATENAE_C_SKIP, CATENAE_C_SKIP,
                           CATENAE_C_SKIP, CATENAE_C_SKIP)
        std::size_t rows = 0;
        CATEDYN_C_MANIFEST(CATEDYN_C_TEST_COUNT, CATENAE_C_SKIP, CATENAE_C_SKIP, CATENAE_C_SKIP, CATENAE_C_SKIP,
                           CATENAE_C_SKIP, CATENAE_C_SKIP, CATEDYN_C_TEST_COUNT, CATENAE_C_SKIP, CATENAE_C_SKIP,
                           CATENAE_C_SKIP, CATENAE_C_SKIP)
        EXPECT_EQ(held.size(), rows); // each entry's name its own
        CATEDYN_C_MANIFEST(CATENAE_C_SKIP, CATENAE_C_SKIP, CATENAE_C_SKIP, CATENAE_C_SKIP, CATENAE_C_SKIP,
                           CATEDYN_C_TEST_READ, CATENAE_C_SKIP, CATENAE_C_SKIP, CATENAE_C_SKIP, CATENAE_C_SKIP,
                           CATENAE_C_SKIP, CATENAE_C_SKIP)
#undef CATEDYN_C_TEST_RUN_CHAIN
#undef CATEDYN_C_TEST_RUN_KEYED
#undef CATEDYN_C_TEST_COUNT
#undef CATEDYN_C_TEST_READ
    }

} // namespace
