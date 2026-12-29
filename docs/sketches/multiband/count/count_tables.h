// Copyright 2026 Timothy Place
//
// Written by tables_main.cpp: what the designers make of count_spec.h. Not edited.

#ifndef MB_COUNT_COUNT_TABLES_H
#define MB_COUNT_COUNT_TABLES_H

#include <array>
#include <cstddef>
#include <cstdint>

#include "catedyn_sketch/multiband_compressor.h"

namespace mb_count {

    template <typename S, std::size_t Bands>
    struct split_table {
        std::array<S, Bands - 1> g;
        catenae::svf_numbers     numbers;
    };

    template <typename S, std::size_t Bands, std::size_t Order>
    inline constexpr split_table<S, Bands> split = {};

    template <>
    inline constexpr split_table<float, 3> split<float, 3, 4> = {
        {{0x1.532628p-6f, 0x1.ae08a8p-3f}}, {0x1.2c37d4p+6f, 0x1.2ae9c6p+6f, 6276u, 811u, 0x1.9db838p-110f}};

    template <>
    inline constexpr split_table<float, 5> split<float, 5, 4> = {
        {{0x1.7d65d6p-7f, 0x1.2da4e2p-5f, 0x1.dee3dap-4f, 0x1.8ae0d6p-2f}},
        {0x1.5f58acp+7f, 0x1.5dc9b4p+7f, 11749u, 1910u, 0x1.f55b16p-109f}};

    template <>
    inline constexpr split_table<float, 3> split<float, 3, 8> = {
        {{0x1.532628p-6f, 0x1.ae08a8p-3f}}, {0x1.155d86p+7f, 0x1.1428e6p+7f, 12228u, 2139u, 0x1.5c459p-106f}};

    template <>
    inline constexpr split_table<double, 3> split<double, 3, 4> = {
        {{0x1.5326278e6de33p-6, 0x1.ae08a730d66a4p-3}}, {0x1.2c37d4p+6f, 0x1.2ae9c6p+6f, 48824u, 811u, 0x1p-149f}};

    /// By count_spec.h's kind of compressor: 0 the rows', 1 with no make-up, 2 a bypass.
    template <typename T, int Kind = 0>
    inline constexpr catedyn::compressor_numbers<T> band = {};

    template <>
    inline constexpr catedyn::compressor_numbers<float> band<float, 0> = {
        -0x1.26bb1cp+2f, 0x1.61ad54p-2f, 0x1.8p-1f,      0x1.15f2cep-1f, 0x1.61ad54p-1f,
        0x1.fddfp-1f,    0x1.107fa2p-8f, 0x1.ffe4b2p-1f, 0x1.b4dc74p-13f};

    template <>
    inline constexpr catedyn::compressor_numbers<float> band<float, 1> = {
        -0x1.26bb1cp+2f, 0x1.61ad54p-2f, 0x1.8p-1f,      0x1.15f2cep-1f, 0x0p+0f,
        0x1.fddfp-1f,    0x1.107fa2p-8f, 0x1.ffe4b2p-1f, 0x1.b4dc74p-13f};

    template <>
    inline constexpr catedyn::compressor_numbers<float> band<float, 2> = {
        -0x1.26bb1cp+2f, 0x1.61ad54p-2f, 0x0p+0f,        0x0p+0f,        0x0p+0f,
        0x1.fddfp-1f,    0x1.107fa2p-8f, 0x1.ffe4b2p-1f, 0x1.b4dc74p-13f};

    template <>
    inline constexpr catedyn::compressor_numbers<double> band<double, 0> = {
        -0x1.26bb1bbb55515p+2, 0x1.61ad547a6661ap-2, 0x1.8p-1,
        0x1.15f2ced384f29p-1,  0x1.61ad547a6661ap-1, 0x1.fddf00bbd0dacp-1,
        0x1.107fa21792a11p-8,  0x1.ffe4b238b1a37p-1, 0x1.b4dc74e5c964p-13};

    /// q31's and Q4.27's, one table.
    template <>
    inline constexpr catedyn::compressor_numbers<std::int32_t> band<std::int32_t> = {
        -111465410, 8359906, 805306368, 1077428293, 24, 16719812, 2138554415, 2147036302};

} // namespace mb_count

#endif // MB_COUNT_COUNT_TABLES_H
