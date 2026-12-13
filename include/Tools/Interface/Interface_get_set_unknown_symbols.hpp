/*!
 * \file
 * \brief Class tools::Interface_get_set_unknown_symbols.
 */
#ifndef INTERFACE_GET_SET_UNKNOWN_SYMBOLS_HPP__
#define INTERFACE_GET_SET_UNKNOWN_SYMBOLS_HPP__

namespace aff3ct
{
namespace tools
{
/*!
 * Implemented by the modules that are able to output "unknown symbols" (see 'tools::unknown_symbol_val<B>()') in
 * place of hard decisions when an input value is erased (|LLR| <= 'tools::unknown_llr_val<R>()').
 *
 * By default these modules output hard decisions in {0, 1} only. The unknown symbols are only useful when the
 * erasures have to be counted as errors by the monitor (event probability noise: BEC and BSC channels).
 */
class Interface_get_set_unknown_symbols
{
  public:
    virtual void set_unknown_symbols(const bool enable) = 0;
    virtual bool get_unknown_symbols() const = 0;
};
}
}

#endif // INTERFACE_GET_SET_UNKNOWN_SYMBOLS_HPP__
