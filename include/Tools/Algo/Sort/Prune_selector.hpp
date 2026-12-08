/*!
 * \file
 * \brief Exact pruning of the SCL path selection, shared by the fast SCL decoders.
 */
#ifndef PRUNE_SELECTOR_HPP
#define PRUNE_SELECTOR_HPP

#include <algorithm>
#include <limits>
#include <vector>

#include "Tools/Algo/Sort/Prune_compact.hpp"
#include "Tools/Algo/Sort/Sorting_network.hpp"

namespace aff3ct
{
namespace tools
{
/*!
 * \brief Selects the n_list best of the L * n_cands candidate metrics after discarding the candidates that cannot be
 *        selected.
 *
 * The first candidate of each path is one of the candidates: the L-th smallest candidate is thus not larger than tau,
 * the largest of these L representatives, and the candidates above tau cannot be selected. The bound is tightest when
 * the representative is the best candidate of its path (Rate-1 nodes, SPC nodes of more than four bits). The survivors
 * keep their original order and the padding comes after them, so that ties are broken as with the full sorting
 * network: the selected candidates are exactly the same.
 */
template<typename R>
class Prune_selector
{
  private:
    std::vector<R> val;   // candidates that survive the threshold, then padding
    std::vector<int> idx; // their positions in the full candidate set
    std::vector<int> pos; // output of the sorting network on the reduced set

  public:
    // Smallest list size for which pruning pays off: below it, the full network is small (at most 32 inputs at the
    // Rate-1 nodes) and the threshold and the compaction cost about as much as they save.
    static constexpr int min_L = 8;

    explicit Prune_selector(const int L_max)
      : val(8 * L_max + 16)
      , idx(8 * L_max + 16)
      , pos(8 * L_max + 8)
    {
    }

    /*!
     * \brief Fills best_idx with the indexes of the n_list best candidates.
     * \return false if pruning does not apply (list size), in which case the caller must sort all the candidates.
     */
    bool select(const R* cand_metrics,
                const int L,
                const int n_cands,
                const int n_list,
                Sorting_network<R>& net,
                std::vector<int>& best_idx)
    {
        if (L < min_L) return false;

        using PC = prune_compact<R>;
        const R tau = PC::tau(cand_metrics, L, n_cands);
        const int n = PC::compact(cand_metrics, n_cands * L, tau, val.data(), idx.data());
        switch (L)
        {
            case 8:
                sort<8>(n, n_list, net);
                break;
            case 16:
                sort<16>(n, n_list, net);
                break;
            case 32:
                sort<32>(n, n_list, net);
                break;
            default:
                return false;
        }
        for (auto i = 0; i < n_list; i++)
            best_idx[i] = idx[pos[i]];
        return true;
    }

  private:
    // Smallest network that holds the n survivors, padded with the largest metric after them.
    template<int LL>
    void sort(const int n, const int n_list, Sorting_network<R>& net)
    {
        const R pad = std::numeric_limits<R>::max();
        if (n <= LL)
        {
            std::fill(val.begin() + n, val.begin() + LL, pad);
            net.template partial_sort_template<LL, LL>(val.data(), pos, n_list);
        }
        else if (n <= 2 * LL)
        {
            std::fill(val.begin() + n, val.begin() + 2 * LL, pad);
            net.template partial_sort_template<LL, 2 * LL>(val.data(), pos, n_list);
        }
        else if (n <= 4 * LL)
        {
            std::fill(val.begin() + n, val.begin() + 4 * LL, pad);
            net.template partial_sort_template<LL, 4 * LL>(val.data(), pos, n_list);
        }
        else
        {
            std::fill(val.begin() + n, val.begin() + 8 * LL, pad);
            net.template partial_sort_template<LL, 8 * LL>(val.data(), pos, n_list);
        }
    }
};
} // namespace tools
} // namespace aff3ct

#endif /* PRUNE_SELECTOR_HPP */
