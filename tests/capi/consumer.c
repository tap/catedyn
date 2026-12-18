/* Copyright 2026 Timothy Place
 *
 * A C11 consumer of catedyn's C ABI: the header compiles as C, catenae's storage macro sizes static
 * storage under catedyn's prefix, and one entry runs. capi.AC11ConsumerRunsAnEntry passes when it
 * prints its line. */
#include <stdio.h>
#include <string.h>

#include "catedyn_c.h"

static CATENAE_C_STORAGE(catedyn_c_, bus_compressor, configuration, s_configuration);
static CATENAE_C_STORAGE(catedyn_c_, bus_compressor, state, s_state);
static CATENAE_C_STORAGE(catedyn_c_, bus_compressor, workspace, s_workspace);

int main(void) {
    catenae_c_layout layout;
    float            in[2 * 64];
    float            out[2 * 64];
    size_t           written = 0;
    int              ok      = 1;
    int              i       = 0;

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
    ok = ok && catedyn_c_functions() > catedyn_c_entries();
    printf("%s, %u entries, %u functions\n", catedyn_c_build(), (unsigned)catedyn_c_entries(),
           (unsigned)catedyn_c_functions());
    printf("CATEDYN_C_CONSUMER ok=%d\n", ok);
    return ok ? 0 : 1;
}
