# Library groups

## Compact imports

    from.std::use<math>as<sp>;func main(){println(sp::math_gcd(48,18));}

This prints 6. Spaces and line breaks between import tokens are optional.
Omit as<sp> to call math_gcd directly. End each import with a semicolon.

In Bonfort, from.std selects a declared bundled library or group.
Run nux add math first. For a local dependency use use<name>as<alias>
with a trailing semicolon or the classic import syntax. Both also work
for bundled libraries. Existing locks need no changes.

## Groups

A group is an ordinary Nux library that imports related libraries. Use
one group for a field, or import a single member library. No new syntax
or runtime is required.

```nux
use cloud as c;
func main(){
    let page = c::page_slice(23,2,10);
    if (page.ok) { println(page.count); }
}
```

This prints 3. In a Bonfort project run `nux add cloud` first.
`nux tree` shows each dependency and its checksum. Commit Bonfort.lock.
Only directly declared imports may appear in project source. For example,
to use pagination directly, add pagination as a direct dependency.
A standalone source can import any bundled library.

| Group | Direct members |
|---|---|
| analytics | moments, histogram, regression, stats |
| science | units, interpolation, kinematics, reliability |
| commerce | pricing, inventory |
| media | pcm, pixels, signal |
| resources | arena, quota, planner, sharding, limiter |
| util | algorithms, calendar, ascii, checked, span, bitmap, math, stats |
| api | http, pagination, service, ipv4 |
| cloud | api, limiter, sharding, ticks |
| ml | ai, inference, metrics, regression, stats |
| dl | ml, layers, optim |
| sdk | semver, pagination, checksum, binary, checked |
| embedded | alignment, bitfield, memory, mmio, ticks, control, integrity, queue |
| visual | geometry, spatial, graphics, animation, palette |

Use `use ml;` to call fit_line directly or as ml::fit_line.
With `use dl as net;`, use net::fit_line or net::conv1d_at.
Shared modules load once. Alias groups with overlapping names, such as
util and embedded, which expose different ascii_digit functions.
Create your own group by placing bare use declarations in a Bonfort
library's src/lib.nux and declaring the dependencies.

## New functions and limits

* http classifies status codes and checks printable ASCII header values.
  It does not validate header names or implement an HTTP client.
* pagination uses zero-based page indices. Check Page.ok.
* limiter refills a capped token budget using whole ticks. Persist the
  returned remaining count and update your timestamp even on rejection.
  Synchronization and clocks belong to the caller.
* sharding divides work into contiguous balanced ranges or assigns a
  supplied hash modulo a positive worker count.
* metrics computes binary confusion counts, precision, recall and F1.
  A zero denominator returns zero.
* regression fits a line with centered least squares. Check LineFit.ok.
  Use finite, well-scaled values. Degenerate inputs return an invalid fit.
* layers implements a single unpadded i8 convolution window (cross-
  correlation) and max pooling. Invalid windows fail an assertion.
* optim clips a scalar gradient and computes a momentum update. Supply
  finite inputs, a nonnegative rate and decay in [0,1).
* semver compares numeric release triples and caret compatibility.
  It does not parse versions or support prerelease labels.

These are local routines without cloud provider, authentication, GPU,
automatic differentiation or model-loading dependencies. Floating-point
support depends on the target. See native/families.nux for executable tests.
