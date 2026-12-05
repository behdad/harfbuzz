# The WebAssembly shaper

HarfBuzz is a *shaping engine*. It turns a run of Unicode text into positioned glyphs. It selects a *shaper* (a backend such as `ot`, `graphite2`, or `wasm`) to do that work. A *shaping program* is the algorithm a shaper runs. For example, the OpenType shaper has built-in programs for Indic shaping and for scripts covered by the Universal Shaping Engine (USE).

With the WebAssembly (WASM) shaper, the font supplies the shaping program in its `Wasm` table. When this shaper is enabled and selected, HarfBuzz loads the binary WebAssembly module from the table and calls its `shape` function. The table must contain WebAssembly bytecode. Ahead-of-time native code produced by the runtime's `wamrc` compiler is unsupported.

## The WASM shaper's role in text layout

The caller segments text into runs and supplies the font, variation settings, script, language, direction, and features for each run. The shaping program receives the run's Unicode codepoints and produces glyph IDs, cluster values, advances, and offsets.

The program can read glyph outlines at the current variation settings to calculate glyph positions. Line breaking and drawing the resulting glyphs belong to the surrounding layout and rendering software.

## The WASM shaper interface

The font's shaping program exports a function called `shape` which takes five int32 arguments and returns an int32 status value (zero for failure, any other value for success). It receives these arguments in order.

* The value returned by the program's optional `shape_plan_create` function, or zero if it has none.
* A *font* token.
* A *buffer* token.
* A *feature* array.
* The number of features.

Tokens are numbers that only mean something to the module instance they were given to. A font or buffer token is good for the `shape` call it was passed to, and names nothing after that call returns. The face token is good for as long as the instance lives. Faces and fonts that the module creates itself are the module's to destroy, with `face_destroy` and `font_destroy`. Those it still has when `shape` returns are destroyed together with the instance, which is then not used for another `shape` call.

What Harfbuzz copies for a module, such as a buffer's contents, a table or an outline, it allocates inside the module's instance, in room that is 2MiB plus the size of the font. The module is to hand each copy back with the matching `_free` function when it is done with it, and may hold on to one from call to call. A copy that finds no room left fails.

A `shape` call that fails, or in which a copy found no room, does not get its instance used again. If that instance had served earlier calls, the buffer is put back as it came and the call is made once more, in a new instance; a call that was stopped at the limit on instructions (see below) is not made again, unless a copy had found no room in it. Otherwise the call stands: the shaping fails if the call did. The arrays that a module asks for with `buffer_contents_realloc` count as copies here. A request for more than all the room there is does not count, the two arrays of a buffer's contents being one request: no instance could meet it. The features that `shape` is given are such a copy too: when they cannot be copied the module is not called in that instance at all. For a module that frees none of these copies, Harfbuzz guesses from its earlier calls whether an instance has room for the next one, and makes that call in a new instance if it does not look so.

The general goal of WASM shaping involves receiving and manipulating a *buffer contents* structure, which is an array of *infos* and *positions* (as defined below). Initially this buffer will represent an input string in Unicode codepoints, with all positions zero. By the end of your `shape` function, it should represent a set of glyph IDs and their positions. (User-supplied WASM code will manipulate the buffer through *buffer tokens*; the `buffer_copy_contents` and `buffer_set_contents` API functions, defined below, use these tokens to exchange buffer information with the host shaping engine.)

* The `buffer_contents_t` structure

| type | field | description|
| - | - | - |
| uint32 | length | Number of items (characters or glyphs) in the buffer
| glyph_info_t | infos | An array of `length` glyph infos |
| glyph_position_t | positions | An array of `length` glyph positions |

* The `glyph_info_t` structure

| type | field | description|
| - | - | - |
| uint32 | codepoint | (On input) A Unicode codepoint. (On output) A glyph ID. |
| uint32 | mask | Unused in WASM; can be user-defined |
| uint32 | cluster | Index of start of this graphical cluster in input string |
| uint32 | var1 | Reserved |
| uint32 | var2 | Reserved |

The `cluster` field is used to glyphs in the output glyph stream back to characters in the input Unicode sequence for hit testing, cursor positioning, etc. It must be set to a monotonically increasing value across the buffer.

* The `glyph_position_t` structure

| type | field | description|
| - | - | - |
| int32 | x_advance | X advance of the glyph |
| int32 | y_advance | Y advance of the glyph |
| int32 | x_offset | X offset of the glyph |
| int32 | y_offset | Y offset of the glyph |
| uint32 | var | Reserved |

* The `feature_t` array

The host shaping engine passes user-selected OpenType features to the shaping program in an array of feature structures.

| type | field | description|
| - | - | - |
| uint32 | tag | Byte-encoded feature tag |
| uint32 | value | Value: 0=off, 1=on, other values used for alternate selection |
| uint32 | start | Index into the input string representing start of the active region for this feature selection (0=start of string) |
| uint32 | end | Index into the input string representing end of the active region for this feature selection (-1=end of string) |

## API functions available

The WASM shaper provides the following functions to the shaping program. Authors can call them directly or use a wrapper such as the `harfbuzz-wasm` Rust crate.

### Sub-shaping

* `shape_with`

```C
bool shape_with(
    uint32 font_token,
    uint32 buffer_token,
    feature_t* features,
    uint32 num_features,
    char* shaper
)
```

Run the named shaper on the given font and buffer. For example, a shaping program can call `shape_with` with `"ot"` to apply OpenType shaping, then adjust the resulting glyph positions.

* `feature_copy_contents` / `features_free`

```C
typedef struct
{
  uint32 tag;
  uint32 value;
  uint32 start;
  uint32 end;
} feature_t;

typedef struct
{
  uint32 length;
  feature_t* features;
} features_t;

bool feature_copy_contents(
    feature_t* features,
    uint32 num_features,
    features_t* output
)
void features_free(features_t* features)
```

`feature_copy_contents` copies the features that `shape` was called with into the `output` structure, in memory that Harfbuzz allocates for it. `features_free` frees that memory. Unlike the other copy functions, this one does not look at what `output` holds: an array that is already there is neither used nor freed.

### Buffer access

* `buffer_copy_contents`

```C
bool buffer_copy_contents(
    uint32 buffer_token,
    buffer_contents_t* buffer_contents
)
```

Retrieves the contents of the host shaping engine's buffer into the `buffer_contents` structure. This should typically be called at the beginning of shaping.

* `buffer_set_contents`

```C
bool buffer_set_contents(
    uint32 buffer_token,
    buffer_contents_t* buffer_contents
)
```

Copy the `buffer_contents` structure back into the host shaping engine's buffer. This should typically be called at the end of shaping.

* `buffer_contents_free`

```C
bool buffer_contents_free(buffer_contents_t* buffer_contents)
```

Releases the memory taken up by the buffer contents structure.

* `buffer_contents_realloc`

```C
bool buffer_contents_realloc(
    buffer_contents_t* buffer_contents,
    uint32 size
)
```

Requests that the buffer contents structure be resized to the given size.

* `buffer_get_direction`

```C
uint32 buffer_get_direction(uint32 buffer_token)
```

Returns the buffer's direction:

* 0 = invalid
* 4 = left to right
* 5 = right to left
* 6 = top to bottom
* 7 = bottom to top

* `buffer_get_script`

```C
uint32 buffer_get_script(uint32 buffer_token)
```

Returns the byte-encoded OpenType script tag of the buffer.

* `buffer_reverse`

```C
void buffer_reverse(uint32 buffer_token)
```

Reverses the order of items in the buffer.

* `buffer_reverse_clusters`

```C
void buffer_reverse_clusters(uint32 buffer_token)
```

Reverses the order of items in the buffer while keeping items of the same cluster together.

## Font handling functions

(In the following functions, a *font* is a specific instantiation of a *face* at a particular scale factor and variation position.)

* `font_create`

```C
uint32 font_create(uint32 face_token)
```

Returns a new *font token* from the given *face token*.

* `font_destroy`

```C
void font_destroy(uint32 font_token)
```

Destroys a font that the module created with `font_create`. The token names nothing afterwards. Any other token is ignored, including that of the font passed to `shape`.

* `font_get_face`

```C
uint32 font_get_face(uint32 font_token)
```

Creates a new *face token* from the given *font token*.

* `font_get_scale`

```C
void font_get_scale(
    uint32 font_token,
    int32* x_scale,
    int32* y_scale
)
```

Returns the scale of the current font.

* `font_get_glyph`

```C
uint32 font_get_glyph(
    uint32 font_token,
    uint32 codepoint,
    uint32 variation_selector
)
```

Returns the nominal glyph ID for the given codepoint, using the `cmap` table of the font to map Unicode codepoint (and variation selector) to glyph ID.

* `font_get_glyph_h_advance`/`font_get_glyph_v_advance`

```C
uint32 font_get_glyph_h_advance(uint32 font_token, uint32 glyph_id)
uint32 font_get_glyph_v_advance(uint32 font_token, uint32 glyph_id)
```

Returns the default horizontal and vertical advance respectively for the given glyph ID the current scale and variations settings.

* `font_get_glyph_extents`

```C
typedef struct
{
  uint32 x_bearing;
  uint32 y_bearing;
  uint32 width;
  uint32 height;
} glyph_extents_t;

bool font_get_glyph_extents(
    uint32 font_token,
    uint32 glyph_id,
    glyph_extents_t* extents
)
```

Returns the glyph's extents for the given glyph ID at current scale and variation settings.

* `font_glyph_to_string`

```C
void font_glyph_to_string(
    uint32 font_token,
    uint32 glyph_id,
    char* string,
    uint32 size
)
```

Copies the name of the given glyph, or, if no name is available, a string of the form `gXXXX` into the given string.

* `font_copy_glyph_outline`

```C
typedef struct
{
  float x;
  float y;
  uint32_t type;
} glyph_outline_point_t;

typedef struct
{
  uint32_t n_points;
  glyph_outline_point_t* points;
  uint32_t n_contours;
  uint32_t* contours;
} glyph_outline_t;

bool font_copy_glyph_outline(
    uint32 font_token,
    uint32 glyph_id,
    glyph_outline_t* outline
);
```

Copies the outline of the given glyph ID, at current scale and variation settings, into the outline structure provided. The outline structure returns an array of points (specifying coordinates and whether the point is oncurve or offcurve) and an array of indexes into the points array representing the end of each contour, similar to the `glyf` table structure.

* `font_copy_coords`/`font_set_coords`

```C
typedef struct
{
  uint32 length;
  int32* coords;
} coords_t;

bool font_copy_coords(uint32 font_token, &coords_t coords);
bool font_set_coords(uint32 font_token, &coords_t coords);
void coords_free(coords_t* coords);
```

`font_copy_coords` copies the font's variation coordinates into the given structure; the resulting structure has `length` equal to the number of variation axes, with each member of the `coords` array being a F2DOT14 encoding of the normalized variation value.

`coords_free` frees the memory allocated to a coords structure.

`font_set_coords` sets the variation coordinates of a font that the module created with `font_create`. The font that `shape` was given is the caller's, and is not changed: `font_set_coords` on it fails. Because the WASM shaper is only responsible for shaping and positioning, not outline drawing, the user should *not* expect this to affect the rendered outlines; the function is only useful in very limited circumstances, such as when instantiating a second variable font and sub-shaping a buffer using this new font.

## Face handling functions

* `face_create`

```C
typedef struct
{
  uint32_t length;
  char* data;
} blob_t;

uint32 font_get_face(blob_t* blob)
```

Creates a new *face token* from the given binary data.

* `face_copy_table`

```C
void face_copy_table(uint32 face_token, uint32 tag, blob_t* blob)
```

Copies the binary data in the OpenType table referenced by `tag` into the supplied `blob` structure.

* `face_get_upem`

```C
uint32 font_get_upem(uint32 face_token)
```

Returns the units-per-em of the font face.

* `face_destroy`

```C
void face_destroy(uint32 face_token)
```

Destroys a face that the module created with `face_create`. The token names nothing afterwards. A font created from the face keeps working, and `font_get_face` on it returns a new token for the face, which is again the module's to destroy. Any other token is ignored, including that of the face being shaped.

### Other functions

* `blob_free`

```C
void blob_free(blob_t* blob)
```

Frees the memory allocated to a blob structure.

* `glyph_outline_free`

```C
void glyph_outline_free(glyph_outline_t* glyph_outline)
```

Frees the memory allocated to a glyph outline structure.

* `script_get_horizontal_direction`

```C
uint32 script_get_horizontal_direction(uint32 tag)
```

Returns the horizontal direction for the given ISO 15924 script tag. For return values, see `buffer_get_direction` above.

* `debugprint` / `debugprint1` ... `debugprint4`

```C
void debugprint(char* str)
void debugprint1(char* str, int32 arg1)
void debugprint2(char* str, int32 arg1, int32 arg2)
void debugprint3(char* str, int32 arg1, int32 arg2, int32 arg3)
void debugprint4(
    char* str,
    int32 arg1,
    int32 arg2,
    int32 arg3,
    int32 arg4
)
```

Produces a debugging message in the host shaper's log output; the variants `debugprint1` ... `debugprint4` suffix the message with a comma-separated list of the integer arguments.

These print only in a build of Harfbuzz made for debugging, with `-DHB_DEBUG_WASM=1`, which also has Harfbuzz say why a module was not run or why a call failed. In any other build they do nothing.

## Enabling the WASM shaper when building Harfbuzz

First, you will need the `wasm-micro-runtime` library installed on your computer. Download `wasm-micro-runtime` from [its GitHub repository](https://github.com/bytecodealliance/wasm-micro-runtime/tree/main); then follow [the instructions for building](https://github.com/bytecodealliance/wasm-micro-runtime/blob/main/product-mini/README.md), except run the cmake command from the repository root directory and add the `-DWAMR_BUILD_INSTRUCTION_METERING=1` flag to the `cmake` line. Harfbuzz needs that to limit how long a font's code can run; it is in `wasm-micro-runtime` 2.3.1 and later. Then, install it.

So, for example:

```
$ cmake -B build -DBUILD_SHARED_LIBS=ON -DWAMR_BUILD_INSTRUCTION_METERING=1
$ cmake --build build --parallel
$ sudo cmake --build build --target install
```

(If you don't want to install `wasm-micro-runtime` globally, you can copy `libiwasm.*` and `libvmlib.a` into a directory that your compiler can see when building Harfbuzz.)

Once `wasm-micro-runtime` is installed, to enable the WASM shaper, you need to add the string `-Dwasm=enabled` to your meson build line. For example:

```
$ meson setup build -Dwasm=enabled
...
  Additional shapers
    Graphite2                 : NO
    WebAssembly (experimental): YES
...
$ meson compile -C build
```

## Limits on what a font's code can do

The code in a font is not trusted, so Harfbuzz limits what it can use. A `shape` call that goes over a limit fails, and so does the shaping.

* Instructions. A call may run about 134 million instructions, plus about 4 million for each character in the buffer, as the runtime's interpreter counts them. The runtime counts in a 32-bit integer, so no call can run more than about 2.1 billion. The counting happens in the interpreter only, so Harfbuzz does not use the runtime's JIT compilers. What Harfbuzz does for a module when it calls one of the functions above is charged as well, against an allowance of the same size: 64 for the call, and more where the work grows with a size, such as one for every eight bytes copied.
* Memory. A module's memory may be 32MiB, plus twice the size of the font, plus 128 times the size of the buffer's contents, about 5KiB for each character. A module that starts with more is not run, and one that asks for more as it runs is refused. The data of faces that the module creates counts against the same allowance.
* Tokens. A module can hold 256 of them at a time.

The numbers are in `src/hb-limits.hh` and can be changed when building.

These limits cover the calls Harfbuzz makes into a module and the functions above. Some modules have the runtime run more than that, and Harfbuzz does not run them at all; their fonts are shaped as if they had no `Wasm` table. That is a module which

* imports a function that the runtime provides and that is not one of the ones above: the runtime's own C library and WASI functions. An import that nothing provides, such as the JavaScript glue that `wasm-bindgen` adds, is fine as long as the module does not call it;
* has a start function, or exports `_initialize`, `__post_instantiate` or `__wasm_call_ctors`, which the runtime runs when it makes an instance;
* exports both `malloc` and `free` (or AssemblyScript's `__new` with `__release` or `__unpin`), which the runtime would then run for the memory Harfbuzz allocates in the module.

To build without these limits, and run such modules too, define `HB_NO_WASM_BUDGET`, for example with `-Dcpp_args=-DHB_NO_WASM_BUDGET`. Harfbuzz then builds against a runtime without instruction metering too, and lets the runtime use a JIT compiler if it has one, which is several times faster. Only do this if every font you load is one you trust.

## How to write a shaping program in Rust

You can write a shaping program in any language that compiles to WebAssembly and can use the interface above. The following Rust examples use the `harfbuzz-wasm` crate to access the font and buffer. [Example programs](https://github.com/harfbuzz/harfbuzz-wasm-examples)

* First, install wasm-pack, which helps us to generate optimized WASM files. It writes some Javascript bridge code that we don't need, but it makes the build and deployment process much easier:

```
$ cargo install wasm-pack
```

* Now let's create a new library:

```
$ cargo new --lib hello-wasm
```

* We need the target to be a dynamic library, and we're going to use `bindgen` to export our Rust function to WASM. Add these lines to `Cargo.toml`, including the path to the `harfbuzz-wasm` crate in the HarfBuzz sources.

```toml
[lib]
crate-type = ["cdylib"]
[dependencies]
wasm-bindgen = "0.2"
harfbuzz-wasm = { path = "your-harfbuzz-source/src/wasm/rust/harfbuzz-wasm"}
```

* Harfbuzz will be providing some functions in the WASM host environment which Rust won't be able to see at link-time, so we're going to need the Rust compiler to ignore undefined symbols when linking the WASM module. We can do this by creating a `.cargo/config.toml` file:

```toml
[target.wasm32-unknown-unknown]
rustflags = ["-C", "link-arg=--import-undefined"]
```

* Define the shaping program's entry point in `src/lib.rs`.

```rust
use wasm_bindgen::prelude::*;

#[wasm_bindgen]
pub fn shape(_shape_plan:u32, font_ref: u32, buf_ref: u32, _features: u32, _num_features: u32) -> i32 {
    1 // success!
}
```

This exports the five-argument `shape` function described above. The example returns success and leaves the buffer as it received it.

* To compile the program, run `wasm-pack build --target nodejs`.

```
INFO]: 🎯  Checking for the Wasm target...
[INFO]: 🌀  Compiling to Wasm...
   Compiling hello-wasm v0.1.0 (...)
    Finished release [optimized] target(s) in 0.20s
[WARN]: ⚠️   origin crate has no README
[INFO]: ⬇️  Installing wasm-bindgen...
[INFO]: Optimizing wasm binaries with `wasm-opt`...
[INFO]: Optional fields missing from Cargo.toml: 'description', 'repository', and 'license'. These are not necessary, but recommended
[INFO]: ✨   Done in 0.40s
```

You'll find the output WASM file in `pkg/hello_wasm_bg.wasm`

* Now we need to get it into a font.

We provide a utility to do this called `addTable.py` in the `src/` directory:

```
% python3 ~/harfbuzz/src/addTable.py test.ttf test-wasm.ttf pkg/hello_wasm_bg.wasm
```

And now we can run it!

```
% hb-shape test-wasm.ttf abc --shapers=wasm
[cent=0|sterling=1|fraction=2]
```

Here `--shapers=wasm` selects the WASM shaper explicitly.

The glyph IDs in this output are the original codepoints. The program returned before replacing them with glyph IDs from the font.

* To say hello world, we're going to have to use a native function.

In debugging builds of Harfbuzz (built with `-DHB_DEBUG_WASM=1`), we can print some output from the web assembly module to the host's standard error using the `debug` function. To make this easier, we've got the `harfbuzz-wasm` crate:

```rust
use harfbuzz_wasm::debug;

#[wasm_bindgen]
pub fn shape(_shape_plan:u32, _font_ref: u32, _buf_ref: u32, _features: u32, _num_features: u32) -> i32 {
    debug("Hello from Rust!\n");
    1
}
```

With this compiled into a WASM module, and installed into our font again, finally our fonts can talk to us!

```
$ hb-shape test-wasm.ttf abc
Hello from Rust!
[cent=0|sterling=1|fraction=2]
```

This program maps each Unicode codepoint to its nominal glyph and sets the glyph's horizontal advance. The `harfbuzz-wasm` crate wraps the font and buffer tokens in Rust types.

```rust
use wasm_bindgen::prelude::*;
use harfbuzz_wasm::{Font, GlyphBuffer};

#[wasm_bindgen]
pub fn shape(_shape_plan:u32, font_ref: u32, buf_ref: u32, _features: u32, _num_features: u32) -> i32 {
    let font = Font::from_ref(font_ref);
    let mut buffer = GlyphBuffer::from_ref(buf_ref);
    for mut item in buffer.glyphs.iter_mut() {
        // Map character to glyph
        item.codepoint = font.get_glyph(item.codepoint, 0);
        // Set advance width
        item.x_advance = font.get_glyph_h_advance(item.codepoint);
    }
    1
}
```

The `GlyphBuffer`, unlike in Harfbuzz, combines positioning and information in a single structure, to save you having to zip and unzip all the time. It also takes care of marshalling the buffer back to Harfbuzz-land; when a GlyphBuffer is dropped, it writes its contents back through the reference into Harfbuzz's address space. (If you want a different representation of buffer items, you can have one: `GlyphBuffer` is implemented as a `Buffer<Glyph>`, and if you make your own struct which implements the `BufferItem` trait, you can make a buffer out of that instead.)

A shaping program can also delegate to the OpenType shaper. Call `Font.shape_with` on the buffer first, then construct a `GlyphBuffer` to read and adjust the result.

```rust
use harfbuzz_wasm::{Font, GlyphBuffer};
use tiny_rng::{Rand, Rng};
use wasm_bindgen::prelude::*;

#[wasm_bindgen]
pub fn shape(_shape_plan:u32, font_ref: u32, buf_ref: u32, _features: u32, _num_features: u32) -> i32 {
    let mut rng = Rng::from_seed(123456);

    // Use the default OpenType shaper
    let font = Font::from_ref(font_ref);
    font.shape_with(buf_ref, "ot");

    // Now we have a buffer with glyph ids, advance widths etc.
    // already filled in.
    let mut buffer = GlyphBuffer::from_ref(buf_ref);
    for mut item in buffer.glyphs.iter_mut() {
        // Randomize it!
        item.x_offset = ((rng.rand_u32() as i32) >> 24) - 120;
        item.y_offset = ((rng.rand_u32() as i32) >> 24) - 120;
    }

    1
}
```

The Rust wrappers for the other host functions are in the [`harfbuzz-wasm` crate](../src/wasm/rust/harfbuzz-wasm/src/lib.rs).

## Design rationale

OpenType's most general encoding for contextual and chained contextual rules, Format 3, lets each position match an arbitrary set of glyphs. It encodes one rule per subtable. When many rules begin with the same sequence of glyph sets, each subtable describes that prefix again and a shaper may test it repeatedly. Reverse-chaining single substitution has a similar cost. In Gulzar 1.002, GSUB lookup 90 (`DotAvoidance_reverse_top`) contains 3,625 reverse-chaining subtables. Between them they test just five distinct input glyphs, each in a context of one preceding and two following glyphs. [OpenType contextual formats](https://learn.microsoft.com/en-us/typography/opentype/spec/chapter2#common-formats-for-contextual-lookup-subtables) · [Gulzar font](../perf/fonts/Gulzar-Regular.ttf)

A trie can share prefixes across rules while preserving which matching rule takes precedence. Adding transitions back to earlier states gives a more general finite-state machine. Apple Advanced Typography already uses state machines in `morx` and `kerx`, with one entry in the state array for every combination of state and glyph class. A compiler could encode the transitions sparsely. It could also compile the same rules directly into tests and branches, as the Ragel state-machine compiler does. [AAT state tables](https://developer.apple.com/fonts/TrueType-Reference-Manual/RM06/Chap6Tables.html) · [Ragel](https://www.colm.net/open-source/ragel/)

With a fixed set of actions, a more compact matcher still leaves the font author choosing among the actions the format defines. Targeting WebAssembly lets the author write the action itself and compile it with an existing toolchain. A Nastaliq program, for instance, can measure the outlines around a dot and calculate how far to move it. The same calculation works when a designer changes the dot size. [Nastaliq example](https://typo.social/@simoncozens/117717496365329390)

Some fonts also use glyphs as working storage. In Noto Sans Duployan 3.002, shaping a single U+1BC02 DUPLOYAN LETTER P produces 84 glyphs. Only the letter has an outline. The font uses sequences of digit glyphs to carry position information through successive lookups. A shaping program can keep those numbers in variables and write the resulting advances and offsets to the buffer. [Noto Sans Duployan font](../perf/fonts/NotoSansDuployan-Regular.otf)

Font authors can introduce algorithms that use the existing shaping interface without waiting for a new lookup type. An algorithm that needs a new kind of output, such as a variation coordinate for an individual output glyph, still needs support from the host and renderer.
