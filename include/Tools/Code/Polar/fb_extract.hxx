#include <algorithm>
#include <streampu.hpp>

#include "Tools/Code/Polar/Patterns/Pattern_polar_i.hpp"
#include "Tools/Code/Polar/fb_extract.h"

namespace aff3ct
{
namespace tools
{
// The polar decoders internally represent the bit '1' by a non-zero value (typically the sign bit only, see
// 'spu::tools::bit_init<B>()'), this helper converts these internal values into hard decisions in {0, 1}.
template<typename B>
inline void
fb_extract_copy(const B* first, const B* last, B* d_first)
{
    std::transform(first, last, d_first, [](const B b) { return b ? (B)1 : (B)0; });
}

template<typename B, int N_FRAMES>
void
fb_extract(const std::vector<std::pair<unsigned char, int>>& leaves_patterns, const B* V_N, B* V_K)
{
    static_assert(N_FRAMES > 0, "aff3ct::tools::fb_extract: N_FRAMES has to be bigger than 0.");

    auto off_s = 0;
    auto sk_idx = 0;

    const auto loop_size = (int)leaves_patterns.size();
    for (auto l = 0; l < loop_size; l++)
    {
        const auto node_type = (polar_node_t)leaves_patterns[l].first;
        const auto n_elmts = leaves_patterns[l].second;
        switch (node_type)
        {
            case polar_node_t::RATE_0:
                break;
            case polar_node_t::RATE_1:
                fb_extract_copy(V_N + off_s * N_FRAMES, V_N + (off_s + n_elmts) * N_FRAMES, V_K + sk_idx);

                sk_idx += n_elmts * N_FRAMES;
                break;
            case polar_node_t::REP:
                fb_extract_copy(
                  V_N + (off_s + n_elmts - 1) * N_FRAMES, V_N + (off_s + n_elmts + 0) * N_FRAMES, V_K + sk_idx);

                sk_idx += N_FRAMES;
                break;
            case polar_node_t::SPC:
                fb_extract_copy(V_N + (off_s + 1) * N_FRAMES, V_N + (off_s + n_elmts) * N_FRAMES, V_K + sk_idx);

                sk_idx += (n_elmts - 1) * N_FRAMES;
                break;
            default:
                throw spu::tools::runtime_error(__FILE__, __LINE__, __func__, "Unknown polar node type.");
                break;
        }
        off_s += n_elmts;
    }
}
}
}
