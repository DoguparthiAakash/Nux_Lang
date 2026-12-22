# nuxml — tensors, tables, statistics and gradients, in Nux

A data stack for Nux, in the same spirit as `nuxstd`: pure Nux, no allocation in the hot
paths, and no dependency on the C or Rust runtime.

## Why a second one

`lib/ai` already has `tensor.nux`, `nn.nux` and `optim.nux`. It also depends on the old
runtime — `Vec`, `String`, and a heap that can fail — which means it cannot be compiled by the
self-hosted compiler and cannot run in a flight profile. `lib/nuxml` is the version that can.
The two coexist on purpose: `lib/ai` for hosted experiments, `nuxml` for anything that has to
be reproducible, bounded, or certified.

## The one decision that shapes everything

**No floating point.** Every value is Q16.16 fixed point in an `i64`: 16 bits of fraction, so
a multiply is a 64-bit product and a shift. Consequences, all of them wanted:

- the same computation gives the same bits on a Cortex-M0 with no FPU and on a workstation;
- WCET is a known number, not "depends on the FPU";
- no `NaN`, no `-0.0`, no `0.1 + 0.2` surprise, and comparison is exact;
- range is ±32768 with a resolution of about 1/65536, which is enough for sensor data,
  gradients and control loops, and not enough for arbitrary scientific computing.

Where that is not enough, the honest answer is "use `lib/ai` on the host" rather than a type
that changes behaviour depending on the target.

## What maps to what

| You know it as | Here |
|---|---|
| `numpy` ndarray | `nuxml/tensor.nux` — up to 4 dims, fixed capacity, strides |
| `numpy.linalg.solve` | `nuxml/linalg.nux` — Gauss with partial pivoting |
| `numpy.mean/std/percentile` | `nuxml/stats.nux` |
| `pandas.DataFrame` | `nuxml/dataframe.nux` — column-oriented, filter/sort/group/aggregate |
| `torch.autograd` | `nuxml/autograd.nux` — reverse-mode over an explicit tape |
| `torch.nn.Linear/ReLU/MSELoss` | `nuxml/autograd.nux` — layers over the same tape |
| `torch.optim.SGD/Adam` | `nuxml/autograd.nux` — `sgd_step`, `adam_step` |
| `sklearn.preprocessing` | `nuxml/features.nux` — min-max, z-score, imputation, one-hot, splits |
| `sklearn.tree` | `nuxml/tree.nux` — gini decision tree with printable rules |
| `sklearn.cluster.KMeans` | `nuxml/cluster.nux` — deterministic seeding, explicit iteration limit |
| `sklearn.metrics` | `nuxml/evaluate.nux` — confusion matrix, precision/recall/F1, MAE/RMSE/R² |
| `joblib` / `torch.save` | `nuxml/model.nux` — versioned, CRC-checked model files |

## Example

```nux
import "nuxml/tensor";

var storage: [i64; 64];
var a = Tensor.init(&storage, 64, 2, 3);   # 2x3
a.fill_fix(FIX_ONE);

var b_storage: [i64; 64];
var b = Tensor.init(&b_storage, 64, 3, 2);
b.fill_fix(FIX_ONE >> 1);                  # 0.5

var out_storage: [i64; 64];
var out = Tensor.init(&out_storage, 64, 2, 2);
matmul(a, b, out);                         # every element is 3.0
```

## Testing

`nux/compiler/tests/nuxml_test.nux` asserts answers that can be checked by hand: a matmul
against a worked example, softmax summing to exactly one, the gradient of `x*x` being `2x`, a
least-squares fit recovering the slope of a line, and a group-by producing the right counts.
