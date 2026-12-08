#include <cmath>
#include <cstdio>
#include <mipp.h>
#include <sstream>
#include <streampu.hpp>
#include <string>
#include <type_traits>
#include <utility>

#include "Factory/Module/Decoder/Conv/Decoder_conv.hpp"
#include "Factory/Module/Encoder/Conv/Encoder_conv.hpp"
#include "Module/Decoder/Conv/Viterbi/Decoder_Viterbi_SIHO.hpp"
#include "Module/Decoder/Conv/Viterbi/Decoder_Viterbi_SIHO_intra.hpp"
#include "Module/Decoder/Conv/Viterbi_list/Decoder_Viterbi_list_parallel.hpp"
#include "Tools/Documentation/documentation.h"

using namespace aff3ct;
using namespace aff3ct::factory;

const std::string aff3ct::factory::Decoder_conv_name = "Decoder CONV";
const std::string aff3ct::factory::Decoder_conv_prefix = "dec";

Decoder_conv ::Decoder_conv(const std::string& prefix)
  : Decoder(Decoder_conv_name, prefix)
{
    this->type = "VITERBI";
    // the fast implementation is a SIMD one
    this->implem = mipp::N<float>() > 1 ? "FAST" : "NAIVE";
    this->systematic = false;
}

Decoder_conv*
Decoder_conv ::clone() const
{
    return new Decoder_conv(*this);
}

void
Decoder_conv ::get_description(cli::Argument_map_info& args) const
{
    Decoder::get_description(args);

    auto p = this->get_prefix();
    const std::string class_name = "factory::Decoder_conv::";

    args.erase({ p + "-cw-size", "N" });

    cli::add_options(args.at({ p + "-type", "D" }), 0, "VITERBI", "PLVA");
    cli::add_options(args.at({ p + "-implem" }), 0, "FAST");

    tools::add_arg(args, p, class_name + "p+poly", cli::Text());

    tools::add_arg(args, p, class_name + "p+lists,L", cli::Integer(cli::Positive(), cli::Non_zero()));
}

void
Decoder_conv ::store(const cli::Argument_map_value& vals)
{
    Decoder::store(vals);

    auto p = this->get_prefix();

    if (vals.exist({ p + "-type", "D" })) this->type = vals.at({ p + "-type", "D" });
    if (vals.exist({ p + "-lists", "L" })) this->L = vals.to_int({ p + "-lists", "L" });

    if (vals.exist({ p + "-poly" })) this->poly = Encoder_conv::read_poly(vals.at({ p + "-poly" }));

    const int n_poly = (int)this->poly.size();
    const int n_ff = Encoder_conv::get_n_ff(this->poly);
    this->tail_length = n_poly * n_ff;
    this->N_cw = n_poly * this->K + this->tail_length;
    this->R = (float)this->K / (float)this->N_cw;
}

void
Decoder_conv ::get_headers(std::map<std::string, tools::header_list>& headers, const bool full) const
{
    Decoder::get_headers(headers, full);

    if (this->type != "ML" && this->type != "CHASE")
    {
        auto p = this->get_prefix();

        if (this->tail_length && full)
            headers[p].push_back(std::make_pair("Tail length", std::to_string(this->tail_length)));

        headers[p].push_back(std::make_pair(std::string("Polynomials"), Encoder_conv::poly_to_string(this->poly)));

        if (this->type == "PLVA") headers[p].push_back(std::make_pair("Num. of lists (L)", std::to_string(this->L)));
    }
}

namespace
{
// the path metrics of the fast implementation are in floating-point if the LLRs are in floating-point and on 16 bits
// if the LLRs are in fixed-point (8-bit or 16-bit)
template<typename Q, bool IS_INTEGRAL = std::is_integral<Q>::value>
struct Path_metric
{
    using type = Q;
};

template<typename Q>
struct Path_metric<Q, true>
{
    using type = int16_t;
};
}

void
Decoder_conv ::check_rate_1_2() const
{
    if (this->poly.size() != 2)
    {
        std::stringstream message;
        message << "This decoder only supports the codes of rate 1/2 ('poly.size()' = " << this->poly.size()
                << "), the other rates are supported by the fast implementation of the Viterbi decoder.";
        throw spu::tools::invalid_argument(__FILE__, __LINE__, __func__, message.str());
    }
}

template<typename B, typename Q>
module::Decoder_SIHO<B, Q>*
Decoder_conv ::build_viterbi(const std::vector<std::vector<int>>& trellis) const
{
    if (this->implem == "FAST")
        return new module::Decoder_Viterbi_SIHO_intra<B, Q, typename Path_metric<Q>::type>(
          this->K, this->N_cw, trellis, true);

    // "STD" is the former name of the naive implementation
    if (this->implem == "NAIVE" || this->implem == "STD")
    {
        this->check_rate_1_2();
        return new module::Decoder_Viterbi_SIHO<B, Q>(this->K, trellis, true);
    }

    throw spu::tools::cannot_allocate(__FILE__, __LINE__, __func__);
}

template<typename B, typename Q>
module::Decoder_SIHO<B, Q>*
Decoder_conv ::build_viterbi_list(const std::vector<std::vector<int>>& trellis, const module::CRC<B>* crc) const
{
    this->check_rate_1_2();
    return new module::Decoder_Viterbi_list_parallel<B, Q>(this->K, this->N_cw, this->L, *crc, trellis, true);
}

template<typename B, typename Q>
module::Decoder_SIHO<B, Q>*
Decoder_conv ::build(const std::vector<std::vector<int>>& trellis,
                     const module::CRC<B>* crc,
                     module::Encoder<B>* encoder) const
{
    try
    {
        return Decoder::build<B, Q>(encoder);
    }
    catch (spu::tools::cannot_allocate const&)
    {
        if (this->type == "VITERBI") return build_viterbi<B, Q>(trellis);
        if (this->type == "PLVA" && crc != nullptr) return build_viterbi_list<B, Q>(trellis, crc);
    }

    throw spu::tools::cannot_allocate(__FILE__, __LINE__, __func__);
}

// ==================================================================================== explicit template instantiation
#include "Tools/types.h"
#ifdef AFF3CT_MULTI_PREC
template aff3ct::module::Decoder_SIHO<B_8, Q_8>*
aff3ct::factory::Decoder_conv::build<B_8, Q_8>(const std::vector<std::vector<int>>&,
                                               const module::CRC<B_8>*,
                                               module::Encoder<B_8>*) const;
template aff3ct::module::Decoder_SIHO<B_16, Q_16>*
aff3ct::factory::Decoder_conv::build<B_16, Q_16>(const std::vector<std::vector<int>>&,
                                                 const module::CRC<B_16>*,
                                                 module::Encoder<B_16>*) const;
template aff3ct::module::Decoder_SIHO<B_32, Q_32>*
aff3ct::factory::Decoder_conv::build<B_32, Q_32>(const std::vector<std::vector<int>>&,
                                                 const module::CRC<B_32>*,
                                                 module::Encoder<B_32>*) const;
template aff3ct::module::Decoder_SIHO<B_64, Q_64>*
aff3ct::factory::Decoder_conv::build<B_64, Q_64>(const std::vector<std::vector<int>>&,
                                                 const module::CRC<B_64>*,
                                                 module::Encoder<B_64>*) const;
#else
template aff3ct::module::Decoder_SIHO<B, Q>*
aff3ct::factory::Decoder_conv::build<B, Q>(const std::vector<std::vector<int>>&,
                                           const module::CRC<B>*,
                                           module::Encoder<B>*) const;
#endif
// ==================================================================================== explicit template instantiation
