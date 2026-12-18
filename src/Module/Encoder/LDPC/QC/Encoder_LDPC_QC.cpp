#include <cmath>
#include <cstring>
#include <fstream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>

#include "Tools/Exception/exception.hpp"

#include "Module/Encoder/LDPC/QC/Encoder_LDPC_QC.hpp"

using namespace aff3ct;
using namespace aff3ct::module;

template<typename B>
Encoder_LDPC_QC<B>::Encoder_LDPC_QC(const int K, const int N, const int Zc, const char* file_name, const int K_LDPC)
  : Encoder_LDPC<B>(K, N)
  , Zc(Zc)
  , file_name(file_name)
  , G()
  , K_LDPC(K_LDPC == -1 ? K : K_LDPC)
{
    if (this->K_LDPC < this->K)
    {
        std::stringstream message;
        message << "'K_LDPC' has to be greater than 'K' ('K_LDPC' = " << this->K_LDPC << ", 'K' = " << this->K << ").";
        throw spu::tools::invalid_argument(__FILE__, __LINE__, __func__, message.str());
    }

    if (this->Zc <= 0)
    {
        std::stringstream message;
        message << "'Zc' has to be greater than 0 ('Zc' = " << this->Zc << ").";
        throw spu::tools::invalid_argument(__FILE__, __LINE__, __func__, message.str());
    }

    if (this->K_LDPC >= this->N || this->K_LDPC % this->Zc || this->N % this->Zc)
    {
        std::stringstream message;
        message << "'K_LDPC' and 'N' have to be multiples of 'Zc' and 'K_LDPC' has to be smaller than 'N' ('K_LDPC' = "
                << this->K_LDPC << ", 'N' = " << this->N << ", 'Zc' = " << this->Zc << ").";
        throw spu::tools::invalid_argument(__FILE__, __LINE__, __func__, message.str());
    }

    const std::string name = "Encoder_LDPC_QC";
    this->set_name(name);
    this->G = this->read_G_file(this->file_name);

    // 'G' is expected to contain one line per block of 'Zc' information bits, each line being the parity part
    const size_t n_rows = (size_t)(this->K_LDPC / this->Zc);
    const size_t n_cols = (size_t)(this->N - this->K_LDPC);
    if (this->G.size() != n_rows)
    {
        std::stringstream message;
        message << "The generator matrix file '" << this->file_name << "' has to contain 'K_LDPC' / 'Zc' lines ("
                << n_rows << " expected, " << this->G.size() << " found, 'K_LDPC' = " << this->K_LDPC
                << ", 'Zc' = " << this->Zc << ").";
        throw spu::tools::runtime_error(__FILE__, __LINE__, __func__, message.str());
    }
    for (size_t r = 0; r < this->G.size(); r++)
        if (this->G[r].size() != n_cols)
        {
            std::stringstream message;
            message << "Each line of the generator matrix file '" << this->file_name
                    << "' has to contain 'N' - 'K_LDPC' values (" << n_cols << " expected, " << this->G[r].size()
                    << " found at line " << r + 1 << ", 'N' = " << this->N << ", 'K_LDPC' = " << this->K_LDPC << ").";
            throw spu::tools::runtime_error(__FILE__, __LINE__, __func__, message.str());
        }
}

template<typename B>
Encoder_LDPC_QC<B>*
Encoder_LDPC_QC<B>::clone() const
{
    auto m = new Encoder_LDPC_QC(*this);
    m->deep_copy(*this);
    return m;
}

template<typename B>
std::vector<std::vector<B>>
Encoder_LDPC_QC<B>::read_G_file(const char* file_name)
{
    std::ifstream fichier(file_name, std::ios::in);
    std::string ligne;
    std::istream_iterator<int> stream_end;
    std::vector<std::vector<B>> P;
    if (!fichier)
    {
        std::stringstream message;
        message << "Can't open '" << file_name << "' file.";
        throw spu::tools::invalid_argument(__FILE__, __LINE__, __func__, message.str());
    }
    while (std::getline(fichier, ligne))
    {
        P.push_back(std::vector<B>());
        P.reserve(P.empty() ? 0 : P.front().size());
        std::istringstream ligne_stream(ligne);
        std::copy(std::istream_iterator<int>(ligne_stream), stream_end, std::back_inserter(P.back()));
    }
    return P;
}

template<typename B>
void
Encoder_LDPC_QC<B>::_multiply_add(std::vector<B>& v, int k, std::vector<B>& r)
{
    std::vector<B> i(v.size(), 0);
    std::transform(v.begin(), v.end(), i.begin(), [k](B& c) { return c * k; });
    std::transform(i.begin(), i.end(), r.begin(), r.begin(), [](B& c, B& b) { return (c + b) % 2; });
}

template<typename B>
std::vector<B>
Encoder_LDPC_QC<B>::_CSRAA(const int Zc, std::vector<B> Gen, const B* vect, const int K_LDPC, const int N)
{
    int u;
    std::vector<B> res(N - K_LDPC, 0);
    for (int i = 0; i < Zc; i++)
    {
        u = vect[i];
        this->_multiply_add(Gen, u, res);
        for (int j = 0; j < (N - K_LDPC) / Zc; j++)
        {
            std::rotate(Gen.begin() + j * Zc, Gen.begin() + (j + 1) * Zc - 1, Gen.begin() + (j + 1) * Zc);
        }
    }
    return res;
}

template<typename B>
void
Encoder_LDPC_QC<B>::_encode(const B* U_K, B* X_N, const size_t frame_id)
{
    std::memcpy(X_N, U_K, sizeof(B) * this->K);
    const int n_zeros_pad = this->K_LDPC - this->K;
    std::memset(X_N + this->K, 0, sizeof(B) * n_zeros_pad);

    std::vector<B> vect(this->N - this->K_LDPC, 0);
    std::vector<B> res(this->N - this->K_LDPC, 0);
    for (int i = 0; i < this->K_LDPC / this->Zc; i++)
    {
        res = this->_CSRAA(this->Zc, this->G[i], X_N + i * this->Zc, this->K_LDPC, this->N);
        std::transform(vect.begin(), vect.end(), res.begin(), vect.begin(), [](B& c, B& b) { return (c + b) % 2; });
    }

    for (int i = this->K_LDPC; i < this->N; i++)
    {
        X_N[i] = vect[i - this->K_LDPC];
    }
}

// ==================================================================================== explicit template instantiation
#include "Module/Encoder/LDPC/QC/Encoder_LDPC_QC.hpp"
#include "Tools/types.h"
#ifdef AFF3CT_MULTI_PREC
template class aff3ct::module::Encoder_LDPC_QC<B_8>;
template class aff3ct::module::Encoder_LDPC_QC<B_16>;
template class aff3ct::module::Encoder_LDPC_QC<B_32>;
template class aff3ct::module::Encoder_LDPC_QC<B_64>;
#else
template class aff3ct::module::Encoder_LDPC_QC<B>;
#endif
// ==================================================================================== explicit template instantiation