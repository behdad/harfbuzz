#ifndef HB_WASM_WORK_HH
#define HB_WASM_WORK_HH

#include "hb.hh"

#if defined (HAVE_WASM) && !defined (HB_NO_WASM_BUDGET)
extern HB_INTERNAL thread_local int64_t *_hb_wasm_glyph_steps;
#endif

/* Rendering may already have a budget for components. Preserve both limits
 * as components recurse, including through the font's drawing callbacks. */
template <typename F>
static inline bool
hb_with_wasm_glyph_budget (int64_t *budget, F &&f)
{
#if defined (HAVE_WASM) && !defined (HB_NO_WASM_BUDGET)
  int64_t *steps = _hb_wasm_glyph_steps;
  if (unlikely (steps))
  {
    if (!budget || budget == steps)
      return f (steps);
    int64_t initial = hb_min (*steps, *budget);
    if (initial <= 0) return false;
    int64_t reserve = *steps - initial;
    *steps = initial;
    auto restore = hb_make_scope_guard ([&]() {
      *budget -= initial - hb_max (*steps, (int64_t) 0);
      if (*steps >= 0) *steps += reserve;
      else if (reserve) *steps = reserve;
    });
    return f (steps);
  }
#endif
  return f (budget);
}

#endif /* HB_WASM_WORK_HH */
