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

#ifndef HB_WASM_API_SHAPE_HH
#define HB_WASM_API_SHAPE_HH

#include "hb-wasm-api.hh"

namespace hb {
namespace wasm {


static_assert (sizeof (feature_t) == sizeof (hb_feature_t), "");

HB_WASM_INTERFACE (bool_t, shape_with) (HB_WASM_EXEC_ENV
				        ptr_d(font_t, font),
				        ptr_d(buffer_t, buffer),
				        ptr_d(const feature_t, features),
				        uint32_t num_features,
					ptr_d(const char, shaper))
{
  if (unlikely (!HB_WASM_CHARGE (4096 + (uint64_t) num_features * 256)))
    return false;

  /* Validate the guest-provided shaper string pointer before dereferencing it;
   * validate_app_str_addr() also ensures it is NUL-terminated within bounds. */
  const char *shaper = (const char *) (validate_app_str_addr (shaperptr) ?
				       addr_app_to_native (shaperptr) : nullptr);
  if (unlikely (!shaper))
    return false;

  if (unlikely (0 == strcmp (shaper, "wasm")))
    return false;

  HB_REF2OBJ (font);
  HB_REF2OBJ (buffer);

  /* Pre-conditions that make hb_shape_full() crash should be checked here. */

  /* A bad handle resolves to the empty buffer, which is not ours to write. */
  if (unlikely (hb_object_is_immutable (buffer)))
    return false;

  if (unlikely (!buffer->ensure_unicode ()))
    return false;

  if (unlikely (!HB_DIRECTION_IS_VALID (buffer->props.direction)))
    return false;

  HB_ARRAY_PARAM (const feature_t, features, num_features);
  if (unlikely (!features && num_features))
    return false;

  /* Shaping takes time by the item.  A call that shapes leaves glyphs
   * in the buffer, which the check above turns away the next time. */
  if (unlikely (!HB_WASM_CHARGE_MORE ((uint64_t) buffer->len * 4096)))
    return false;

  const char * shaper_list[] = {shaper, nullptr};
  bool pinned = buffer->limits_pinned;
  buffer->limits_pinned = true;
  HB_WASM_METER_GLYPH_WORK ();
  bool ret = hb_shape_full (font, buffer,
			(hb_feature_t *) features, num_features,
			shaper_list);
  buffer->limits_pinned = pinned;
  return ret;
}

HB_WASM_API (bool_t, feature_copy_contents) (HB_WASM_EXEC_ENV
					       ptr_d(const feature_t, features),
					       uint32_t num_features,
					       ptr_d(features_t, output))
{
  HB_PTR_PARAM (features_t, output);
  if (unlikely (!output))
    return false;

  unsigned bytes;
  if (unlikely (hb_unsigned_mul_overflows (num_features, sizeof (feature_t), &bytes)))
    return false;

  if (unlikely (!HB_WASM_CHARGE (HB_WASM_COST_BYTES (bytes))))
    return false;

  if (!num_features)
  {
    output->length = 0;
    output->features = nullref;
    return true;
  }

  if (unlikely (!HB_ARRAY_APP2NATIVE (const feature_t, featuresptr, num_features)))
    return false;

  uint32_t dstref = HB_MODULE_MALLOC (bytes);
  if (unlikely (!dstref))
    return false;

  /* The allocation may have moved the module's memory.  Take every
   * pointer into it now. */
  HB_PTR_PARAM_AGAIN (features_t, output);
  const feature_t *features = HB_ARRAY_APP2NATIVE (const feature_t, featuresptr, num_features);
  feature_t *dst = HB_ARRAY_APP2NATIVE (feature_t, dstref, num_features);
  if (unlikely (!output || !features || !dst))
  {
    HB_MODULE_FREE (dstref);
    return false;
  }

  hb_memcpy (dst, features, bytes);
  output->length = num_features;
  output->features = dstref;
  return true;
}

HB_WASM_API (void, features_free) (HB_WASM_EXEC_ENV
				    ptr_d(features_t, features))
{
  HB_PTR_PARAM (features_t, features);
  if (unlikely (!features || !HB_WASM_CHARGE (0)))
    return;

  uint32_t ref = features->features;
  features->features = nullref;
  features->length = 0;

  /* Last: the features are not ours to write after this. */
  HB_MODULE_FREE (ref);
}

}}

#endif /* HB_WASM_API_SHAPE_HH */
