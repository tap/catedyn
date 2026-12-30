/* Copyright 2026 Timothy Place
 *
 * A C11 consumer of catedyn's C ABI: the header compiles as C, catenae's storage macro sizes static
 * storage under catedyn's prefix, an entry runs, and three bands made from numbers run and are read.
 * capi.AC11ConsumerRunsAnEntry passes when it prints its line. */
#include <stdio.h>
#include <string.h>

#include "catedyn_c.h"

static CATENAE_C_STORAGE(catedyn_c_, bus_compressor, configuration, s_configuration);
static CATENAE_C_STORAGE(catedyn_c_, bus_compressor, state, s_state);
static CATENAE_C_STORAGE(catedyn_c_, bus_compressor, workspace, s_workspace);

static CATENAE_C_STORAGE(catedyn_c_, multiband, configuration, s_bands);
static CATENAE_C_STORAGE(catedyn_c_, multiband, state, s_bands_state);
static CATENAE_C_STORAGE(catedyn_c_, multiband, workspace, s_bands_workspace);

/* Three bands at 160 Hz and 6 kHz, each 4:1 over -24 dB, over a level of a half: the lowest band holds it
 * and is the one that reduces. */
static int runs_three_bands(void) {
    catenae_c_layout layout;
    float            in[2 * 64];
    float            out[2 * 64];
    float            reduced[3] = {0.0f, 0.0f, 0.0f};
    size_t           written    = 0;
    int              ok         = 1;
    int              i          = 0;

    catedyn_c_multiband_layout(&layout);
    ok = ok && layout.configuration_size <= sizeof s_bands && layout.state_size <= sizeof s_bands_state
         && layout.workspace_size <= sizeof s_bands_workspace;
    ok = ok
         && catedyn_c_multiband_make(s_bands, layout.configuration_size, 160.0 / 48000.0, 6000.0 / 48000.0, 0.0, -24.0,
                                     4.0, 480.0, 4800.0, 0.0, -24.0, 4.0, 480.0, 4800.0, 0.0, -24.0, 4.0, 480.0, 4800.0,
                                     0.0)
                == CATENAE_C_OK;
    ok = ok
         && catedyn_c_multiband_init(s_bands, layout.configuration_size, s_bands_state, layout.state_size)
                == CATENAE_C_OK;
    for (i = 0; i < 2 * 64; ++i) {
        in[i] = 0.5f;
    }
    for (i = 0; i < 1000; ++i) { /* longer than the start is held for */
        ok = ok
             && catedyn_c_multiband_process(s_bands, layout.configuration_size, s_bands_state, layout.state_size,
                                            s_bands_workspace, layout.workspace_size, in, 2 * 64, out, 2 * 64, &written)
                    == CATENAE_C_OK;
    }
    ok = ok
         && catedyn_c_multiband_reductions(s_bands, layout.configuration_size, s_bands_state, layout.state_size,
                                           reduced, 3)
                == CATENAE_C_OK;
    printf("three bands reduce by %.2f, %.2f and %.2f dB\n", (double)reduced[0], (double)reduced[1],
           (double)reduced[2]);
    return ok && reduced[0] > 10.0f && reduced[1] < 1.0f && reduced[2] < 1.0f;
}

int main(void) {
    catenae_c_layout layout;
    float            in[2 * 64];
    float            out[2 * 64];
    size_t           written = 0;
    int              ok      = 1;
    int              i       = 0;

    /* A crossover runs on a thread that flushes subnormals or does not, as the build says it does: the audit
     * level checks it. */
    (void)catedyn_c_set_flush_to_zero(strstr(catedyn_c_build(), "ftz=1") != NULL ? 1 : 0);
    catedyn_c_bus_compressor_layout(&layout);
    ok = ok && layout.configuration_size <= sizeof s_configuration && layout.state_size <= sizeof s_state
         && layout.workspace_size <= sizeof s_workspace;
    ok = ok && catedyn_c_bus_compressor_configuration_copy(s_configuration, layout.configuration_size) == CATENAE_C_OK;
    ok = ok
         && catedyn_c_bus_compressor_init(s_configuration, layout.configuration_size, s_state, layout.state_size)
                == CATENAE_C_OK;
    for (i = 0; i < 2 * 64; ++i) {
        in[i] = 0.5f;
    }
    memset(out, 0, sizeof out);
    ok = ok
         && catedyn_c_bus_compressor_process(s_configuration, layout.configuration_size, s_state, layout.state_size,
                                             s_workspace, layout.workspace_size, in, 2 * 64, out, 2 * 64, &written)
                == CATENAE_C_OK;
    ok = ok && written == 2 * 64 && out[2 * 64 - 1] > 0.0f;
    ok = ok && runs_three_bands();
    ok = ok && catedyn_c_functions() > catedyn_c_entries();
    printf("%s, %u entries, %u functions\n", catedyn_c_build(), (unsigned)catedyn_c_entries(),
           (unsigned)catedyn_c_functions());
    printf("CATEDYN_C_CONSUMER ok=%d\n", ok);
    return ok ? 0 : 1;
}
