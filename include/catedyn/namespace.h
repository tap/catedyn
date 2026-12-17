/// @file namespace.h
/// @brief How catedyn opens its namespace: `catedyn`, and inside it catenae's check level's.
//
// Copyright 2026 Timothy Place
//
// catedyn's names are in an inline namespace named for the check level catenae was built at
// (CATENAE_CHECKS_NAMESPACE, `boundary` or `audit`), as catenae's own are: an object of catedyn's
// built at one level then does not link into an image built at the other, even where a function
// takes and returns no type of catenae's. catenae's macros that open its namespace are catenae's;
// the level's word is anyone's.

#ifndef CATEDYN_NAMESPACE_H
#define CATEDYN_NAMESPACE_H

#include "catenae/chain.h"
#include "catenae/namespace.h"

/// @namespace catedyn
/// Everything catedyn declares.

/// Opens catedyn's namespace: `catedyn`, and inside it the inline namespace of the check level.
#define CATEDYN_BEGIN_NAMESPACE                                                                                        \
    namespace catedyn {                                                                                                \
        inline namespace CATENAE_CHECKS_NAMESPACE {

/// Closes what CATEDYN_BEGIN_NAMESPACE opened.
#define CATEDYN_END_NAMESPACE                                                                                          \
    }                                                                                                                  \
    }

namespace catedyn {

    // catenae's | is found by argument-dependent lookup only for a type with a catenae type among
    // its bases or arguments; with this, two of catedyn's stages join whatever their bases.
    using catenae::operator|;

} // namespace catedyn

#endif // CATEDYN_NAMESPACE_H
