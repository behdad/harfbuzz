/*
 * Copyright © 2023  Behdad Esfahbod
 *
 *  This is part of HarfBuzz, a text shaping library.
 *
 * Permission is hereby granted, without written agreement and without
 * license or royalty fees, to use, copy, modify, and distribute this
 * software and its documentation for any purpose, provided that the
 * above copyright notice and the following two paragraphs appear in
 * all copies of this software.
 *
 * IN NO EVENT SHALL THE COPYRIGHT HOLDER BE LIABLE TO ANY PARTY FOR
 * DIRECT, INDIRECT, SPECIAL, INCIDENTAL, OR CONSEQUENTIAL DAMAGES
 * ARISING OUT OF THE USE OF THIS SOFTWARE AND ITS DOCUMENTATION, EVEN
 * IF THE COPYRIGHT HOLDER HAS BEEN ADVISED OF THE POSSIBILITY OF SUCH
 * DAMAGE.
 *
 * THE COPYRIGHT HOLDER SPECIFICALLY DISCLAIMS ANY WARRANTIES, INCLUDING,
 * BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND
 * FITNESS FOR A PARTICULAR PURPOSE.  THE SOFTWARE PROVIDED HEREUNDER IS
 * ON AN "AS IS" BASIS, AND THE COPYRIGHT HOLDER HAS NO OBLIGATION TO
 * PROVIDE MAINTENANCE, SUPPORT, UPDATES, ENHANCEMENTS, OR MODIFICATIONS.
 */

#include "hb.hh"

#ifdef HAVE_WASM

#include "hb-wasm-api.hh"
#include "hb-wasm-work.hh"

#ifndef HB_NO_WASM_BUDGET
struct hb_wasm_glyph_scope_t
{
  hb_wasm_shape_plan_t *plan;
  int64_t *saved;
  int64_t initial;
  int64_t remaining;

  explicit hb_wasm_glyph_scope_t (hb_wasm_shape_plan_t *plan_)
    : plan (plan_), saved (_hb_wasm_glyph_steps),
      initial (plan ? (int64_t) (plan->work_left / 8) : 0), remaining (initial)
  { _hb_wasm_glyph_steps = &remaining; }

  ~hb_wasm_glyph_scope_t ()
  {
    _hb_wasm_glyph_steps = saved;
    if (plan)
      plan->charge (remaining < 0 ? plan->work_left + 1 :
                    (uint64_t) (initial - remaining) * 8);
  }
};
#define HB_WASM_METER_GLYPH_WORK() hb_wasm_glyph_scope_t glyph_work (HB_WASM_PLAN)
#else
#define HB_WASM_METER_GLYPH_WORK() do {} while (0)
#endif

#define module_inst wasm_runtime_get_module_inst (exec_env)


#include "hb-wasm-api-blob.hh"
#include "hb-wasm-api-buffer.hh"
#include "hb-wasm-api-common.hh"
#include "hb-wasm-api-face.hh"
#include "hb-wasm-api-font.hh"
#include "hb-wasm-api-shape.hh"


#undef module_inst

#endif
