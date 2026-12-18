/* @file catedyn_c.h
 * @brief catedyn's C ABI: its manifest's entries as C functions under the prefix catedyn_c_, by
 * catenae's machinery (catenae's capi/catenae_c_entries.h), for its notebooks and any C caller.
 *
 * Copyright 2026 Timothy Place
 *
 * Its statuses and layouts are catenae's (catenae_c_abi.h), and so is what each kind of row
 * exports (catenae's capi/catenae_c.h); a caller sizes an entry's storage with
 * CATENAE_C_STORAGE(catedyn_c_, name, part, var).
 */
#ifndef CATEDYN_CAPI_CATEDYN_C_H
#define CATEDYN_CAPI_CATEDYN_C_H

#include "catedyn_manifest.h"
#include "catenae_c_abi.h"

#define CATENAE_C_PREFIX catedyn_c_
#define CATENAE_C_THIS_MANIFEST CATEDYN_C_MANIFEST
#include "catenae_c_entries.h"
#undef CATENAE_C_THIS_MANIFEST
#undef CATENAE_C_PREFIX

#endif // CATEDYN_CAPI_CATEDYN_C_H
