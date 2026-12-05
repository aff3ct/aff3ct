#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ios>
#include <sstream>
#include <streampu.hpp>
#include <string>
#include <utility>
#include <vector>

#include "Factory/Module/Encoder/Conv/Encoder_conv.hpp"
#include "Tools/Documentation/documentation.h"

using namespace aff3ct;
using namespace aff3ct::factory;

const std::string aff3ct::factory::Encoder_conv_name = "Encoder CONV";
const std::string aff3ct::factory::Encoder_conv_prefix = "enc";

Encoder_conv ::Encoder_conv(const std::string& prefix)
  : Encoder(Encoder_conv_name, prefix)
{
    this->type = "CONV";
    this->systematic = false;
}

Encoder_conv*
Encoder_conv ::clone() const
{
    return new Encoder_conv(*this);
}

void
Encoder_conv ::get_description(cli::Argument_map_info& args) const
{
    Encoder::get_description(args);

    auto p = this->get_prefix();
    const std::string class_name = "factory::Encoder_conv::";

    args.erase({ p + "-cw-size", "N" });

    cli::add_options(args.at({ p + "-type" }), 0, "CONV");

    tools::add_arg(args, p, class_name + "p+poly", cli::Text());
}

void
Encoder_conv ::store(const cli::Argument_map_value& vals)
{
    Encoder::store(vals);

    auto p = this->get_prefix();

    if (vals.exist({ p + "-poly" })) this->poly = Encoder_conv::read_poly(vals.at({ p + "-poly" }));

    const int n_poly = (int)this->poly.size();
    const int n_ff = Encoder_conv::get_n_ff(this->poly);
    this->tail_length = n_poly * n_ff;
    this->N_cw = n_poly * this->K + this->tail_length;
    this->R = (float)this->K / (float)this->N_cw;
}

std::vector<int>
Encoder_conv ::read_poly(const std::string& poly_str)
{
    // expected form: "{A,B[,C...]}", the polynomials are given in octal
    std::vector<int> poly;
    std::string token;
    auto is_valid = true;
    auto flush = [&]()
    {
        if (token.empty() || token.size() > 10)
            is_valid = false;
        else
            poly.push_back((int)std::stol(token, nullptr, 8));
        token.clear();
    };

    for (const auto c : poly_str)
    {
        if (c >= '0' && c <= '7')
            token += c;
        else if (c == ',')
            flush();
        else if (c != '{' && c != '}' && c != ' ')
            is_valid = false;
    }
    flush();

    if (!is_valid || poly.size() < 2)
    {
        std::stringstream message;
        message << "'poly_str' has to be of the form \"{A,B[,C...]}\" where A, B, C... are given in octal "
                << "('poly_str' = \"" << poly_str << "\").";
        throw spu::tools::invalid_argument(__FILE__, __LINE__, __func__, message.str());
    }

    return poly;
}

std::string
Encoder_conv ::poly_to_string(const std::vector<int>& poly)
{
    std::stringstream stream;
    stream << "{";
    for (size_t p = 0; p < poly.size(); p++)
        stream << (p ? "," : "") << "0" << std::oct << poly[p];
    stream << "}";
    return stream.str();
}

int
Encoder_conv ::get_n_ff(const std::vector<int>& poly)
{
    // number of memory elements: floor(log2(max(poly)))
    auto max_poly = 0;
    for (const auto g : poly)
        max_poly = std::max(max_poly, g);

    auto n_ff = 0;
    while ((max_poly >> (n_ff + 1)) > 0)
        n_ff++;
    return n_ff;
}

void
Encoder_conv ::get_headers(std::map<std::string, tools::header_list>& headers, const bool full) const
{
    Encoder::get_headers(headers, full);

    auto p = this->get_prefix();

    if (this->tail_length) headers[p].push_back(std::make_pair("Tail length", std::to_string(this->tail_length)));

    headers[p].push_back(std::make_pair(std::string("Polynomials"), Encoder_conv::poly_to_string(this->poly)));
}

template<typename B>
module::Encoder_conv<B>*
Encoder_conv ::build() const
{
    if (this->type == "CONV") return new module::Encoder_conv<B>(this->K, this->N_cw, this->poly);

    throw spu::tools::cannot_allocate(__FILE__, __LINE__, __func__);
}

// ==================================================================================== explicit template instantiation
#include "Tools/types.h"
#ifdef AFF3CT_MULTI_PREC
template aff3ct::module::Encoder_conv<B_8>*
aff3ct::factory::Encoder_conv::build<B_8>() const;
template aff3ct::module::Encoder_conv<B_16>*
aff3ct::factory::Encoder_conv::build<B_16>() const;
template aff3ct::module::Encoder_conv<B_32>*
aff3ct::factory::Encoder_conv::build<B_32>() const;
template aff3ct::module::Encoder_conv<B_64>*
aff3ct::factory::Encoder_conv::build<B_64>() const;
#else
template aff3ct::module::Encoder_conv<B>*
aff3ct::factory::Encoder_conv::build<B>() const;
#endif
// ==================================================================================== explicit template instantiation
