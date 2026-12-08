/*!
 * \file
 * \brief Class module::Decoder_Viterbi_SIHO_intra.
 *
 * \section LICENSE
 * This file is under MIT license (https://opensource.org/licenses/MIT).
 */

#ifndef DECODER_VITERBI_SIHO_INTRA_HPP_
#define DECODER_VITERBI_SIHO_INTRA_HPP_

#include <cstdint>
#include <mipp.h>
#include <vector>

#include "Module/Decoder/Decoder_SIHO.hpp"

namespace aff3ct
{
namespace module
{

/*!
 * \class Decoder_Viterbi_SIHO_intra
 *
 * \brief Viterbi decoder for the feedforward convolutional codes of rate 1/n, with an intra-frame SIMD strategy.
 *
 * \tparam B:  type of the bits.
 * \tparam R:  type of the input LLRs.
 * \tparam RM: type of the path metrics (`R` for the floating-point types, `int16_t` when `R` is a fixed-point type).
 *
 * The path metrics of all the states of the trellis are stored in SIMD registers and the add-compare-select of a
 * trellis section is computed for all the states at once (butterflies). The decisions are stored as they are (one
 * element per state and per trellis section) and the traceback is sequential. The decoder is only written with MIPP:
 * there is no code specific to an instruction set.
 *
 * The decoder is a maximum likelihood decoder, whatever the type of the path metrics is. In fixed-point, the
 * additions of the path metrics never overflow because (1) the path metrics are renormalized when it is required and
 * (2) the magnitude of the input LLRs is bounded by `get_llr_bound()`. The bound is high (1396 for the {0171,0133}
 * code): if the magnitude of at least one LLR of a frame is higher, then all the LLRs of the frame are rescaled
 * before the decoding (the highest magnitude of the frame becomes the bound).
 * In floating-point, the input LLRs are saturated between -100 and 100 (like in `module::Decoder_Viterbi_SIHO`).
 *
 * The trellis is the one given by `module::Encoder_conv::get_trellis()`, with the same conventions as
 * `module::Decoder_Viterbi_SIHO` (but with any number of output bits per trellis section).
 */
template<typename B = int, typename R = float, typename RM = R>
class Decoder_Viterbi_SIHO_intra : public Decoder_SIHO<B, R>
{
  public:
    /*!
     * \brief Constructor.
     *
     * \param K:         number of information bits.
     * \param N:         codeword size, tail bits included (`N = n * (K + m)` if the trellis is closed, with `m` the
     *                   number of memories of the encoder and `1/n` the rate of the code, `N = n * K` otherwise).
     * \param trellis:   trellis of the encoder.
     * \param is_closed: true if the encoder goes back to the state 0 with `m` tail bits.
     */
    Decoder_Viterbi_SIHO_intra(const int K,
                               const int N,
                               const std::vector<std::vector<int>>& trellis,
                               const bool is_closed = true);
    virtual ~Decoder_Viterbi_SIHO_intra() = default;

    virtual Decoder_Viterbi_SIHO_intra<B, R, RM>* clone() const;

    /*!
     * \brief Gets the maximum magnitude of the input LLRs that guarantees that the path metrics do not saturate.
     *
     * \return the bound in fixed-point, 0 in floating-point (there is no bound).
     */
    int get_llr_bound() const;

  protected:
    virtual int _decode_siho(const R* Y_N, B* V_K, const size_t frame_id);

  private:
    enum class Rel : uint8_t
    {
        NONE,       // no relation between the branch metrics
        COMPLEMENT, // the output bits of the two competing branches are complemented
        EQUAL       // the output bits of the two competing branches are the same (extended trellis)
    };

    template<typename T>
    void _forward(const T* Y_N);
    template<int NB, typename T>
    void _forward_split_nb(const T* Y_N);
    template<int NB, bool SYM, int NO, typename T>
    void _forward_split(const T* Y_N);
    template<int REL, int NO, typename T>
    void _forward_single(const T* Y_N);

    template<int NB, bool SYM, int NO, typename P>
    inline void _acs_split(const P* in,
                           P* out,
                           const RM* y,
                           const mipp::Reg<RM>& r_c0,
                           const mipp::Reg<RM>& r_sum,
                           RM* dec,
                           const bool compare) const;

    int _select_final_state() const;
    void _traceback(B* V_K, int state) const;
    bool _rescale(const R* Y_N);

  private:
    const int n_ff;          // number of memories of the encoder
    const int n_ff_ext;      // number of memories of the decoded (possibly extended) trellis
    const int n_states_ext;  // number of states of the decoded trellis ('1 << n_ff_ext')
    const int n_regs;        // number of SIMD registers required to store the path metrics
    const int n_steps;       // number of trellis sections
    const int n_out;         // number of output bits per trellis section
    const bool is_closed;    // true if the trellis ends in the state 0
    const int renorm_period; // number of trellis sections between two renormalizations of the path metrics
    int renorm_threshold;    // the path metrics are renormalized if the smallest one is above this threshold
    int llr_bound;           // maximum magnitude of the input LLRs (0 in floating-point)
    bool symmetric;          // split kernel: the 4 branch metrics of a butterfly are deduced from a single one
    Rel relation;            // single register kernel: relation between the two branch metrics of a state

    mipp::vector<RM> bm_masks;  // output bits of the branches (bit masks used to compute the branch metrics)
    mipp::vector<RM> metrics;   // path metrics
    mipp::vector<RM> metrics_2; // path metrics (second buffer when they do not stay in the registers)
    mipp::vector<RM> Y_scaled;  // rescaled input LLRs (fixed-point only)
    std::vector<RM> y_tmp;      // LLRs of the current trellis section (generic code rate only)
    mipp::vector<RM> decisions; // decisions, one element per state and per trellis section
};
}
}

#endif /* DECODER_VITERBI_SIHO_INTRA_HPP_ */
