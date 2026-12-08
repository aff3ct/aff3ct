#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <sstream>
#include <streampu.hpp>
#include <string>
#include <type_traits>

#include "Module/Decoder/Conv/Viterbi/Decoder_Viterbi_SIHO_intra.hpp"

using namespace aff3ct;
using namespace aff3ct::module;

// ====================================================================================================================
// ============================================================================================================ helpers
// ====================================================================================================================

namespace
{
// ----------------------------------------------------------------------------------------- access to the path metrics
// the path metrics are either in an array of SIMD registers (expected to stay in the hardware registers) or in memory

template<typename RM>
inline mipp::Reg<RM>
ld(const mipp::Reg<RM>* regs, const int i)
{
    return regs[i];
}

template<typename RM>
inline mipp::Reg<RM>
ld(const RM* mem, const int i)
{
    return mipp::Reg<RM>(mem + i * mipp::N<RM>());
}

template<typename RM>
inline void
st(mipp::Reg<RM>* regs, const int i, const mipp::Reg<RM> r)
{
    regs[i] = r;
}

template<typename RM>
inline void
st(RM* mem, const int i, const mipp::Reg<RM> r)
{
    r.store(mem + i * mipp::N<RM>());
}

template<typename RM, int NB>
struct Path_metrics
{
    using P = mipp::Reg<RM>;
    mipp::Reg<RM> a[2 * NB], b[2 * NB];

    Path_metrics(RM* /*mem_a*/, RM* /*mem_b*/, const int /*n_regs*/, const RM init)
    {
        for (auto r = 0; r < 2 * NB; r++)
            a[r] = init;
    }
    inline P* cur() { return a; }
    inline P* nxt() { return b; }
    inline void swap()
    {
        for (auto r = 0; r < 2 * NB; r++)
            a[r] = b[r];
    }
    inline void save(RM* dst)
    {
        for (auto r = 0; r < 2 * NB; r++)
            a[r].store(dst + r * mipp::N<RM>());
    }
};

template<typename RM>
struct Path_metrics<RM, 0>
{
    using P = RM;
    RM *a, *b;
    const int n_regs;

    Path_metrics(RM* mem_a, RM* mem_b, const int n_regs, const RM init)
      : a(mem_a)
      , b(mem_b)
      , n_regs(n_regs)
    {
        std::fill(a, a + n_regs * mipp::N<RM>(), init);
    }
    inline P* cur() { return a; }
    inline P* nxt() { return b; }
    inline void swap() { std::swap(a, b); }
    inline void save(RM* dst)
    {
        if (a != dst) std::copy(a, a + n_regs * mipp::N<RM>(), dst);
    }
};

// --------------------------------------------------------------------------------------------------- renormalization
// subtracts the minimum of the path metrics to all the path metrics

template<typename RM, typename P>
inline void
renormalize(P* pm, const int n_regs, const int threshold, const std::true_type /*is_integral*/)
{
    auto r_min = ld(pm, 0);
    for (auto r = 1; r < n_regs; r++)
        r_min = mipp::min(r_min, ld(pm, r));

    // The metrics are stored with an offset: 'lowest' is the metric 0. The renormalization is skipped if at least one
    // metric is lower or equal to the threshold. This is the case most of the time: the conditional branch is well
    // predicted.
    const int delta = (int)mipp::hmin(r_min) - (int)std::numeric_limits<RM>::lowest();
    if (delta > threshold)
    {
        // 'delta' can be higher than the maximum of the 'RM' type: the subtraction is made in two times
        const mipp::Reg<RM> r_d1 = (RM)(delta / 2);
        const mipp::Reg<RM> r_d2 = (RM)(delta - delta / 2);
        for (auto r = 0; r < n_regs; r++)
            st(pm, r, (ld(pm, r) - r_d1) - r_d2);
    }
}

template<typename RM, typename P>
inline void
renormalize(P* pm, const int n_regs, const int /*threshold*/, const std::false_type /*is_integral*/)
{
    auto r_min = ld(pm, 0);
    for (auto r = 1; r < n_regs; r++)
        r_min = mipp::min(r_min, ld(pm, r));

    const mipp::Reg<RM> r_d = mipp::hmin(r_min);
    for (auto r = 0; r < n_regs; r++)
        st(pm, r, ld(pm, r) - r_d);
}

// --------------------------------------------------------------------------------------------------------- input LLR
// In floating-point the LLRs are saturated like in the 'Decoder_Viterbi_SIHO' class: the decoder supports the infinite
// LLRs. In fixed-point there is nothing to do: the LLRs are bounded (see the 'llr_bound' attribute).

template<typename T>
inline int
read_llr(const T l, const std::true_type /*is_integral*/)
{
    return (int)l;
}

template<typename T>
inline T
read_llr(const T l, const std::false_type /*is_integral*/)
{
    return std::max(std::min(l, (T)100), (T)-100);
}

// ------------------------------------------------------------------------------------------------------------- tools

template<typename RM>
constexpr RM
init_metric()
{
    return std::is_integral<RM>::value ? std::numeric_limits<RM>::lowest() : (RM)0;
}

template<typename RM>
constexpr int
get_renorm_period()
{
    return std::is_integral<RM>::value ? 16 : 64;
}

inline int
ilog2(const int v)
{
    auto l = 0;
    while ((1 << (l + 1)) <= v)
        l++;
    return l;
}

inline int
bit_reverse(const int v, const int n_bits)
{
    auto r = 0;
    for (auto i = 0; i < n_bits; i++)
        r |= ((v >> i) & 1) << (n_bits - 1 - i);
    return r;
}

int
check_and_get_n_ff(const std::vector<std::vector<int>>& trellis)
{
    if (trellis.size() < 10 || trellis[0].size() < 2)
    {
        std::stringstream message;
        message << "'trellis' is not valid ('trellis.size()' = " << trellis.size() << ").";
        throw spu::tools::invalid_argument(__FILE__, __LINE__, __func__, message.str());
    }

    const auto n_states = (int)trellis[0].size();
    const auto n_ff = ilog2(n_states);
    if ((1 << n_ff) != n_states)
    {
        std::stringstream message;
        message << "The number of states of the trellis has to be a power of 2 ('n_states' = " << n_states << ").";
        throw spu::tools::invalid_argument(__FILE__, __LINE__, __func__, message.str());
    }

    for (auto s = 0; s < n_states; s++)
        if (trellis[6][s] != (s >> 1) || trellis[8][s] != ((s >> 1) | (n_states >> 1)))
        {
            std::stringstream message;
            message << "The trellis has to be the one of a feedforward convolutional code: from the state 's', the "
                    << "next states have to be 's >> 1' and '(s >> 1) | (n_states >> 1)' ('s' = " << s
                    << ", 'trellis[6][s]' = " << trellis[6][s] << ", 'trellis[8][s]' = " << trellis[8][s] << ").";
            throw spu::tools::invalid_argument(__FILE__, __LINE__, __func__, message.str());
        }

    return n_ff;
}
}

// ====================================================================================================================
// ======================================================================================================== constructor
// ====================================================================================================================

template<typename B, typename R, typename RM>
Decoder_Viterbi_SIHO_intra<B, R, RM>::Decoder_Viterbi_SIHO_intra(const int K,
                                                                 const int N,
                                                                 const std::vector<std::vector<int>>& trellis,
                                                                 const bool is_closed)
  : Decoder_SIHO<B, R>(K, N)
  , n_ff(check_and_get_n_ff(trellis))
  , n_ff_ext(std::max(n_ff, ilog2(mipp::N<RM>())))
  , n_states_ext(1 << n_ff_ext)
  , n_regs(n_states_ext / mipp::N<RM>())
  , n_steps(is_closed ? K + n_ff : K)
  , n_out(N / n_steps)
  , is_closed(is_closed)
  , renorm_period(get_renorm_period<RM>())
  , renorm_threshold(0)
  , llr_bound(0)
  , symmetric(true)
  , relation(Rel::NONE)
  , bm_masks()
  , metrics(n_states_ext)
  , metrics_2(n_states_ext)
  , Y_scaled()
  , y_tmp()
  , decisions()
{
    const std::string name = "Decoder_Viterbi_SIHO_intra";
    this->set_name(name);
    for (auto& t : this->tasks)
        t->set_replicability(true);

    constexpr int n = mipp::N<RM>();

    if (n < 2)
    {
        std::stringstream message;
        message << "This decoder requires SIMD registers of at least 2 elements ('mipp::N<RM>()' = " << n << ").";
        throw spu::tools::runtime_error(__FILE__, __LINE__, __func__, message.str());
    }

#ifndef MIPP_BW
    if (std::is_integral<RM>::value)
    {
        std::stringstream message;
        message << "The fixed-point version of this decoder requires SIMD instructions on 16-bit integers.";
        throw spu::tools::runtime_error(__FILE__, __LINE__, __func__, message.str());
    }
#endif

    if (n_out < 1 || n_out > 16 || N != n_out * n_steps)
    {
        std::stringstream message;
        message << "'N' has to be a multiple of the number of trellis sections and the code rate has to be between "
                << "1 and 1/16 ('N' = " << N << ", 'K' = " << K << ", 'n_ff' = " << n_ff
                << ", 'is_closed' = " << is_closed << ").";
        throw spu::tools::invalid_argument(__FILE__, __LINE__, __func__, message.str());
    }

    const auto n_states = 1 << n_ff;
    for (auto s = 0; s < n_states; s++)
        if (trellis[7][s] < 0 || trellis[7][s] >= (1 << n_out) || trellis[9][s] < 0 || trellis[9][s] >= (1 << n_out))
        {
            std::stringstream message;
            message << "The outputs of the trellis have to be coded on 'n_out' bits ('n_out' = " << n_out
                    << ", 's' = " << s << ", 'trellis[7][s]' = " << trellis[7][s]
                    << ", 'trellis[9][s]' = " << trellis[9][s] << ").";
            throw spu::tools::invalid_argument(__FILE__, __LINE__, __func__, message.str());
        }

    this->y_tmp.resize(n_out);

    // ------------------------------------------------------------------------------------- bound on the input LLRs
    // The branch metric of a trellis section is in [0, delta] with 'delta = n_out * max(|LLR|)'. At any time (after
    // the 'n_ff_ext' first sections) the difference between two path metrics is lower or equal to
    // 'n_ff_ext * delta' because all the states are connected in 'n_ff_ext' sections. Every 'renorm_period' sections,
    // the smallest path metric is set to 0 if it is higher than 'renorm_threshold'. So the path metrics are in
    // [0, renorm_threshold + (n_ff_ext + renorm_period) * delta].
    if (std::is_integral<RM>::value)
    {
        // 'RMI' is 'RM' here: this block is only executed if 'RM' is an integer type
        using RMI = typename std::conditional<std::is_integral<RM>::value, RM, int16_t>::type;
        const auto range = (int)std::numeric_limits<RMI>::max() - (int)std::numeric_limits<RMI>::lowest();
        // 'n_ff_ext' depends on the size of the SIMD registers for the small codes: a fixed depth of at least 6 gives
        // the same bound (and so the same decoded bits) whatever the instruction set is
        const auto n_delta = (std::max(n_ff_ext, 6) + renorm_period) * n_out;
        this->llr_bound = std::min((range - range / 16) / n_delta, (int)std::numeric_limits<RMI>::max() / n_out);
        if (this->llr_bound < 1)
        {
            std::stringstream message;
            message << "The path metrics are coded on too few bits for this code ('n_ff' = " << n_ff
                    << ", 'n_out' = " << n_out << ", 'sizeof(RM)' = " << sizeof(RM) << ").";
            throw spu::tools::invalid_argument(__FILE__, __LINE__, __func__, message.str());
        }
        this->renorm_threshold = range - this->llr_bound * n_delta;
        this->Y_scaled.resize(N);
    }

    // --------------------------------------------------------------------------------------------- branch metrics
    // The states are relabeled (and the trellis is extended if there are less states than elements in a SIMD
    // register): the label 'v' of a state is the 'n_ff_ext' last input bits of the encoder, the most recent bit
    // being the LSB. From the state 'v' and with the input bit 'b', the next state is '((v << 1) | b) % n_states_ext'.
    // Thus the two predecessors of the states '2j' and '2j+1' are the states 'j' and 'j + n_states_ext / 2'.
    auto get_output = [&](const int v, const int b, const int p) -> bool
    {
        const auto s = bit_reverse(v & (n_states - 1), n_ff);
        return (trellis[b ? 9 : 7][s] >> (n_out - 1 - p)) & 1;
    };

    auto set_mask = [&](const int cls, const int reg, const int p, const int lane, const bool val)
    {
        const auto n_regs_per_cls = std::max(n_regs / 2, 1);
        auto ptr = &this->bm_masks[(size_t)(((cls * n_regs_per_cls + reg) * n_out + p) * n + lane)];
        std::memset((void*)ptr, val ? 0xFF : 0x00, sizeof(RM));
    };

    const auto half = n_states_ext / 2;
    if (n_regs == 1)
    {
        // single register kernel, two classes of branch metrics, indexed by the destination state:
        // 0: from the predecessor 'v >> 1', 1: from the predecessor '(v >> 1) + half'
        this->bm_masks.resize(2 * n_out * n);
        auto is_complement = true, is_equal = true;
        for (auto v = 0; v < n_states_ext; v++)
            for (auto p = 0; p < n_out; p++)
            {
                const auto o0 = get_output((v >> 1), v & 1, p);
                const auto o1 = get_output((v >> 1) + half, v & 1, p);
                set_mask(0, 0, p, v, o0);
                set_mask(1, 0, p, v, o1);
                is_complement &= (o0 != o1);
                is_equal &= (o0 == o1);
            }
        this->relation = is_complement ? Rel::COMPLEMENT : (is_equal ? Rel::EQUAL : Rel::NONE);
    }
    else
    {
        // split kernel, four classes of branch metrics, indexed by the butterfly 'j' (predecessors 'j' and
        // 'j + half', successors '2j' and '2j+1'):
        // 0: j -> 2j, 1: j + half -> 2j, 2: j -> 2j+1, 3: j + half -> 2j+1
        this->bm_masks.resize(4 * (n_regs / 2) * n_out * n);
        for (auto j = 0; j < half; j++)
            for (auto p = 0; p < n_out; p++)
            {
                const auto o00 = get_output(j, 0, p);
                const auto o10 = get_output(j + half, 0, p);
                const auto o01 = get_output(j, 1, p);
                const auto o11 = get_output(j + half, 1, p);
                set_mask(0, j / n, p, j % n, o00);
                set_mask(1, j / n, p, j % n, o10);
                set_mask(2, j / n, p, j % n, o01);
                set_mask(3, j / n, p, j % n, o11);
                this->symmetric &= (o10 != o00) && (o01 != o00) && (o11 == o00);
            }
    }

    // ------------------------------------------------------------------------------------------------- decisions
    // one element per state and per trellis section (all the bits of the element are set if the survivor comes from the
    // second predecessor)
    this->decisions.resize((size_t)n_states_ext * (size_t)n_steps);
}

template<typename B, typename R, typename RM>
Decoder_Viterbi_SIHO_intra<B, R, RM>*
Decoder_Viterbi_SIHO_intra<B, R, RM>::clone() const
{
    auto m = new Decoder_Viterbi_SIHO_intra(*this);
    m->deep_copy(*this);
    return m;
}

template<typename B, typename R, typename RM>
int
Decoder_Viterbi_SIHO_intra<B, R, RM>::get_llr_bound() const
{
    return this->llr_bound;
}

// ====================================================================================================================
// ======================================================================================================= forward pass
// ====================================================================================================================

/*
 * Add-compare-select of one trellis section when the path metrics are stored in at least two registers.
 * A butterfly connects the states 'j' and 'j + half' to the states '2j' and '2j+1': the first half of the registers
 * and the second half of the registers are combined and the results are interleaved.
 */
template<typename B, typename R, typename RM>
template<int NB, bool SYM, int NO, typename P>
void
Decoder_Viterbi_SIHO_intra<B, R, RM>::_acs_split(const P* in,
                                                 P* out,
                                                 const RM* y,
                                                 const mipp::Reg<RM>& r_c0,
                                                 const mipp::Reg<RM>& r_sum,
                                                 RM* dec,
                                                 const bool compare) const
{
    constexpr int n = mipp::N<RM>();
    const int nb = NB ? NB : this->n_regs / 2;
    const int no = NO ? NO : this->n_out;
    const RM* masks = this->bm_masks.data();

    for (auto i = 0; i < nb; i++)
    {
        const auto r_a = ld(in, i);
        const auto r_b = ld(in, i + nb);

        // branch metrics
        auto r_m00 = r_c0;
        for (auto p = 0; p < no; p++)
            r_m00 += mipp::Reg<RM>(y[p]) & mipp::Reg<RM>(masks + ((0 * nb + i) * no + p) * n);

        mipp::Reg<RM> r_m10, r_m01, r_m11;
        if (SYM)
        {
            r_m10 = r_sum - r_m00;
            r_m01 = r_m10;
            r_m11 = r_m00;
        }
        else
        {
            r_m10 = r_c0;
            r_m01 = r_c0;
            r_m11 = r_c0;
            for (auto p = 0; p < no; p++)
            {
                const mipp::Reg<RM> r_y = y[p];
                r_m10 += r_y & mipp::Reg<RM>(masks + ((1 * nb + i) * no + p) * n);
                r_m01 += r_y & mipp::Reg<RM>(masks + ((2 * nb + i) * no + p) * n);
                r_m11 += r_y & mipp::Reg<RM>(masks + ((3 * nb + i) * no + p) * n);
            }
        }

        auto r_s0 = r_a + r_m00; // j -> 2j
        auto r_s1 = r_a + r_m01; // j -> 2j+1
        if (compare)
        {
            const auto r_t0 = r_b + r_m10; // j + half -> 2j
            const auto r_t1 = r_b + r_m11; // j + half -> 2j+1

            // the decision of the state '2j+b' is stored at the index 'j + b * half' (see the traceback)
            (r_t0 < r_s0).template toReg<RM>().store(dec + i * n);
            (r_t1 < r_s1).template toReg<RM>().store(dec + (nb + i) * n);

            r_s0 = mipp::min(r_s0, r_t0);
            r_s1 = mipp::min(r_s1, r_t1);
        }

        const auto r_s = mipp::interleave(r_s0, r_s1);
        st(out, 2 * i + 0, r_s.val[0]);
        st(out, 2 * i + 1, r_s.val[1]);
    }
}

template<typename B, typename R, typename RM>
template<int NB, bool SYM, int NO, typename T>
void
Decoder_Viterbi_SIHO_intra<B, R, RM>::_forward_split(const T* Y_N)
{
    using ACC = typename std::conditional<std::is_integral<RM>::value, int, RM>::type;
    using P = typename Path_metrics<RM, NB>::P;

    const int no = NO ? NO : this->n_out;
    const int n_regs = NB ? 2 * NB : this->n_regs;
    const int n_nocmp = std::min(this->n_ff_ext, this->n_steps);
    const int n_steps = this->n_steps;
    const int renorm_period = this->renorm_period;
    const int renorm_threshold = this->renorm_threshold;
    const int dstep = this->n_states_ext;
    RM* dec = this->decisions.data();

    RM y_static[NO ? NO : 1];
    RM* y = NO ? y_static : this->y_tmp.data();

    Path_metrics<RM, NB> pm(this->metrics.data(), this->metrics_2.data(), n_regs, init_metric<RM>());

#define AFF3CT_VITERBI_STEP(compare)                                                                                   \
    {                                                                                                                  \
        ACC c0 = 0, sum = 0;                                                                                           \
        for (auto p = 0; p < no; p++)                                                                                  \
        {                                                                                                              \
            const ACC l = read_llr(Y_N[t * no + p], std::is_integral<RM>());                                           \
            y[p] = (RM)l;                                                                                              \
            const ACC mag = std::abs(l);                                                                               \
            c0 += (mag - l) / 2; /* = max(-l, 0), without conditional branch */                                        \
            sum += mag;                                                                                                \
        }                                                                                                              \
        const mipp::Reg<RM> r_c0 = (RM)c0;                                                                             \
        const mipp::Reg<RM> r_sum = (RM)sum;                                                                           \
        this->template _acs_split<NB, SYM, NO, P>(pm.cur(), pm.nxt(), y, r_c0, r_sum, dec + t * dstep, compare);       \
        pm.swap();                                                                                                     \
    }

    // during the first sections there is only one predecessor per state (the decoding starts from the state 0)
    auto t = 0;
    for (; t < n_nocmp; t++)
        AFF3CT_VITERBI_STEP(false)

    while (t < n_steps)
    {
        renormalize<RM, P>(pm.cur(), n_regs, renorm_threshold, std::is_integral<RM>());
        const auto t_stop = std::min(t + renorm_period, n_steps);
        for (; t < t_stop; t++)
            AFF3CT_VITERBI_STEP(true)
    }
#undef AFF3CT_VITERBI_STEP

    pm.save(this->metrics.data());
}

/*
 * Forward pass when all the path metrics are stored in a single register.
 * The predecessors of the state 'v' are 'v >> 1' and '(v >> 1) + half': the register is interleaved with itself.
 */
template<typename B, typename R, typename RM>
template<int REL, int NO, typename T>
void
Decoder_Viterbi_SIHO_intra<B, R, RM>::_forward_single(const T* Y_N)
{
    using ACC = typename std::conditional<std::is_integral<RM>::value, int, RM>::type;
    constexpr int n = mipp::N<RM>();

    const int no = NO ? NO : this->n_out;
    const int n_nocmp = std::min(this->n_ff_ext, this->n_steps);
    const int n_steps = this->n_steps;
    const int renorm_period = this->renorm_period;
    const int renorm_threshold = this->renorm_threshold;
    const RM* masks = this->bm_masks.data();
    RM* dec = this->decisions.data();

    mipp::Reg<RM> r_pm = init_metric<RM>();

#define AFF3CT_VITERBI_STEP(compare)                                                                                   \
    {                                                                                                                  \
        ACC c0 = 0, sum = 0;                                                                                           \
        auto r_m0 = mipp::Reg<RM>((RM)0);                                                                              \
        auto r_m1 = mipp::Reg<RM>((RM)0);                                                                              \
        for (auto p = 0; p < no; p++)                                                                                  \
        {                                                                                                              \
            const ACC l = read_llr(Y_N[t * no + p], std::is_integral<RM>());                                           \
            const ACC mag = std::abs(l);                                                                               \
            c0 += (mag - l) / 2; /* = max(-l, 0), without conditional branch */                                        \
            sum += mag;                                                                                                \
            const mipp::Reg<RM> r_y = (RM)l;                                                                           \
            r_m0 += r_y & mipp::Reg<RM>(masks + (0 * no + p) * n);                                                     \
            if (compare && REL == 0) r_m1 += r_y & mipp::Reg<RM>(masks + (1 * no + p) * n);                            \
        }                                                                                                              \
        const mipp::Reg<RM> r_c0 = (RM)c0;                                                                             \
        r_m0 += r_c0;                                                                                                  \
        const auto r_s = mipp::interleavelo(r_pm, r_pm) + r_m0;                                                        \
        if (compare)                                                                                                   \
        {                                                                                                              \
            if (REL == 0)                                                                                              \
                r_m1 += r_c0;                                                                                          \
            else if (REL == 1)                                                                                         \
                r_m1 = mipp::Reg<RM>((RM)sum) - r_m0;                                                                  \
            else                                                                                                       \
                r_m1 = r_m0;                                                                                           \
            const auto r_t = mipp::interleavehi(r_pm, r_pm) + r_m1;                                                    \
            (r_t < r_s).template toReg<RM>().store(dec + t * n);                                                       \
            r_pm = mipp::min(r_s, r_t);                                                                                \
        }                                                                                                              \
        else                                                                                                           \
            r_pm = r_s;                                                                                                \
    }

    // during the first sections there is only one predecessor per state (the decoding starts from the state 0)
    auto t = 0;
    for (; t < n_nocmp; t++)
        AFF3CT_VITERBI_STEP(false)

    while (t < n_steps)
    {
        renormalize<RM, mipp::Reg<RM>>(&r_pm, 1, renorm_threshold, std::is_integral<RM>());
        const auto t_stop = std::min(t + renorm_period, n_steps);
        for (; t < t_stop; t++)
            AFF3CT_VITERBI_STEP(true)
    }
#undef AFF3CT_VITERBI_STEP

    r_pm.store(this->metrics.data());
}

template<typename B, typename R, typename RM>
template<int NB, typename T>
void
Decoder_Viterbi_SIHO_intra<B, R, RM>::_forward_split_nb(const T* Y_N)
{
    if (this->symmetric)
    {
        if (this->n_out == 2)
            this->template _forward_split<NB, true, 2, T>(Y_N);
        else if (this->n_out == 3)
            this->template _forward_split<NB, true, 3, T>(Y_N);
        else
            this->template _forward_split<NB, true, 0, T>(Y_N);
    }
    else
    {
        if (this->n_out == 2)
            this->template _forward_split<NB, false, 2, T>(Y_N);
        else if (this->n_out == 3)
            this->template _forward_split<NB, false, 3, T>(Y_N);
        else
            this->template _forward_split<NB, false, 0, T>(Y_N);
    }
}

template<typename B, typename R, typename RM>
template<typename T>
void
Decoder_Viterbi_SIHO_intra<B, R, RM>::_forward(const T* Y_N)
{
    if (this->n_regs == 1)
    {
        const auto no = this->n_out;
        switch (this->relation)
        {
            case Rel::COMPLEMENT:
                if (no == 2)
                    this->template _forward_single<1, 2, T>(Y_N);
                else if (no == 3)
                    this->template _forward_single<1, 3, T>(Y_N);
                else
                    this->template _forward_single<1, 0, T>(Y_N);
                break;
            case Rel::EQUAL:
                if (no == 2)
                    this->template _forward_single<2, 2, T>(Y_N);
                else if (no == 3)
                    this->template _forward_single<2, 3, T>(Y_N);
                else
                    this->template _forward_single<2, 0, T>(Y_N);
                break;
            default:
                if (no == 2)
                    this->template _forward_single<0, 2, T>(Y_N);
                else if (no == 3)
                    this->template _forward_single<0, 3, T>(Y_N);
                else
                    this->template _forward_single<0, 0, T>(Y_N);
                break;
        }
    }
    else
    {
        // the path metrics stay in the hardware registers when the number of butterfly registers is small
        switch (this->n_regs / 2)
        {
            case 1:
                this->template _forward_split_nb<1, T>(Y_N);
                break;
            case 2:
                this->template _forward_split_nb<2, T>(Y_N);
                break;
            case 4:
                this->template _forward_split_nb<4, T>(Y_N);
                break;
            default:
                this->template _forward_split_nb<0, T>(Y_N);
                break;
        }
    }
}

// ====================================================================================================================
// ========================================================================================================== traceback
// ====================================================================================================================

template<typename B, typename R, typename RM>
int
Decoder_Viterbi_SIHO_intra<B, R, RM>::_select_final_state() const
{
    // the states that can be reached from the state 0 after 'n_steps' sections
    const auto n_reachable = 1 << std::min(this->n_steps, this->n_ff_ext);
    // if the trellis is closed, the 'n_ff' last input bits are 0
    const auto inc = this->is_closed ? (1 << this->n_ff) : 1;

    auto best = 0;
    for (auto v = inc; v < n_reachable; v += inc)
        if (this->metrics[v] < this->metrics[best]) best = v;
    return best;
}

template<typename B, typename R, typename RM>
void
Decoder_Viterbi_SIHO_intra<B, R, RM>::_traceback(B* V_K, int state) const
{
    const int K = this->K;
    const int msb_shift = this->n_ff_ext - 1;
    const int n_nocmp = std::min(this->n_ff_ext, this->n_steps);
    const size_t dstep = (size_t)this->n_states_ext;
    // all the bits of a decision are set or cleared: reading its first byte is enough (and valid for any 'RM' type)
    const auto dec = reinterpret_cast<const unsigned char*>(this->decisions.data());

    // the state after the section 't' gives the input bit of the section 't' (LSB)
    auto t = this->n_steps - 1;
    if (this->n_regs == 1)
    {
        // the decision of the state 'v' is stored at the index 'v'
        for (; t >= n_nocmp; t--)
        {
            if (t < K) V_K[t] = (B)(state & 1);
            const auto d = (int)(dec[((size_t)t * dstep + state) * sizeof(RM)] != 0);
            state = (state >> 1) | (d << msb_shift);
        }
    }
    else
    {
        // The decision of the state 'v = 2j+b' is stored at the index 'j + b * half', this is 'v' after a right
        // rotation of one bit: the traceback is made on the rotated states.
        const int mask = (1 << msb_shift) - 1;
        auto rot = (state >> 1) | ((state & 1) << msb_shift);
        for (; t >= n_nocmp; t--)
        {
            if (t < K) V_K[t] = (B)(rot >> msb_shift);
            const auto d = (int)(dec[((size_t)t * dstep + rot) * sizeof(RM)] != 0);
            rot = ((rot & mask) >> 1) | ((rot & 1) << msb_shift) | (d << (msb_shift - 1));
        }
        state = ((rot & mask) << 1) | (rot >> msb_shift);
    }

    // first sections: there is only one predecessor per state
    for (; t >= 0; t--)
    {
        if (t < K) V_K[t] = (B)(state & 1);
        state >>= 1;
    }
}

// ====================================================================================================================
// ============================================================================================================= decode
// ====================================================================================================================

/*
 * Fixed-point only: if the magnitude of at least one LLR of the frame is higher than 'llr_bound' then the LLRs of
 * the frame are rescaled into 'Y_scaled' and the method returns true: the highest magnitude of the frame becomes
 * 'llr_bound'.
 */
template<typename B, typename R, typename RM>
bool
Decoder_Viterbi_SIHO_intra<B, R, RM>::_rescale(const R* Y_N)
{
    using RI = typename std::conditional<std::is_integral<R>::value, R, int16_t>::type;
    const int bound = this->llr_bound;
    if (bound > -(long long)std::numeric_limits<RI>::lowest()) return false; // all the values of the type 'R' are valid

    const int N = this->N;
    auto max_abs = 0;
    for (auto i = 0; i < N; i++)
        max_abs = std::max(max_abs, std::abs((int)Y_N[i]));
    if (max_abs <= bound) return false;

    // fixed-point factor (15 fractional bits), rounding to the nearest and symmetric quantization
    const int factor = (bound << 15) / max_abs;
    RM* Y_s = this->Y_scaled.data();
    for (auto i = 0; i < N; i++)
    {
        const auto l = (int)Y_N[i];
        const auto mag = std::min((std::abs(l) * factor + (1 << 14)) >> 15, bound);
        const auto sign = -(int)(l < 0); // 0 or -1
        Y_s[i] = (RM)((mag ^ sign) - sign);
    }
    return true;
}

template<typename B, typename R, typename RM>
int
Decoder_Viterbi_SIHO_intra<B, R, RM>::_decode_siho(const R* Y_N, B* V_K, const size_t /*frame_id*/)
{
    if (std::is_integral<RM>::value && this->_rescale(Y_N))
        this->template _forward<RM>(this->Y_scaled.data());
    else
        this->template _forward<R>(Y_N);

    this->_traceback(V_K, this->_select_final_state());

    return 0;
}

// ==================================================================================== explicit template instantiation
#include "Tools/types.h"
#ifdef AFF3CT_MULTI_PREC
template class aff3ct::module::Decoder_Viterbi_SIHO_intra<B_8, Q_8, int16_t>;
template class aff3ct::module::Decoder_Viterbi_SIHO_intra<B_16, Q_16, int16_t>;
template class aff3ct::module::Decoder_Viterbi_SIHO_intra<B_32, Q_32, Q_32>;
template class aff3ct::module::Decoder_Viterbi_SIHO_intra<B_64, Q_64, Q_64>;
#else
#if defined(AFF3CT_8BIT_PREC)
template class aff3ct::module::Decoder_Viterbi_SIHO_intra<B, Q, int16_t>;
#else
template class aff3ct::module::Decoder_Viterbi_SIHO_intra<B, Q, Q>;
#endif
#endif
// ==================================================================================== explicit template instantiation
