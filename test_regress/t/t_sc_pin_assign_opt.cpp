// -*- mode: C++; c-file-style: "cc-mode" -*-
//
// This file ONLY is placed under the Creative Commons Public Domain.
// SPDX-FileCopyrightText: 2026 Andy Tomlin
// SPDX-License-Identifier: CC0-1.0

#include VM_PREFIX_INCLUDE

#include <systemc>

using namespace sc_core;
using namespace sc_dt;

namespace {

template <typename T>
class CountingSignal final : public sc_signal<T> {
public:
    mutable uint64_t read_count = 0;

    explicit CountingSignal(const char* name)
        : sc_signal<T>{name} {}

    const T& read() const override {
        ++read_count;
        return sc_signal<T>::read();
    }
};

}  // namespace

int sc_main(int, char**) {
    Verilated::debug(0);

    VM_PREFIX* const tb = new VM_PREFIX{"tb"};

    sc_signal<sc_bv<17>> i_17{"i_17"};
    sc_signal<sc_bv<17>> o_17{"o_17"};
    CountingSignal<sc_bv<33>> i_33{"i_33"};
    sc_signal<sc_bv<33>> o_33{"o_33"};
    CountingSignal<sc_bv<64>> i_64{"i_64"};
    sc_signal<sc_bv<64>> o_64{"o_64"};
    sc_signal<sc_bv<65>> i_65{"i_65"};
    sc_signal<sc_bv<65>> o_65{"o_65"};
    sc_signal<sc_bv<129>> i_129{"i_129"};
    sc_buffer<sc_bv<129>> o_129{"o_129"};
    CountingSignal<sc_bv<256>> i_256{"i_256"};
    sc_signal<sc_bv<256>> o_256{"o_256"};
    sc_signal<sc_biguint<256>> bu_sig{"bu_sig"};
    sc_signal<sc_bv<256>> sd_sig{"sd_sig"};

    tb->i_17(i_17);
    tb->o_17(o_17);
    tb->i_33(i_33);
    tb->o_33(o_33);
    tb->i_64(i_64);
    tb->o_64(o_64);
    tb->i_65(i_65);
    tb->o_65(o_65);
    tb->i_129(i_129);
    tb->o_129(o_129);
    tb->i_256(i_256);
    tb->o_256(o_256);

    bool pass = true;

    sc_start(1, SC_NS);

    // Verify single read() per VL_ASSIGN_QSW and VL_ASSIGN_WSW directly
    {
        QData qval = 0;
        const uint64_t r33_before = i_33.read_count;
        VL_ASSIGN_QSW(33, qval, i_33);
        if (i_33.read_count - r33_before != 1) {
            VL_PRINTF("%%Error: VL_ASSIGN_QSW called read() %llu times (expected 1)\n",
                      static_cast<unsigned long long>(i_33.read_count - r33_before));
            pass = false;
        }
        VlWide<8> wval;
        const uint64_t r256_before = i_256.read_count;
        VL_ASSIGN_WSW(256, wval, i_256);
        if (i_256.read_count - r256_before != 1) {
            VL_PRINTF("%%Error: VL_ASSIGN_WSW called read() %llu times (expected 1)\n",
                      static_cast<unsigned long long>(i_256.read_count - r256_before));
            pass = false;
        }
    }

    // Exercise odd widths, repeated writes, and non-zero -> zero transitions
    for (int step = 0; step < 6; ++step) {
        sc_bv<17> v17;
        sc_bv<33> v33;
        sc_bv<64> v64;
        sc_bv<65> v65;
        sc_bv<129> v129;
        sc_bv<256> v256;
        if (step == 0 || step == 3) {
            v17 = 0;
            v33 = 0;
            v64 = 0;
            v65 = 0;
            v129 = 0;
            v256 = 0;
        } else {
            v17 = 0x1a5a5U ^ step;
            v33 = (sc_bv<33>(1) << 32) | sc_bv<33>(0x12345678U + step);
            v64 = (sc_bv<64>(0xfedcba98U) << 32) | sc_bv<64>(0x76543210U + step);
            v65 = (sc_bv<65>(1) << 64) | sc_bv<65>(step * 3);
            v129 = (sc_bv<129>(1) << 128) | (sc_bv<129>(0xdeadbeefU) << 64) | sc_bv<129>(step);
            v256 = (sc_bv<256>(0x55aa1234U) << 224) | (sc_bv<256>(0x89abcdefU) << 96)
                   | sc_bv<256>(step);
        }
        i_17.write(v17);
        i_33.write(v33);
        i_64.write(v64);
        i_65.write(v65);
        i_129.write(v129);
        i_256.write(v256);

        sc_start(1, SC_NS);

        if (o_17.read() != v17 || o_33.read() != v33 || o_64.read() != v64
            || o_65.read() != v65 || o_129.read() != v129 || o_256.read() != v256) {
            VL_PRINTF("%%Error: Port mismatch at step %d\n", step);
            pass = false;
        }
    }

    // Verify VL_ASSIGN_SBW and VL_ASSIGN_WSB reuse across 0 -> 2 -> 0 -> 1 -> high-bit -> 0
    {
        VlWide<8> in_w;
        VlWide<8> out_w;
        const uint32_t patterns[6][8] = {
            {0, 0, 0, 0, 0, 0, 0, 0},
            {2, 0, 0, 0, 0, 0, 0, 0},
            {0, 0, 0, 0, 0, 0, 0, 0},
            {1, 0, 0, 0, 0, 0, 0, 0},
            {0, 0, 0, 0x80000000U, 0, 0, 0, 0x00000001U},
            {0, 0, 0, 0, 0, 0, 0, 0},
        };
        for (int p = 0; p < 6; ++p) {
            for (int w = 0; w < 8; ++w) in_w[w] = patterns[p][w];
            VL_ASSIGN_SBW(256, bu_sig, in_w);
            sc_start(1, SC_NS);
            const bool expect_zero = (p == 0 || p == 2 || p == 5);
            if (bu_sig.read().iszero() != expect_zero) {
                VL_PRINTF("%%Error: sc_biguint iszero() mismatch at pattern %d (got %d)\n", p,
                          static_cast<int>(bu_sig.read().iszero()));
                pass = false;
            }
            VL_ASSIGN_WSB(256, out_w, bu_sig);
            for (int w = 0; w < 8; ++w) {
                if (out_w[w] != in_w[w]) {
                    VL_PRINTF("%%Error: sc_biguint word %d mismatch at pattern %d\n", w, p);
                    pass = false;
                }
            }
        }
    }

    // Verify same-delta a -> b -> a write sequence on VL_ASSIGN_SWW
    {
        VlWide<8> val_a;
        VlWide<8> val_b;
        for (int w = 0; w < 8; ++w) {
            val_a[w] = 0x11111111U * (w + 1);
            val_b[w] = 0x22222222U * (w + 1);
        }
        VL_ASSIGN_SWW(256, sd_sig, val_a);
        sc_start(1, SC_NS);
        // Same delta: write b then back to a; final value after delta must be a.
        VL_ASSIGN_SWW(256, sd_sig, val_b);
        VL_ASSIGN_SWW(256, sd_sig, val_a);
        sc_start(1, SC_NS);
        VlWide<8> got;
        VL_ASSIGN_WSW(256, got, sd_sig);
        for (int w = 0; w < 8; ++w) {
            if (got[w] != val_a[w]) {
                VL_PRINTF("%%Error: Same-delta a->b->a word %d mismatch\n", w);
                pass = false;
            }
        }
    }

    tb->final();
    VL_DO_DANGLING(delete tb, tb);

    if (pass) {
        VL_PRINTF("*-* All Finished *-*\n");
    } else {
        vl_fatal(__FILE__, __LINE__, "top", "Unexpected results from test\n");
    }
    return 0;
}
