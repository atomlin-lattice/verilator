// -*- mode: C++; c-file-style: "cc-mode" -*-
//
// DESCRIPTION: Verilator: SystemC test for wide pin read/write assignment helpers
//
// This file ONLY is placed under the Creative Commons Public Domain.
// SPDX-FileCopyrightText: 2026 Andy Tomlin
// SPDX-License-Identifier: CC0-1.0

#include "Vt_sc_pin_assign_opt.h"

#include <cinttypes>
#include <systemc>

using namespace sc_core;
using namespace sc_dt;

template <typename T>
class CountingSignal final : public sc_signal<T> {
public:
    mutable uint64_t m_readCount = 0;  // Number of read() invocations

    explicit CountingSignal(const char* name)
        : sc_signal<T>{name} {}

    const T& read() const override {
        ++m_readCount;
        return sc_signal<T>::read();
    }
};

// Custom sc_signal that triggers a nested same-width write before copying value.
class ReentrantBvSignal final : public sc_signal<sc_bv<256>> {
public:
    sc_signal<sc_bv<256>>* m_nestedp = nullptr;  // Target of nested write
    VlWide<8> m_nestedVal{};  // Value written by nested call
    bool m_throwOnWrite = false;  // Throw an exception to test lease unwind
    const sc_bv<256>* m_lastValp = nullptr;  // Address of last value passed to write()

    explicit ReentrantBvSignal(const char* name)
        : sc_signal<sc_bv<256>>{name} {}

    void write(const sc_bv<256>& value) override {
        m_lastValp = &value;
        if (m_throwOnWrite) {
            m_throwOnWrite = false;
            throw 42;
        }
        if (m_nestedp) {
            sc_signal<sc_bv<256>>* const targetp = m_nestedp;
            m_nestedp = nullptr;
            VL_ASSIGN_SWW(256, *targetp, m_nestedVal);
        }
        sc_signal<sc_bv<256>>::write(value);
    }
};

class ReentrantBigUintSignal final : public sc_signal<sc_biguint<256>> {
public:
    sc_signal<sc_biguint<256>>* m_nestedp = nullptr;  // Target of nested write
    VlWide<8> m_nestedVal{};  // Value written by nested call

    explicit ReentrantBigUintSignal(const char* name)
        : sc_signal<sc_biguint<256>>{name} {}

    void write(const sc_biguint<256>& value) override {
        if (m_nestedp) {
            sc_signal<sc_biguint<256>>* const targetp = m_nestedp;
            m_nestedp = nullptr;
            VL_ASSIGN_SBW(256, *targetp, m_nestedVal);
        }
        sc_signal<sc_biguint<256>>::write(value);
    }
};

// Temporary receiver returning a reference to its own member.
struct TempReader33 final {
    sc_bv<33> m_val;  // Stored value
    const sc_bv<33>& read() const { return m_val; }
};

static TempReader33 makeTempReader33(const sc_bv<33>& v) { return TempReader33{v}; }

// Custom receiver whose read() is non-const.
template <typename T>
struct NonConstReader final {
    T m_val;  // Stored value
    int m_reads = 0;  // Number of non-const read() calls
    const T& read() {
        ++m_reads;
        return m_val;
    }
};

struct BufObserver final : public sc_module {
    sc_in<sc_bv<129>> in{"in"};  // Observed sc_buffer port
    int m_events = 0;  // Count of value_changed events observed

    SC_CTOR(BufObserver) {
        SC_METHOD(onEvent);
        sensitive << in;
        dont_initialize();
    }
    void onEvent() { ++m_events; }
};

int sc_main(int argc, char* argv[]) {
    Verilated::debug(0);
    Verilated::commandArgs(argc, argv);

    CountingSignal<sc_bv<17>> i_17{"i_17"};
    sc_signal<sc_bv<17>> o_17{"o_17"};
    CountingSignal<sc_bv<33>> i_33{"i_33"};
    sc_signal<sc_bv<33>> o_33{"o_33"};
    CountingSignal<sc_bv<64>> i_64{"i_64"};
    sc_signal<sc_bv<64>> o_64{"o_64"};
    CountingSignal<sc_bv<65>> i_65{"i_65"};
    sc_signal<sc_bv<65>> o_65{"o_65"};
    CountingSignal<sc_bv<90>> i_90{"i_90"};
    sc_signal<sc_bv<90>> o_90{"o_90"};
    CountingSignal<sc_bv<129>> i_129{"i_129"};
    sc_buffer<sc_bv<129>> o_129{"o_129"};
    CountingSignal<sc_bv<256>> i_256{"i_256"};
    sc_signal<sc_bv<256>> o_256{"o_256"};

    CountingSignal<sc_biguint<65>> ibu_65{"ibu_65"};
    sc_signal<sc_biguint<65>> obu_65{"obu_65"};
    CountingSignal<sc_biguint<90>> ibu_90{"ibu_90"};
    sc_signal<sc_biguint<90>> obu_90{"obu_90"};
    CountingSignal<sc_biguint<129>> ibu_129{"ibu_129"};
    sc_signal<sc_biguint<129>> obu_129{"obu_129"};
    CountingSignal<sc_biguint<256>> ibu_256{"ibu_256"};
    sc_signal<sc_biguint<256>> obu_256{"obu_256"};

    sc_signal<sc_biguint<256>> bu_sig{"bu_sig"};
    sc_signal<sc_bv<256>> sd_sig{"sd_sig"};
    sc_buffer<sc_bv<129>> buf_sig{"buf_sig"};
    BufObserver buf_obs{"buf_obs"};
    buf_obs.in(buf_sig);

    ReentrantBvSignal reent_bv_outer{"reent_bv_outer"};
    ReentrantBvSignal reent_bv_mid{"reent_bv_mid"};
    sc_signal<sc_bv<256>> reent_bv_inner{"reent_bv_inner"};
    ReentrantBigUintSignal reent_bu_outer{"reent_bu_outer"};
    sc_signal<sc_biguint<256>> reent_bu_inner{"reent_bu_inner"};

    Vt_sc_pin_assign_opt* const tb = new Vt_sc_pin_assign_opt{"tb"};
    tb->i_17(i_17);
    tb->o_17(o_17);
    tb->i_33(i_33);
    tb->o_33(o_33);
    tb->i_64(i_64);
    tb->o_64(o_64);
    tb->i_65(i_65);
    tb->o_65(o_65);
    tb->i_90(i_90);
    tb->o_90(o_90);
    tb->i_129(i_129);
    tb->o_129(o_129);
    tb->i_256(i_256);
    tb->o_256(o_256);
    tb->ibu_65(ibu_65);
    tb->obu_65(obu_65);
    tb->ibu_90(ibu_90);
    tb->obu_90(obu_90);
    tb->ibu_129(ibu_129);
    tb->obu_129(obu_129);
    tb->ibu_256(ibu_256);
    tb->obu_256(obu_256);

    bool pass = true;

    // Initial settle
    sc_start(1, SC_NS);

    // Check that each single-input change reads wide ports once per eval,
    // not once per 32-bit word.
    i_256.m_readCount = 0;
    i_33.m_readCount = 0;
    ibu_256.m_readCount = 0;
    i_256.write(sc_bv<256>("0xdeadbeefcafebabe0123456789abcdef"
                           "fedcba9876543210a5a5a5a55a5a5a5a"));
    sc_start(1, SC_NS);
    if (i_256.m_readCount != 1) {
        VL_PRINTF("%%Error: Expected 1 read() on i_256, got %" PRIu64 "\n", i_256.m_readCount);
        pass = false;
    }
    if (i_33.m_readCount != 1) {
        VL_PRINTF("%%Error: Expected 1 read() on i_33, got %" PRIu64 "\n", i_33.m_readCount);
        pass = false;
    }
    if (ibu_256.m_readCount != 1) {
        VL_PRINTF("%%Error: Expected 1 read() on ibu_256, got %" PRIu64 "\n", ibu_256.m_readCount);
        pass = false;
    }

    // Exercise repeated updates across all widths including zero, all-ones,
    // and exact/partial 30-bit sc_biguint digit boundaries (65, 90, 129, 256).
    for (int step = 0; step < 8; ++step) {
        sc_bv<17> v17;
        sc_bv<33> v33;
        sc_bv<64> v64;
        sc_bv<65> v65;
        sc_bv<90> v90;
        sc_bv<129> v129;
        sc_bv<256> v256;
        sc_biguint<65> bu65 = 0;
        sc_biguint<90> bu90 = 0;
        sc_biguint<129> bu129 = 0;
        sc_biguint<256> bu256 = 0;
        if (step == 0) {
            v17 = 0;
            v33 = 0;
            v64 = 0;
            v65 = 0;
            v90 = 0;
            v129 = 0;
            v256 = 0;
        } else if (step == 1) {
            v17 = ~sc_bv<17>(0);
            v33 = ~sc_bv<33>(0);
            v64 = ~sc_bv<64>(0);
            v65 = ~sc_bv<65>(0);
            v90 = ~sc_bv<90>(0);
            v129 = ~sc_bv<129>(0);
            v256 = ~sc_bv<256>(0);
            bu65 = (sc_biguint<65>(1) << 64) | sc_biguint<65>(0xffffffffffffffffULL);
            bu90 = (sc_biguint<90>(0x3ffffffU) << 64) | sc_biguint<90>(0xffffffffffffffffULL);
            bu129 = (sc_biguint<129>(1) << 128) | (sc_biguint<129>(0xffffffffffffffffULL) << 64)
                    | sc_biguint<129>(0xffffffffffffffffULL);
            bu256 = (sc_biguint<256>(0xffffffffffffffffULL) << 192)
                    | (sc_biguint<256>(0xffffffffffffffffULL) << 128)
                    | (sc_biguint<256>(0xffffffffffffffffULL) << 64)
                    | sc_biguint<256>(0xffffffffffffffffULL);
        } else if (step == 2) {
            v17 = 2;
            v33 = 2;
            v64 = 2;
            v65 = 2;
            v90 = 2;
            v129 = 2;
            v256 = 2;
            bu65 = 2;
            bu90 = 2;
            bu129 = 2;
            bu256 = 2;
        } else {
            v17 = (step * 0x1357U) & 0x1ffffU;
            v33 = (sc_bv<33>(step & 1) << 32) | sc_bv<33>(0x12345678U ^ step);
            v64 = (sc_bv<64>(0xa5a50000U + step) << 32) | sc_bv<64>(0x0f0f0000U + step);
            v65 = (sc_bv<65>(step & 1) << 64) | sc_bv<65>(0x11223344U * step);
            v90 = (sc_bv<90>(0x01555555U + step) << 64) | (sc_bv<90>(0x2aaaaaaaU + step) << 32)
                  | sc_bv<90>(step * 17);
            v129 = (sc_bv<129>(step & 1) << 128) | (sc_bv<129>(0xdead0000U + step) << 64)
                   | sc_bv<129>(0xbeef0000U + step);
            v256 = (sc_bv<256>(0x55aa1234U) << 224) | (sc_bv<256>(0x89abcdefU) << 96)
                   | sc_bv<256>(step);
            bu65 = (sc_biguint<65>(step & 1) << 64) | (sc_biguint<65>(0x30000001U + step) << 30)
                   | sc_biguint<65>(step * 7);
            bu90 = (sc_biguint<90>(0x15555555U + step) << 60)
                   | (sc_biguint<90>(0x2aaaaaaaU + step) << 30) | sc_biguint<90>(step * 11);
            bu129 = (sc_biguint<129>(step & 1) << 128)
                    | (sc_biguint<129>(0x12345678U + step) << 60) | sc_biguint<129>(step * 13);
            bu256 = (sc_biguint<256>(0x55aa1234U) << 224) | (sc_biguint<256>(0x89abcdefU) << 90)
                    | sc_biguint<256>(step);
        }
        i_17.write(v17);
        i_33.write(v33);
        i_64.write(v64);
        i_65.write(v65);
        i_90.write(v90);
        i_129.write(v129);
        i_256.write(v256);
        ibu_65.write(bu65);
        ibu_90.write(bu90);
        ibu_129.write(bu129);
        ibu_256.write(bu256);

        sc_start(1, SC_NS);

        if (o_17.read() != v17 || o_33.read() != v33 || o_64.read() != v64
            || o_65.read() != v65 || o_90.read() != v90 || o_129.read() != v129
            || o_256.read() != v256 || obu_65.read() != bu65 || obu_90.read() != bu90
            || obu_129.read() != bu129 || obu_256.read() != bu256) {
            VL_PRINTF("%%Error: Port mismatch at step %d\n", step);
            pass = false;
        }
    }

    // Verify VL_ASSIGN_SBW and VL_ASSIGN_WSB reuse across 0 -> 2 -> 0 -> 1 -> high-bit -> 0
    // with independent sc_biguint expected values and pre-dirtied out_w.
    {
        VlWide<8> in_w{};
        VlWide<8> out_w{};
        const uint32_t patterns[6][8] = {
            {0, 0, 0, 0, 0, 0, 0, 0},
            {2, 0, 0, 0, 0, 0, 0, 0},
            {0, 0, 0, 0, 0, 0, 0, 0},
            {1, 0, 0, 0, 0, 0, 0, 0},
            {0, 0, 0, 0x80000000U, 0, 0, 0, 0x00000001U},
            {0, 0, 0, 0, 0, 0, 0, 0},
        };
        for (int p = 0; p < 6; ++p) {
            sc_biguint<256> expected = 0;
            for (int w = 0; w < 8; ++w) {
                in_w[w] = patterns[p][w];
                expected |= sc_biguint<256>(patterns[p][w]) << (w * 32);
            }
            VL_ASSIGN_SBW(256, bu_sig, in_w);
            sc_start(1, SC_NS);
            const bool expect_zero = (p == 0 || p == 2 || p == 5);
            if (bu_sig.read().iszero() != expect_zero || bu_sig.read() != expected) {
                VL_PRINTF("%%Error: sc_biguint value/iszero mismatch at pattern %d\n", p);
                pass = false;
            }
            // Pre-dirty out_w to prove VL_ASSIGN_WSB does not leak stale bits.
            for (int w = 0; w < 8; ++w) out_w[w] = 0xdeadbeefU;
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
        VlWide<8> val_a{};
        VlWide<8> val_b{};
        for (int w = 0; w < 8; ++w) {
            val_a[w] = 0x11111111U * (w + 1);
            val_b[w] = 0x22222222U * (w + 1);
        }
        VL_ASSIGN_SWW(256, sd_sig, val_a);
        sc_start(1, SC_NS);
        VL_ASSIGN_SWW(256, sd_sig, val_b);
        VL_ASSIGN_SWW(256, sd_sig, val_a);
        sc_start(1, SC_NS);
        VlWide<8> got{};
        VL_ASSIGN_WSW(256, got, sd_sig);
        for (int w = 0; w < 8; ++w) {
            if (got[w] != val_a[w]) {
                VL_PRINTF("%%Error: Same-delta a->b->a word %d mismatch\n", w);
                pass = false;
            }
        }
    }

    // Verify sc_buffer event firing on repeated writes of identical value
    {
        VlWide<5> val{};
        val[0] = 0x12345678U;
        val[1] = 0x9abcdef0U;
        val[2] = 0x0fedcba9U;
        val[3] = 0x87654321U;
        val[4] = 1U;
        buf_obs.m_events = 0;
        VL_ASSIGN_SWW(129, buf_sig, val);
        sc_start(1, SC_NS);
        VL_ASSIGN_SWW(129, buf_sig, val);
        sc_start(1, SC_NS);
        if (buf_obs.m_events != 2) {
            VL_PRINTF("%%Error: Expected 2 sc_buffer events, got %d\n", buf_obs.m_events);
            pass = false;
        }
    }

    // Verify multi-level same-thread reentrant nested writes (depth 2) and exception unwind
    {
        VlWide<8> outer_val{};
        VlWide<8> mid_val{};
        VlWide<8> inner_val{};
        for (int w = 0; w < 8; ++w) {
            outer_val[w] = 0xa0000000U + w;
            mid_val[w] = 0xb0000000U + w;
            inner_val[w] = 0xc0000000U + w;
        }
        reent_bv_mid.m_nestedVal = inner_val;
        reent_bv_mid.m_nestedp = &reent_bv_inner;
        reent_bv_outer.m_nestedVal = mid_val;
        reent_bv_outer.m_nestedp = &reent_bv_mid;
        VL_ASSIGN_SWW(256, reent_bv_outer, outer_val);

        reent_bu_outer.m_nestedVal = inner_val;
        reent_bu_outer.m_nestedp = &reent_bu_inner;
        VL_ASSIGN_SBW(256, reent_bu_outer, outer_val);

        sc_start(1, SC_NS);

        VlWide<8> got_bv_outer{};
        VlWide<8> got_bv_mid{};
        VlWide<8> got_bv_inner{};
        VlWide<8> got_bu_outer{};
        VlWide<8> got_bu_inner{};
        VL_ASSIGN_WSW(256, got_bv_outer, reent_bv_outer);
        VL_ASSIGN_WSW(256, got_bv_mid, reent_bv_mid);
        VL_ASSIGN_WSW(256, got_bv_inner, reent_bv_inner);
        VL_ASSIGN_WSB(256, got_bu_outer, reent_bu_outer);
        VL_ASSIGN_WSB(256, got_bu_inner, reent_bu_inner);
        for (int w = 0; w < 8; ++w) {
            if (got_bv_outer[w] != outer_val[w] || got_bv_mid[w] != mid_val[w]
                || got_bv_inner[w] != inner_val[w] || got_bu_outer[w] != outer_val[w]
                || got_bu_inner[w] != inner_val[w]) {
                VL_PRINTF("%%Error: Reentrant write corruption at word %d\n", w);
                pass = false;
            }
        }

        // Verify exception unwinding releases the TLS scratch lease cleanly
        const sc_bv<256>* const tls_slotp = reent_bv_outer.m_lastValp;
        bool caught = false;
        reent_bv_outer.m_throwOnWrite = true;
        try {
            VL_ASSIGN_SWW(256, reent_bv_outer, mid_val);
        } catch (int code) { caught = (code == 42); }
        if (!caught) {
            VL_PRINTF("%%Error: Expected exception from reentrant write\n");
            pass = false;
        }
        // Subsequent write should reuse the exact same TLS slot
        VL_ASSIGN_SWW(256, reent_bv_outer, inner_val);
        if (reent_bv_outer.m_lastValp != tls_slotp) {
            VL_PRINTF("%%Error: Expected TLS scratch slot reuse after exception unwind\n");
            pass = false;
        }
        sc_start(1, SC_NS);
        VL_ASSIGN_WSW(256, got_bv_outer, reent_bv_outer);
        for (int w = 0; w < 8; ++w) {
            if (got_bv_outer[w] != inner_val[w]) {
                VL_PRINTF("%%Error: Post-exception write mismatch at word %d\n", w);
                pass = false;
            }
        }
    }

    // Verify macro hygiene (_bv), temporary receiver, raw EData* buffers,
    // non-const read(), and runtime widths for QSW/WSW.
    {
        const sc_bv<33> exp33 = (sc_bv<33>(1) << 32) | sc_bv<33>(0x13579bdfU);
        QData got_temp = 0;
        VL_ASSIGN_QSW(33, got_temp, makeTempReader33(exp33));
        if (got_temp != 0x113579bdfULL) {
            VL_PRINTF("%%Error: Temporary receiver QSW mismatch: %" PRIx64 "\n", got_temp);
            pass = false;
        }
        const auto& _bv = i_33;
        QData got_hygiene = 0;
        VL_ASSIGN_QSW(33, got_hygiene, _bv);
        if (got_hygiene != i_33.read().to_uint64()) {
            VL_PRINTF("%%Error: Macro hygiene QSW mismatch\n");
            pass = false;
        }

        // Raw EData* pointer buffers + runtime width on QSW/WSW
        EData raw_in[8] = {0x11223344U, 0x55667788U, 0x99aabbccU, 0xddeeff00U,
                           0x10203040U, 0x50607080U, 0x90a0b0c0U, 0xd0e0f001U};
        EData raw_out[8] = {};
        const EData* const raw_inp = raw_in;
        EData* const raw_outp = raw_out;
        VL_ASSIGN_SWW(256, sd_sig, raw_inp);
        sc_start(1, SC_NS);
        volatile int rt_bits_256 = 256;
        VL_ASSIGN_WSW(rt_bits_256, raw_outp, sd_sig);
        for (int w = 0; w < 8; ++w) {
            if (raw_out[w] != raw_in[w]) {
                VL_PRINTF("%%Error: Raw EData* WSW/SWW mismatch at word %d\n", w);
                pass = false;
            }
        }
        volatile int rt_bits_33 = 33;
        QData got_rt = 0;
        VL_ASSIGN_QSW(rt_bits_33, got_rt, i_33);
        if (got_rt != i_33.read().to_uint64()) {
            VL_PRINTF("%%Error: Runtime width QSW mismatch\n");
            pass = false;
        }

        // Non-const read() custom receivers on QSW, WSW, WSB
        NonConstReader<sc_bv<33>> nc33{exp33, 0};
        QData got_nc33 = 0;
        VL_ASSIGN_QSW(33, got_nc33, nc33);
        if (got_nc33 != 0x113579bdfULL || nc33.m_reads != 1) {
            VL_PRINTF("%%Error: Non-const read() QSW mismatch\n");
            pass = false;
        }
        NonConstReader<sc_bv<256>> nc256{sd_sig.read(), 0};
        VlWide<8> got_nc256{};
        VL_ASSIGN_WSW(256, got_nc256, nc256);
        if (got_nc256[0] != raw_in[0] || nc256.m_reads != 1) {
            VL_PRINTF("%%Error: Non-const read() WSW mismatch\n");
            pass = false;
        }
        NonConstReader<sc_biguint<256>> ncbu256{sc_biguint<256>(0x12345678ULL), 0};
        VlWide<8> got_ncbu256{};
        VL_ASSIGN_WSB(256, got_ncbu256, ncbu256);
        if (got_ncbu256[0] != 0x12345678U || ncbu256.m_reads != 1) {
            VL_PRINTF("%%Error: Non-const read() WSB mismatch\n");
            pass = false;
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
