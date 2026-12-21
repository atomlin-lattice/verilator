// -*- mode: C++; c-file-style: "cc-mode" -*-
//
// DESCRIPTION: Verilator: SystemC test for wide pin read/write assignment helpers
//
// This file ONLY is placed under the Creative Commons Public Domain.
// SPDX-FileCopyrightText: 2026 Andy Tomlin
// SPDX-License-Identifier: CC0-1.0

#include VM_PREFIX_INCLUDE

#include <cinttypes>
#include <systemc>

using namespace sc_core;
using namespace sc_dt;

static bool s_pass = true;

template <typename T>
static void checkVal(const char* name, const T& got, const T& exp) {
    if (got != exp) {
        VL_PRINTF("%%Error: %s: got %s exp %s\n", name, got.to_string(SC_HEX).c_str(),
                  exp.to_string(SC_HEX).c_str());
        s_pass = false;
    }
}

template <std::size_t N_Words>
static void checkWords(const char* name, const VlWide<N_Words>& got, const VlWide<N_Words>& exp) {
    for (std::size_t i = 0; i < N_Words; ++i) {
        if (got[i] != exp[i]) {
            VL_PRINTF("%%Error: %s word %zu: got 0x%08" PRIx32 " exp 0x%08" PRIx32 "\n", name, i,
                      got[i], exp[i]);
            s_pass = false;
        }
    }
}

static void checkCount(const char* name, uint64_t got, uint64_t exp) {
    if (got != exp) {
        VL_PRINTF("%%Error: %s: got %" PRIu64 " exp %" PRIu64 "\n", name, got, exp);
        s_pass = false;
    }
}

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

// Signal whose write() first writes another signal through the same assign
class ReentrantBvSignal final : public sc_signal<sc_bv<256>> {
public:
    sc_signal<sc_bv<256>>* m_nestedp = nullptr;  // Target of nested write
    VlWide<8> m_nestedVal{};  // Value written by nested call

    explicit ReentrantBvSignal(const char* name)
        : sc_signal<sc_bv<256>>{name} {}

    void write(const sc_bv<256>& value) override {
        if (m_nestedp) {
            sc_signal<sc_bv<256>>* const targetp = m_nestedp;
            m_nestedp = nullptr;
            VL_ASSIGN_SWW(256, *targetp, m_nestedVal);
        }
        sc_signal<sc_bv<256>>::write(value);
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

// Writing words must give the expected value; reading back into a dirty
// destination must give the same words with unused top-word bits zero.
template <int N_Bits>
static void checkBvWords(const char* name, sc_signal<sc_bv<N_Bits>>& sig,
                         const VlWide<VL_WORDS_I(N_Bits)>& expWords, const sc_bv<N_Bits>& expVal) {
    VL_ASSIGN_SWW(N_Bits, sig, expWords);
    sc_start(1, SC_NS);
    checkVal(name, sig.read(), expVal);
    VlWide<VL_WORDS_I(N_Bits)> got;
    for (int i = 0; i < VL_WORDS_I(N_Bits); ++i) got[i] = 0xffffffffU;
    VL_ASSIGN_WSW(N_Bits, got, sig);
    checkWords(name, got, expWords);
}

template <int N_Bits>
static void checkBuWords(const char* name, sc_signal<sc_biguint<N_Bits>>& sig,
                         const VlWide<VL_WORDS_I(N_Bits)>& expWords,
                         const sc_biguint<N_Bits>& expVal) {
    VL_ASSIGN_SBW(N_Bits, sig, expWords);
    sc_start(1, SC_NS);
    checkVal(name, sig.read(), expVal);
    VlWide<VL_WORDS_I(N_Bits)> got;
    for (int i = 0; i < VL_WORDS_I(N_Bits); ++i) got[i] = 0xffffffffU;
    VL_ASSIGN_WSB(N_Bits, got, sig);
    checkWords(name, got, expWords);
}

int sc_main(int argc, char* argv[]) {
    Verilated::debug(0);
    Verilated::commandArgs(argc, argv);

    sc_signal<sc_bv<17>> i_17{"i_17"};
    sc_signal<sc_bv<17>> o_17{"o_17"};
    CountingSignal<sc_bv<33>> i_33{"i_33"};
    sc_signal<sc_bv<33>> o_33{"o_33"};
    sc_signal<sc_bv<64>> i_64{"i_64"};
    sc_signal<sc_bv<64>> o_64{"o_64"};
    sc_signal<sc_bv<65>> i_65{"i_65"};
    sc_signal<sc_bv<65>> o_65{"o_65"};
    sc_signal<sc_bv<90>> i_90{"i_90"};
    sc_signal<sc_bv<90>> o_90{"o_90"};
    sc_signal<sc_bv<129>> i_129{"i_129"};
    sc_signal<sc_bv<129>> o_129{"o_129"};
    CountingSignal<sc_bv<256>> i_256{"i_256"};
    sc_signal<sc_bv<256>> o_256{"o_256"};
    sc_signal<sc_biguint<65>> ibu_65{"ibu_65"};
    sc_signal<sc_biguint<65>> obu_65{"obu_65"};
    sc_signal<sc_biguint<90>> ibu_90{"ibu_90"};
    sc_signal<sc_biguint<90>> obu_90{"obu_90"};
    sc_signal<sc_biguint<129>> ibu_129{"ibu_129"};
    sc_signal<sc_biguint<129>> obu_129{"obu_129"};
    CountingSignal<sc_biguint<256>> ibu_256{"ibu_256"};
    sc_signal<sc_biguint<256>> obu_256{"obu_256"};

    // Channels driven directly by the assign macros (must exist before sc_start)
    sc_signal<sc_biguint<256>> bu_sig{"bu_sig"};
    sc_signal<sc_bv<65>> bv65_sig{"bv65_sig"};
    sc_signal<sc_bv<129>> bv129_sig{"bv129_sig"};
    sc_signal<sc_biguint<65>> bu65_sig{"bu65_sig"};
    sc_signal<sc_biguint<129>> bu129_sig{"bu129_sig"};
    sc_buffer<sc_bv<129>> buf_sig{"buf_sig"};
    BufObserver buf_obs{"buf_obs"};
    buf_obs.in(buf_sig);
    ReentrantBvSignal reent_outer{"reent_outer"};
    sc_signal<sc_bv<256>> reent_inner{"reent_inner"};

    VM_PREFIX* tb = new VM_PREFIX{"tb"};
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

    sc_start(1, SC_NS);

    // Test: a changed wide input is read once per eval
    {
        i_33.m_readCount = 0;
        i_256.m_readCount = 0;
        ibu_256.m_readCount = 0;
        i_33.write(sc_bv<33>("0x1deadbeef"));
        i_256.write(sc_bv<256>("0xdeadbeefcafebabe0123456789abcdef"
                               "fedcba9876543210a5a5a5a55a5a5a5a"));
        ibu_256.write(sc_biguint<256>("0xfedcba9876543210a5a5a5a55a5a5a5a"));
        sc_start(1, SC_NS);
        checkCount("i_33 reads", i_33.m_readCount, 1);
        checkCount("i_256 reads", i_256.m_readCount, 1);
        checkCount("ibu_256 reads", ibu_256.m_readCount, 1);
    }

    // Test: every output port follows its input for zero, all-ones and mixed values
    for (int step = 0; step < 8; ++step) {
        sc_bv<17> v17 = 0;
        sc_bv<33> v33 = 0;
        sc_bv<64> v64 = 0;
        sc_bv<65> v65 = 0;
        sc_bv<90> v90 = 0;
        sc_bv<129> v129 = 0;
        sc_bv<256> v256 = 0;
        sc_biguint<65> bu65 = 0;
        sc_biguint<90> bu90 = 0;
        sc_biguint<129> bu129 = 0;
        sc_biguint<256> bu256 = 0;
        if (step == 1) {
            v17 = ~sc_bv<17>(0);
            v33 = ~sc_bv<33>(0);
            v64 = ~sc_bv<64>(0);
            v65 = ~sc_bv<65>(0);
            v90 = ~sc_bv<90>(0);
            v129 = ~sc_bv<129>(0);
            v256 = ~sc_bv<256>(0);
            bu65 = (sc_biguint<65>(1) << 65) - 1;
            bu90 = (sc_biguint<90>(1) << 90) - 1;
            bu129 = (sc_biguint<129>(1) << 129) - 1;
            bu256 = (sc_biguint<256>(1) << 256) - 1;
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
        } else if (step > 2) {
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
        checkVal("o_17", o_17.read(), v17);
        checkVal("o_33", o_33.read(), v33);
        checkVal("o_64", o_64.read(), v64);
        checkVal("o_65", o_65.read(), v65);
        checkVal("o_90", o_90.read(), v90);
        checkVal("o_129", o_129.read(), v129);
        checkVal("o_256", o_256.read(), v256);
        checkVal("obu_65", obu_65.read(), bu65);
        checkVal("obu_90", obu_90.read(), bu90);
        checkVal("obu_129", obu_129.read(), bu129);
        checkVal("obu_256", obu_256.read(), bu256);
    }

    // Test: repeated sc_biguint writes 0 -> 2 -> 0 -> 1 -> high bits -> 0 keep
    // value and zero-ness, and read back exactly into a dirty destination
    {
        const uint32_t patterns[6][8] = {
            {0, 0, 0, 0, 0, 0, 0, 0},
            {2, 0, 0, 0, 0, 0, 0, 0},
            {0, 0, 0, 0, 0, 0, 0, 0},
            {1, 0, 0, 0, 0, 0, 0, 0},
            {0, 0, 0, 0x80000000U, 0, 0, 0, 0x80000001U},
            {0, 0, 0, 0, 0, 0, 0, 0},
        };
        for (int p = 0; p < 6; ++p) {
            VlWide<8> in_w;
            sc_biguint<256> expected = 0;
            for (int w = 0; w < 8; ++w) {
                in_w[w] = patterns[p][w];
                expected |= sc_biguint<256>(patterns[p][w]) << (w * 32);
            }
            checkBuWords("bu_sig", bu_sig, in_w, expected);
        }
    }

    // Test: 65- and 129-bit values with the top bit set
    {
        VlWide<3> w65;
        w65[0] = 0x89abcdefU;
        w65[1] = 0x01234567U;
        w65[2] = 1;
        VlWide<5> w129;
        w129[0] = 0x76543210U;
        w129[1] = 0xfedcba98U;
        w129[2] = 0x0f1e2d3cU;
        w129[3] = 0x4b5a6978U;
        w129[4] = 1;
        checkBvWords("bv65_sig", bv65_sig, w65, sc_bv<65>("0x10123456789abcdef"));
        checkBvWords("bv129_sig", bv129_sig, w129,
                     sc_bv<129>("0x14b5a69780f1e2d3cfedcba9876543210"));
        checkBuWords("bu65_sig", bu65_sig, w65, sc_biguint<65>("0x10123456789abcdef"));
        checkBuWords("bu129_sig", bu129_sig, w129,
                     sc_biguint<129>("0x14b5a69780f1e2d3cfedcba9876543210"));
    }

    // Test: every write to an sc_buffer notifies, even with an unchanged value
    {
        VlWide<5> val;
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
        checkCount("buf_sig events", buf_obs.m_events, 2);
    }

    // Test: a write() that itself assigns another signal leaves both values intact
    {
        VlWide<8> outer_val;
        VlWide<8> inner_val;
        for (int w = 0; w < 8; ++w) {
            outer_val[w] = 0xa0000000U + w;
            inner_val[w] = 0xc0000000U + w;
        }
        reent_outer.m_nestedVal = inner_val;
        reent_outer.m_nestedp = &reent_inner;
        VL_ASSIGN_SWW(256, reent_outer, outer_val);
        sc_start(1, SC_NS);
        VlWide<8> got;
        VL_ASSIGN_WSW(256, got, reent_outer);
        checkWords("reent_outer", got, outer_val);
        VL_ASSIGN_WSW(256, got, reent_inner);
        checkWords("reent_inner", got, inner_val);
    }

    tb->final();
    VL_DO_DANGLING(delete tb, tb);

    if (s_pass) {
        VL_PRINTF("*-* All Finished *-*\n");
    } else {
        vl_fatal(__FILE__, __LINE__, "top", "Unexpected results from test\n");
    }
    return 0;
}
